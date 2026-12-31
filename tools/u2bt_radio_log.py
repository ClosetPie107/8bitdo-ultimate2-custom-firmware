#!/usr/bin/env python3
"""Read the Bluetooth timing log of an Ultimate 2 Bluetooth controller.

Only for the test firmware made with `patches/u2bt_controller/build.py --radio-log`. It records how often
reports are sent, how long they wait in the send queue and which interval the console picked.

After playing over Bluetooth, plug the cable into the PC while the controller is still on. Turning it off
loses the log. The controller must be in wired Switch mode (hold Y while plugging in).

    python3 tools/u2bt_radio_log.py              # read the controller
    python3 tools/u2bt_radio_log.py log.bin      # a log that was read before

Changes nothing stored on the controller. A copy of the log is kept in backups/.
"""

from __future__ import annotations

import argparse
import hashlib
import os
import select
import struct
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
REC_LEN = 256                           # log_record_t in patches/u2bt_controller/radio_log.h
MAGIC = b"RLG1"
MODES = {0: "Switch", 1: "D-Input", 3: "Xbox"}
FIELDS = ("boot", "window", "mode", "us", "tick_cycles", "sniff", "sniff_events", "capacity", "checks",
          "blocked", "reports", "replies", "max_used", "waits", "wait_us", "max_gap_us", "max_wait_us",
          "lost", "report_len")
HEAD = struct.Struct("<4xHBBII8s8H3I2H")


def parse(data: bytes) -> list[dict]:
    recs = []
    for off in range(0, len(data) - REC_LEN + 1, REC_LEN):
        raw = data[off:off + REC_LEN]
        if raw[:4] != MAGIC:
            break
        r = dict(zip(FIELDS, HEAD.unpack_from(raw)))
        bins = struct.unpack_from("<64H", raw, HEAD.size)
        r["gap"], r["leave"], r["wait"] = bins[:24], bins[24:48], bins[48:]
        r["events"] = [e for e in struct.iter_unpack("<BBH4s", raw[HEAD.size + 128:HEAD.size + 176]) if e[2]]
        r["cut"] = raw[HEAD.size + 176]
        recs.append(r)
    return recs


def bins_text(bins: tuple[int, ...]) -> str:
    total = sum(bins)
    if not total:
        return "-"
    last = len(bins) - 1
    return ", ".join(f"{i}{'+' if i == last else f'-{i + 1}'} ms: {100 * n / total:.1f}%"
                     for i, n in enumerate(bins) if n)


def show(r: dict) -> None:
    sec = r["us"] / 1e6
    slots = int.from_bytes(r["sniff"][:2], "little")
    print(f"\nRecording {r['boot']}, window {r['window'] + 1}: {MODES.get(r['mode'], r['mode'])} mode, {sec:.1f} s"
          + (" (connection ended here)" if r["cut"] else ""))
    if r["sniff_events"]:
        print(f"  interval           {slots * 0.625:.3f} ms ({slots} slots), reported {r['sniff_events']}x since "
              f"start-up [{r['sniff'].hex(' ')}]")
    else:
        print("  interval           none reported by the Bluetooth core")
    print(f"  controller timer   {r['tick_cycles'] / 48000:.2f} ms")
    print(f"  reports queued     {r['reports'] / sec:.1f}/s ({r['report_len']} bytes), "
          f"plus {r['replies'] / sec:.1f}/s other data")
    if r["checks"]:
        print(f"  queue too full     {100 * r['blocked'] / r['checks']:.1f}% of {r['checks'] / sec:.1f} checks/s, "
              f"fullest {r['max_used']} of {r['capacity']} bytes")
    if r["waits"]:
        print(f"  wait in the queue  {r['wait_us'] / r['waits'] / 1000:.2f} ms on average, "
              f"longest {r['max_wait_us'] / 1000:.1f} ms" + (f" ({r['lost']} not measured)" if r["lost"] else ""))
    print(f"  longest gap        {r['max_gap_us'] / 1000:.1f} ms")
    print(f"  time between reports, queued:     {bins_text(r['gap'])}")
    print(f"  time between reports, taken out:  {bins_text(r['leave'])}")
    print(f"  wait:                             {bins_text(r['wait'])}")
    print("  events             " + (", ".join(
        f"{t:#04x} x{n}" + (f" [{d[:ln].hex(' ')}]" if 0 < ln <= 4 else "") for t, ln, n, d in r["events"]) or "none"))


def find_hidraw() -> str:
    for h in sorted(Path("/sys/class/hidraw").glob("hidraw*")):
        if "HID_ID=0003:0000057E:00002009" in (h / "device/uevent").read_text().upper():
            return f"/dev/{h.name}"
    sys.exit("No controller in wired Switch mode found. Hold Y while plugging in the cable.")


def add_report(parts: dict[int, bytes], report: bytes) -> int:
    """Collect the log part in a report. Returns how many parts there are, 0 without one."""
    if len(report) < 49 or report[0] != 0x30 or report[13:15] != b"RL":
        return 0
    parts[report[15]] = bytes(report[17:49])
    return report[16]


def ask_reports(fd: int) -> None:
    """Ask for full reports (0x30), like a console does. After a Bluetooth connection it may not send any."""
    os.write(fd, b"\x80\x04".ljust(64, b"\0"))
    os.write(fd, bytes([1, 0, 0, 1, 0x40, 0x40, 0, 1, 0x40, 0x40, 3, 0x30]).ljust(64, b"\0"))


def read_controller(seconds: float = 8) -> bytes:
    fd = os.open(find_hidraw(), os.O_RDWR | os.O_NONBLOCK)
    parts: dict[int, bytes] = {}
    total = reports = 0
    end = time.monotonic() + seconds
    ask_at = time.monotonic() + 1
    try:
        while time.monotonic() < end and not (total and len(parts) >= total):
            if select.select([fd], [], [], 0.5)[0]:
                report = os.read(fd, 128)
                reports += report[:1] == b"\x30"
                total = add_report(parts, report) or total
            if not reports and time.monotonic() > ask_at:
                ask_reports(fd)
                ask_at += 1
    finally:
        os.close(fd)
    if not total:
        sys.exit(f"No log in the {reports} reports received. Play over Bluetooth for at least 10 seconds, then plug "
                 "the cable in while the controller is still on.")
    if len(parts) < total:
        sys.exit(f"Only {len(parts)} of {total} parts received. Try again.")
    return b"".join(parts[i] for i in range(total))


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("file", nargs="?", type=Path, help="show a saved log instead of reading the controller")
    a = ap.parse_args()
    data = a.file.read_bytes() if a.file else read_controller()
    recs = parse(data)
    if not recs:
        sys.exit("no log in this file")
    if not a.file:
        out = ROOT / "backups" / f"u2bt-radio-log-{hashlib.sha256(data).hexdigest()[:12]}.bin"
        out.parent.mkdir(exist_ok=True)
        out.write_bytes(data)
        print(f"saved {out}")
    for r in recs:
        show(r)
    print("\n\"Taken out\" is when the Bluetooth core takes a report from the queue. The log cannot see the radio\n"
          "itself: packets that were sent again, or reports still waiting inside the core.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
