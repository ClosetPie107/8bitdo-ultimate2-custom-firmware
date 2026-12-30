#!/usr/bin/env python3
"""Measure report rate, gaps, stick freshness, stick resolution and resting stick noise (Linux, read-only).

    python3 tools/measure.py --save port.json          # measure, then flash the other build
    python3 tools/measure.py --save stick-fix.json     # measure again in the same mode
    python3 tools/measure.py --compare port.json stick-fix.json

Two parts: first leave both sticks alone, then keep both sticks circling until it stops.
Close Steam, browsers, KDE System Settings and games first: they can turn the gyro off, and their
commands slow Bluetooth down. The script warns when another program of yours has the controller open.

Only compare runs made in the same mode, at the same distance, on the same PC.
This does NOT measure latency: a build can have the same rate and still send older data.

XInput (cable or receiver) has no raw reports on Linux. The kernel only passes on reports
in which something changed, so there the rate is only valid while the sticks move, and
resting noise is not available.

Resting noise is in steps of 1/255 of the full range. Switch reports have 12-bit sticks,
D-Input only 8-bit. The Xbox modes have 16-bit fields, of which our firmware uses 12 bits.

Stick resolution comes from the typical step between the values that were seen, for the coarsest
of the 4 stick axes. So 8-bit sticks count as 8 bits, also in a 12-bit or 16-bit report. Fine
steps can also be noise: compare them with the resting noise. In XInput mode the kernel smooths
steps smaller than about 12 bits.
"""

from __future__ import annotations

import argparse
import ctypes
import errno
import fcntl
import gc
import json
import math
import os
import select
import statistics
import struct
import sys
import time
from collections import Counter
from pathlib import Path
from typing import Callable, NamedTuple

AXES = ("left X", "left Y", "right X", "right Y", "left trigger", "right trigger")
SETTLE_S = 0.5          # skipped after opening: the first reports arrive in bursts
SILENCE_S = 3.0         # give up when nothing arrives for this long
BUS_BLUETOOTH = 5


class Sample(NamedTuple):
    t: float                     # ms
    axes: tuple[float, ...]      # 0..255, in AXES order; Switch modes have no triggers
    imu: bytes


# --- Report formats ---------------------------------------------------------------------

def parse_dinput(r: bytes) -> tuple[tuple[float, ...], bytes] | None:
    if len(r) < 27 or r[0] != 0x01:
        return None
    return (r[2], r[3], r[4], r[5], r[7], r[6]), r[15:27]


def parse_xbox(r: bytes) -> tuple[tuple[float, ...], bytes] | None:
    if len(r) < 13 or r[0] != 0x01:
        return None
    v = struct.unpack_from("<6H", r, 1)
    sticks = tuple(x / 257 for x in v[:4])
    # Only the U2W elite-legacy build puts gyro data here
    return (*sticks, v[4] / 1023 * 255, v[5] / 1023 * 255), r[23:35] if len(r) >= 39 else b""


def parse_switch(r: bytes) -> tuple[tuple[float, ...], bytes] | None:
    if len(r) < 49 or r[0] != 0x30:
        return None
    s = r[6:12]
    raw = (s[0] | (s[1] & 0x0F) << 8, s[1] >> 4 | s[2] << 4,
           s[3] | (s[4] & 0x0F) << 8, s[4] >> 4 | s[5] << 4)
    return tuple(x / 4095 * 255 for x in raw), r[13:49]


def parse_switch2(r: bytes) -> tuple[tuple[float, ...], bytes] | None:
    if len(r) < 64 or r[0] != 0x09:
        return None
    s = r[6:12]
    raw = (s[0] | (s[1] & 0x0F) << 8, s[1] >> 4 | s[2] << 4,
           s[3] | (s[4] & 0x0F) << 8, s[4] >> 4 | s[5] << 4)
    # Accelerometer only: the timestamp and rotation next to it change in every report
    return tuple(x / 4095 * 255 for x in raw), r[0x22:0x2C] if r[0x0F] == 0x1E else b""


HID_FORMATS: dict[tuple[int, int], tuple[str, Callable]] = {
    (0x2DC8, 0x6012): ("D-Input", parse_dinput),
    (0x2DC8, 0x6011): ("D-Input", parse_dinput),
    (0x045E, 0x02FD): ("Xbox One S", parse_xbox),
    (0x045E, 0x0B05): ("Xbox Elite 2", parse_xbox),
    (0x045E, 0x0B13): ("Xbox Series", parse_xbox),
    (0x045E, 0x0B22): ("Xbox Elite 2 (0b22)", parse_xbox),
    (0x057E, 0x2009): ("Switch Pro", parse_switch),
    (0x057E, 0x2069): ("Switch 2 Pro", parse_switch2),
}
XINPUT_ID = (0x2DC8, 0x310B)


# --- Devices ----------------------------------------------------------------------------

class Device(NamedTuple):
    path: str
    name: str
    mode: str
    bus: int
    parse: Callable | None       # None: evdev


def find_devices() -> list[Device]:
    found = []
    for node in sorted(Path("/sys/class/hidraw").glob("hidraw*")):
        info = dict(line.split("=", 1) for line in (node / "device/uevent").read_text().splitlines() if "=" in line)
        bus, vid, pid = (int(x, 16) for x in info["HID_ID"].split(":"))
        if (vid, pid) in HID_FORMATS:
            mode, parse = HID_FORMATS[vid, pid]
            found.append(Device(f"/dev/{node.name}", info.get("HID_NAME", "?"), mode, bus, parse))
    for node in sorted(Path("/sys/class/input").glob("event*")):
        ids = node / "device/id"
        vid, pid, bus = (int((ids / k).read_text(), 16) for k in ("vendor", "product", "bustype"))
        has_axes = int((node / "device/capabilities/abs").read_text().split()[-1], 16) & 0x3F == 0x3F
        if (vid, pid) == XINPUT_ID and has_axes:
            found.append(Device(f"/dev/input/{node.name}", (node / "device/name").read_text().strip(),
                                "XInput", bus, None))
    return found


def unidentified() -> bool:
    return any("HID_ID=0005:00000000:00000000" in p.read_text()
               for p in Path("/sys/class/hidraw").glob("hidraw*/device/uevent"))


def other_users(path: str) -> list[str]:
    """Names of other programs that have the device open (without root: only your own)."""
    names = set()
    for proc in Path("/proc").glob("[0-9]*"):
        if proc.name == str(os.getpid()):
            continue
        try:
            if any(os.readlink(fd) == path for fd in (proc / "fd").iterdir()):
                names.add((proc / "comm").read_text().strip())
        except OSError:          # not ours, or gone
            continue
    return sorted(names)


def pick_device(path: str | None) -> Device:
    devices = find_devices()
    if path:
        devices = [d for d in devices if d.path == path]
    if not devices:
        if not path and unidentified():
            sys.exit("The controller has no ID yet, which happens right after pairing. Turn it off and on.")
        sys.exit("No supported controller found" + (f" at {path}" if path else "")
                 + ". Connect it in D-Input, XInput, Xbox or Switch Pro mode, and press a button to wake it.")
    if len(devices) > 1:
        # One controller can expose several interfaces; keep the ones that send input reports.
        devices = [d for d in devices if d.parse is None or sends_reports(d)] or devices
    if len(devices) > 1:
        sys.exit("Several controllers found, choose one with --path:\n"
                 + "\n".join(f"  {d.path}  {d.mode}  {d.name}" for d in devices))
    return devices[0]


def open_device(dev: Device) -> int:
    try:
        return os.open(dev.path, os.O_RDONLY | os.O_NONBLOCK)
    except PermissionError:
        sys.exit(f"No permission to read {dev.path}. Run this with sudo.")


def sends_reports(dev: Device) -> bool:
    fd = open_device(dev)
    try:
        end = time.monotonic() + 1.0
        while (left := end - time.monotonic()) > 0:
            if select.select([fd], [], [], left)[0] and dev.parse(os.read(fd, 256)):
                return True
        return False
    finally:
        os.close(fd)


class _Bulk(ctypes.Structure):       # struct usbdevfs_bulktransfer
    _fields_ = [("ep", ctypes.c_uint), ("len", ctypes.c_uint), ("timeout", ctypes.c_uint), ("data", ctypes.c_void_p)]


def start_switch2(dev: Device) -> None:
    """Over the cable, a Pro Controller 2 sends nothing until the console starts it with USB commands.
    Recent kernels have a driver (nintendo-switch2) that already did that."""
    hid = (Path("/sys/class/hidraw") / Path(dev.path).name / "device").resolve()
    usb = hid.parents[1]
    if any((i / "driver").exists() for i in usb.glob(f"{usb.name}:*.1")):
        return
    path = f"/dev/bus/usb/{int((usb / 'busnum').read_text()):03}/{int((usb / 'devnum').read_text()):03}"
    try:
        fd = os.open(path, os.O_RDWR)
    except PermissionError:
        sys.exit(f"No permission to start the controller through {path}. Run this with sudo.")

    def bulk(ep: int, data: bytes) -> None:
        buf = ctypes.create_string_buffer(data, len(data))
        fcntl.ioctl(fd, 0xC0185502, _Bulk(ep, len(data), 1000, ctypes.addressof(buf)))      # USBDEVFS_BULK

    try:
        fcntl.ioctl(fd, 0x8004550F, struct.pack("I", 1))                                    # claim interface 1
        for cmd in ("03 91 00 0d 00 08 00 00 01 00 ff ff ff ff ff ff",      # start the reports
                    "0c 91 00 02 00 04 00 00 27 00 00 00",                  # choose buttons, sticks, motion, rumble
                    "0c 91 00 04 00 04 00 00 27 00 00 00"):                 # and turn them on
            bulk(0x06, bytes.fromhex(cmd))
            bulk(0x83, bytes(64))
    except OSError as exc:
        sys.exit(f"Could not start the controller ({exc.strerror}). Close Steam, plug it in again and retry.")
    finally:
        os.close(fd)


# --- Capture ----------------------------------------------------------------------------

def capture(dev: Device, seconds: float) -> tuple[list[Sample], int]:
    """Read reports for a while. Returns the samples and how often the kernel dropped events."""
    fd = open_device(dev)
    gc.disable()
    try:
        raw = _read_hidraw(fd, seconds) if dev.parse else _read_evdev(fd, seconds)
    except OSError as exc:
        if exc.errno in (errno.ENODEV, errno.EIO):
            sys.exit("The controller disconnected during the measurement.")
        raise
    finally:
        gc.enable()
        os.close(fd)
    if dev.parse is None:
        return _decode_evdev(raw)
    samples = []
    for t, report in raw:
        if parsed := dev.parse(report):
            samples.append(Sample(t / 1e6, *parsed))
    return samples, 0


def _wait(fd: int, end: float, last: float) -> bool:
    now = time.monotonic()
    if now - last > SILENCE_S:
        sys.exit(f"Nothing received for {SILENCE_S:.0f} s. Is the controller still on"
                 " (and in XInput mode: are the sticks moving)?")
    select.select([fd], [], [], max(0.0, min(end - now, 0.5)))
    return time.monotonic() < end


def _read_hidraw(fd: int, seconds: float) -> list[tuple[int, bytes]]:
    out = []
    start = last = time.monotonic()
    while _wait(fd, start + SETTLE_S + seconds, last):
        try:
            report = os.read(fd, 256)
        except BlockingIOError:
            continue
        t = time.monotonic_ns()
        last = t / 1e9
        if last - start >= SETTLE_S:
            out.append((t, report))
    return out


EVENT = struct.Struct("llHHi")
EVIOCSCLOCKID = 0x400445A0
EV_SYN, EV_ABS, SYN_REPORT, SYN_DROPPED = 0, 3, 0, 3
ABS_ORDER = (0, 1, 3, 4, 2, 5)   # X, Y, RX, RY, Z (left trigger), RZ (right trigger)


def _read_evdev(fd: int, seconds: float) -> tuple[list[tuple], dict[int, tuple[int, int, int]]]:
    fcntl.ioctl(fd, EVIOCSCLOCKID, struct.pack("i", time.CLOCK_MONOTONIC))
    ranges = {}
    for code in ABS_ORDER:                                  # EVIOCGABS: value, min, max, ...
        info = fcntl.ioctl(fd, 0x80184540 + code, bytes(24))
        ranges[code] = struct.unpack_from("3i", info)
    events = []
    start = last = time.monotonic()
    while _wait(fd, start + SETTLE_S + seconds, last):
        try:
            data = os.read(fd, EVENT.size * 256)
        except BlockingIOError:
            continue
        last = time.monotonic()
        events.extend(EVENT.iter_unpack(data))
    first = start + SETTLE_S
    return [(s * 1000 + us / 1000, s + us / 1e6 >= first, *rest) for s, us, *rest in events], ranges


def _decode_evdev(raw: tuple[list[tuple], dict]) -> tuple[list[Sample], int]:
    events, ranges = raw
    state = {c: v[0] for c, v in ranges.items()}
    samples, dropped = [], 0
    for t, keep, kind, code, value in events:
        if kind == EV_ABS and code in state:
            state[code] = value
        elif kind == EV_SYN and code == SYN_DROPPED:
            dropped += keep      # setting the clock at the start also gives one
        elif kind == EV_SYN and code == SYN_REPORT and keep:
            axes = tuple((state[c] - ranges[c][1]) / (ranges[c][2] - ranges[c][1]) * 255 for c in ABS_ORDER)
            samples.append(Sample(t, axes, b""))
    return samples, dropped


# --- Analysis ---------------------------------------------------------------------------

def percentile(values: list[float], p: float) -> float:
    s = sorted(values)
    return s[min(len(s) - 1, int(len(s) * p / 100))]


def freshness(samples: list[Sample], key: Callable[[Sample], object]) -> tuple[float, float]:
    """New values per second, and the longest time (ms) without a new value."""
    changes = [b.t for a, b in zip(samples, samples[1:]) if key(a) != key(b)]
    edges = [samples[0].t, *changes, samples[-1].t]
    return (len(changes) / (samples[-1].t - samples[0].t) * 1000,
            max(b - a for a, b in zip(edges, edges[1:])))


def resolution(samples: list[Sample]) -> tuple[int, float, float]:
    """(different values, bits, share of the values that was probably seen), each for the worst stick axis."""
    counts, bits, seen = [], [], []
    for values in zip(*(s.axes[:4] for s in samples)):
        changes = [values[0], *(b for a, b in zip(values, values[1:]) if a != b)]
        times = Counter(changes)
        steps = sorted(times)
        counts.append(len(steps))
        gaps = [b - a for a, b in zip(steps, steps[1:])]
        bits.append(math.log2(255 / statistics.median(gaps) + 1) if gaps else 0.0)
        # Good-Turing: many values that came by only once mean that there are more
        seen.append(1 - sum(n == 1 for n in times.values()) / len(changes))
    return min(counts), min(bits), min(seen)


def analyse_motion(samples: list[Sample], bluetooth: bool) -> dict:
    span = samples[-1].t - samples[0].t
    gaps = [b.t - a.t for a, b in zip(samples, samples[1:])]
    median = statistics.median(gaps)
    # The Bluetooth limits are the ones behind the numbers in docs/ (7.5 ms interval)
    late, close = (11.0, 3.5) if bluetooth else (1.5 * median, 0.5 * median)
    stick_rate, stick_hold = freshness(samples, lambda s: s.axes[:4])
    result = {
        "Reports per second": len(gaps) / span * 1000,
        "Interval, median (ms)": median,
        "Interval, 99% within (ms)": percentile(gaps, 99),
        "Interval, longest (ms)": max(gaps),
        "Late reports per second": sum(g >= late for g in gaps) / span * 1000,
        "Bunched reports per second": sum(g < close for g in gaps) / span * 1000,
        "New stick data per second": stick_rate,
        "Longest stick freeze (ms)": stick_hold,
    }
    result["Different values per stick axis"], result["Stick resolution (bits)"], _ = resolution(samples)
    if len({s.imu for s in samples}) > 1:
        gyro_rate, gyro_hold = freshness(samples, lambda s: s.imu)
        result["New gyro data per second"] = gyro_rate
        result["Longest gyro freeze (ms)"] = gyro_hold
    return {"values": result, "late_ms": late, "close_ms": close}


def analyse_rest(samples: list[Sample]) -> dict[str, float]:
    result = {}
    for name, values in zip(AXES, zip(*(s.axes for s in samples))):
        result[f"Noise {name}, std dev"] = statistics.pstdev(values)
        result[f"Noise {name}, peak to peak"] = max(values) - min(values)
    return result


def warnings_for(rest: list[Sample], moving: list[Sample]) -> list[str]:
    out = []
    if rest and any(max(v) - min(v) > 12 for v in zip(*(s.axes for s in rest))):
        out.append("A stick or trigger moved during the resting part: ignore the noise numbers, or measure again.")
    if any(max(v) - min(v) < 128 for v in zip(*(s.axes[:4] for s in moving))):
        out.append("Not both sticks made full circles: ignore the stick data, freeze and resolution numbers,"
                   " or measure again.")
    elif resolution(moving)[2] < 0.9:
        out.append("Too few samples to see every stick value: the real resolution can be higher. For a better"
                   " number, measure longer (--move 120).")
    if moving[0].imu and len({s.imu for s in moving}) == 1:
        out.append("The gyro data never changed, so the gyro is probably off. Another program can do that:"
                   " close it, turn the controller off and on, and measure again.")
    return out


# --- Output -----------------------------------------------------------------------------

def countdown(text: str) -> None:
    print(f"\n{text}")
    for n in (5, 4, 3, 2, 1):
        print(f"  starting in {n} ", end="\r", flush=True)
        time.sleep(1)
    print("  measuring...    ", flush=True)


def fmt(v: float) -> str:
    return f"{v:.1f}" if v >= 100 else f"{v:.2f}"


def print_run(run: dict) -> None:
    print(f"\n{run['mode']} over {run['connection']} ({run['name']})")
    for key, value in run["values"].items():
        print(f"  {key:<34}{fmt(value):>9}")
    print(f"  Late = {run['late_ms']:.1f} ms or more since the last report, bunched = under {run['close_ms']:.1f} ms.")
    for w in run["warnings"]:
        print(f"  WARNING: {w}")


def compare(paths: list[Path]) -> None:
    a, b = (json.loads(p.read_text()) for p in paths)
    print(f"  {'':<34}{paths[0].stem[:14]:>15}{paths[1].stem[:14]:>15}{'change':>10}")
    for key in dict.fromkeys([*a["values"], *b["values"]]):
        x, y = a["values"].get(key), b["values"].get(key)
        change = f"{y - x:+.2f}" if x is not None and y is not None else ""
        print(f"  {key:<34}{'-' if x is None else fmt(x):>15}{'-' if y is None else fmt(y):>15}{change:>10}")
    for what in ("mode", "connection"):
        if a[what] != b[what]:
            print(f"  WARNING: different {what} ({a[what]} / {b[what]}), so these runs are not comparable.")
    for path, run in zip(paths, (a, b)):
        for w in run["warnings"]:
            print(f"  WARNING, {path.stem}: {w}")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--path", help="use this device (/dev/hidraw* or /dev/input/event*)")
    ap.add_argument("--rest", type=float, default=10, metavar="S", help="seconds with sticks at rest (default 10)")
    ap.add_argument("--move", type=float, default=30, metavar="S", help="seconds with sticks moving (default 30)")
    ap.add_argument("--save", type=Path, metavar="FILE", help="save the results as JSON for --compare")
    ap.add_argument("--compare", type=Path, nargs=2, metavar="FILE", help="compare two saved results")
    args = ap.parse_args()
    if args.compare:
        compare(args.compare)
        return
    if args.move <= 0 or args.rest < 0:
        ap.error("--move must be above 0, and --rest 0 (skip) or more")
    if args.save and args.save.exists():
        ap.error(f"{args.save} already exists")

    dev = pick_device(args.path)
    connection = "Bluetooth" if dev.bus == BUS_BLUETOOTH else "USB (cable or receiver)"
    print(f"Found {dev.mode} over {connection}: {dev.name} ({dev.path})")
    if dev.parse is parse_switch2:
        start_switch2(dev)
    users = other_users(dev.path)
    if users:
        print(f"WARNING: also in use by {', '.join(users)}. Close that first for a reliable result.")
    try:
        os.sched_setscheduler(0, os.SCHED_FIFO, os.sched_param(10))
    except PermissionError:
        pass                     # normal priority: a busy PC can add a few late reports

    rest: list[Sample] = []
    if args.rest and dev.parse:
        countdown("Put the controller down and do not touch it.")
        rest, _ = capture(dev, args.rest)
    countdown("Keep circling BOTH sticks along the edge until this stops.")
    moving, dropped = capture(dev, args.move)
    if len(moving) < 10 or (args.rest and dev.parse and not rest):
        sys.exit(f"Too few input reports received ({len(moving)}). Is this the right mode or --path?")

    motion = analyse_motion(moving, dev.bus == BUS_BLUETOOTH)
    run = {"mode": dev.mode, "connection": connection, "name": dev.name, **motion,
           "warnings": warnings_for(rest, moving)}
    if rest:
        run["values"].update(analyse_rest(rest))
    if users := sorted({*users, *other_users(dev.path)}):
        run["warnings"].append(f"The controller was also in use by {', '.join(users)}: measure again without it.")
    if dropped:
        run["warnings"].append(f"The PC was too slow and lost events {dropped} times: measure again.")
    print_run(run)
    if args.save:
        args.save.write_text(json.dumps(run, indent=2) + "\n")
        print(f"\nSaved to {args.save}")


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        sys.exit("\nStopped, nothing saved.")
