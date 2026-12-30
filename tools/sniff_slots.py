#!/usr/bin/env python3
"""Count how many Bluetooth LE connection slots carry a controller report, from an nRF sniffer capture.

    python3 tools/sniff_slots.py capture.pcapng [other.pcapng ...] [--key bond.bin]

For modes that tools/measure.py cannot read, mainly Switch 2 (5 ms slots, 200 per second). Reads captures
made with Nordic's nRF Sniffer for Bluetooth LE (.pcapng or .pcap). Encrypted captures are fine: without a
key, only timing, packet lengths and sequence bits are used.

Start the capture before the controller connects, or the sniffer cannot follow the connection.

Every slot between the first and last report gets one result:
  new report   the controller sent a report it had not sent before
  resent       only a repeat of the previous packet, because the console did not confirm it
  part         an earlier part of a report that did not fit in one packet; its last part counts as "new report"
  no report    the controller answered, but without a report
  not seen     the sniffer missed the controller's packet or received it damaged

"Not seen" says nothing about the controller, so the report rate only uses the other slots. A capture with
many of those is not reliable: move the sniffer closer and try again.

With the pairing key, it also reads the Pro Controller 2 reports and shows how often the stick and motion data
in them is really new. For the U2W, read the key from the controller in boot mode (hold LB + RB while plugging
in), and pass the file with --key:

    python3 tools/u2w_read_flash.py --boot --start 0x2b000 --length 0x2000 -o bond.bin

Keep that file private: the key in it can decrypt this pairing. Pairing again replaces the key.
"""

from __future__ import annotations

import argparse
import re
import struct
import sys
from collections import Counter, defaultdict
from pathlib import Path
from typing import Iterator, NamedTuple

LINKTYPE_NORDIC_BLE = 272
EVENT_PACKET_DATA = 0x06
MIN_REPORT_LEN = 40          # shorter messages are command replies, acknowledgements and the like
MIN_SLOTS = 50               # ignore shorter stretches at one interval
NOT_SEEN_LIMIT = 0.05
PRO2_INPUT = b"\x1b\x0e\x00"  # ATT notification on handle 0x000e
PRO2_REPORT_LEN = 63
MOTION_LEN = 40
PAUSE_MS = 250               # unchanged for this long: probably not moved, so not counted as a freeze
KEY_TRIES = 20               # encrypted packets to try before giving up on the keys


class Packet(NamedTuple):
    event: int               # 16-bit connection event counter
    us: int                  # 32-bit sniffer time
    from_console: bool
    crc_ok: bool
    llid: int
    sn: int
    length: int
    pdu: bytes               # 2-byte header and payload


# --- Capture files ----------------------------------------------------------------------

def read_records(data: bytes) -> Iterator[bytes]:
    order = {b"\xd4\xc3\xb2\xa1": "<", b"\x4d\x3c\xb2\xa1": "<",               # pcap; nrfutil writes big-endian
             b"\xa1\xb2\xc3\xd4": ">", b"\xa1\xb2\x3c\x4d": ">"}.get(data[:4])
    if order:
        if struct.unpack_from(order + "I", data, 20)[0] & 0xFFFF != LINKTYPE_NORDIC_BLE:
            raise ValueError("not an nRF Sniffer for Bluetooth LE capture")
        off = 24
        while off + 16 <= len(data):
            size = struct.unpack_from(order + "I", data, off + 8)[0]
            yield data[off + 16 : off + 16 + size]
            off += 16 + size
        return
    if data[:4] != b"\x0a\x0d\x0d\x0a" or data[8:12] != b"\x4d\x3c\x2b\x1a":
        raise ValueError("not a little-endian .pcapng or .pcap file")
    links: list[int] = []
    off = 0
    while off + 12 <= len(data):
        kind, size = struct.unpack_from("<II", data, off)
        if size < 12:
            raise ValueError(f"damaged block at byte {off}")
        if kind == 0x0A0D0D0A:
            links = []
        elif kind == 1:
            links.append(struct.unpack_from("<H", data, off + 8)[0])
        elif kind == 6:
            iface, _, _, caplen = struct.unpack_from("<4I", data, off + 8)
            if links[iface] == LINKTYPE_NORDIC_BLE:
                yield data[off + 28 : off + 28 + caplen]
        off += size
    if LINKTYPE_NORDIC_BLE not in links:
        raise ValueError("not an nRF Sniffer for Bluetooth LE capture")


def read_connections(path: Path) -> dict[int, list[Packet]]:
    """Data packets by access address, which is different for every connection."""
    found = defaultdict(list)
    for r in read_records(path.read_bytes()):
        # board, u16 length, version, u16 counter, id | 10, flags, channel, rssi, u16 event, u32 us | packet
        if len(r) < 23 or r[6] != EVENT_PACKET_DATA:
            continue
        if r[3] != 3:
            raise ValueError(f"sniffer protocol version {r[3]} is not supported, only 3 (firmware 4.x and 5.0)")
        flags = r[8]
        event, us, address = struct.unpack_from("<HII", r, 11)
        found[address].append(Packet(event, us, bool(flags & 2), bool(flags & 1),
                                     r[21] & 3, r[21] >> 3 & 1, r[22], r[21 : 23 + r[22]]))
    return found


# --- Decryption -------------------------------------------------------------------------

def make_aes_tables() -> tuple[bytes, list[int]]:
    exp, log, x = [0] * 255, [0] * 256, 1
    for i in range(255):
        exp[i], log[x] = x, i
        x ^= x << 1 ^ (0x11B if x & 0x80 else 0)
    sbox, mix = bytearray(256), []
    for i in range(256):
        inv = exp[-log[i] % 255] if i else 0
        s = inv ^ inv << 1 ^ inv << 2 ^ inv << 3 ^ inv << 4
        s = (s ^ s >> 8) & 0xFF ^ 0x63
        sbox[i] = s
        s2 = s << 1 ^ (0x11B if s & 0x80 else 0)
        mix.append(s2 << 24 | s << 16 | s << 8 | s2 ^ s)
    return bytes(sbox), mix


SBOX, MIX0 = make_aes_tables()
MIX1, MIX2, MIX3 = ([t >> n | t << 32 - n & 0xFFFFFFFF for t in MIX0] for n in (8, 16, 24))


def aes_key(key: bytes) -> list[int]:
    w = list(struct.unpack(">4I", key))
    rcon = 1
    for i in range(4, 44):
        t = w[-1]
        if i % 4 == 0:
            b = (t << 8 | t >> 24) & 0xFFFFFFFF
            t = int.from_bytes(b.to_bytes(4, "big").translate(SBOX), "big") ^ rcon << 24
            rcon = rcon << 1 ^ (0x11B if rcon & 0x80 else 0)
        w.append(w[-4] ^ t)
    return w


def aes(w: list[int], block: bytes) -> bytes:
    a, b, c, d = struct.unpack(">4I", block)
    a, b, c, d = a ^ w[0], b ^ w[1], c ^ w[2], d ^ w[3]
    for i in range(4, 40, 4):
        a, b, c, d = (
            MIX0[a >> 24] ^ MIX1[b >> 16 & 255] ^ MIX2[c >> 8 & 255] ^ MIX3[d & 255] ^ w[i],
            MIX0[b >> 24] ^ MIX1[c >> 16 & 255] ^ MIX2[d >> 8 & 255] ^ MIX3[a & 255] ^ w[i + 1],
            MIX0[c >> 24] ^ MIX1[d >> 16 & 255] ^ MIX2[a >> 8 & 255] ^ MIX3[b & 255] ^ w[i + 2],
            MIX0[d >> 24] ^ MIX1[a >> 16 & 255] ^ MIX2[b >> 8 & 255] ^ MIX3[c & 255] ^ w[i + 3],
        )
    s = struct.pack(">4I", a, b, c, d).translate(SBOX)
    last = bytes(s[i] for i in (0, 5, 10, 15, 4, 9, 14, 3, 8, 13, 2, 7, 12, 1, 6, 11))
    return xor(last, struct.pack(">4I", *w[40:44]))


def xor(a: bytes, b: bytes) -> bytes:
    return bytes(x ^ y for x, y in zip(a, b))


def decrypt(session: list[int], iv: bytes, counter: int, pdu: bytes) -> bytes | None:
    """AES-CCM as used by Bluetooth LE, for a packet from the controller. None if the check value is wrong."""
    nonce = counter.to_bytes(5, "little") + iv
    body, mic = pdu[2:-4], pdu[-4:]
    plain = b"".join(
        xor(body[i : i + 16], aes(session, b"\x01" + nonce + (i // 16 + 1).to_bytes(2, "big")))
        for i in range(0, len(body), 16))
    mac = aes(session, b"\x49" + nonce + len(body).to_bytes(2, "big"))
    mac = aes(session, xor(mac, bytes([0, 1, pdu[0] & 0xE3]) + bytes(13)))
    for i in range(0, len(plain), 16):
        mac = aes(session, xor(mac, plain[i : i + 16].ljust(16, b"\0")))
    return plain if xor(mac[:4], aes(session, b"\x01" + nonce + b"\0\0")) == mic else None


def load_keys(arg: str) -> list[bytes]:
    """Possible keys, from 32 hex digits, a file with those, or a U2W flash dump. Tries both byte orders."""
    text, data = arg, b""
    if not re.fullmatch(r"(0x)?[0-9a-fA-F]{32}", text):
        data = Path(arg).read_bytes()
        text = data.strip().decode("ascii", "replace")
    if re.fullmatch(r"(0x)?[0-9a-fA-F]{32}", text):
        found = [bytes.fromhex(text[-32:])]
    else:
        # Pairing records of the U2W patch: s2_proto.c, "v6 record layout"
        found = [data[m.start() + off : m.start() + off + 16]
                 for m in re.finditer(b"S2BD", data) for off in (4, 42, 64, 86)]
        found = [k for k in found if len(k) == 16 and k not in (bytes(16), b"\xff" * 16)]
        if not found:
            raise ValueError(f"{arg}: no Switch 2 pairing key found")
    return list(dict.fromkeys(k for key in found for k in (key, key[::-1])))


def read_reports(slots: dict[int, list[Packet]], keys: list[bytes]) -> dict[int, bytes]:
    """Decrypted Pro Controller 2 input reports by slot."""
    reports: dict[int, bytes] = {}
    request = b""
    sessions: list[list[int]] = []
    iv = b""
    expected = last_slot = tries = 0         # expected: packet counter of the next new packet
    verified = False
    message = b""                            # parts of a split report received so far
    for n, packets in slots.items():
        for p in packets:
            if not p.crc_ok or len(p.pdu) != p.length + 2:
                continue
            if not sessions:
                if p.llid == 3 and p.from_console and p.length == 23 and p.pdu[2] == 0x03:
                    request = p.pdu[13:]     # LL_ENC_REQ: SKDm, IVm
                elif p.llid == 3 and not p.from_console and p.length == 13 and p.pdu[2] == 0x04 and request:
                    skd = request[:8] + p.pdu[3:11]
                    iv = request[8:] + p.pdu[11:]
                    sessions = [aes_key(aes(aes_key(k), skd[::-1])) for k in keys]
                    last_slot = n
                continue
            if p.from_console or p.length < 5:
                continue
            # Repeats keep their counter, and packets the sniffer missed still count.
            limit = expected + 2 * (n - last_slot) + 4
            for session, counter in ((s, c) for c in range(max(expected - 1, 0), limit) for s in sessions):
                plain = decrypt(session, iv, counter, p.pdu)
                if plain is not None:
                    break
            else:
                tries += 1
                if not verified and tries >= KEY_TRIES:
                    raise ValueError("the key does not belong to this connection")
                continue
            if verified and counter < expected:
                continue                     # a repeat
            in_order = verified and counter == expected
            sessions, verified = [session], True
            expected, last_slot = counter + 1, n
            if p.llid == 3:
                continue
            message = plain if p.llid == 2 else message + plain if message and in_order else b""
            if message[4:7] == PRO2_INPUT and len(message) == 7 + PRO2_REPORT_LEN:
                reports[n] = message[7:]
    if not sessions:
        raise ValueError("the start of the encryption is not in the capture, so the key cannot be used")
    if not verified:
        raise ValueError("no packets that can be decrypted")
    return reports


# --- Analysis ---------------------------------------------------------------------------

def by_slot(packets: list[Packet]) -> dict[int, list[Packet]]:
    """Group packets by connection event, with the 16-bit counter and 32-bit time unwrapped."""
    slots: dict[int, list[Packet]] = {}
    event, us = packets[0].event, packets[0].us
    for p in packets:
        event += (p.event - event + 0x8000 & 0xFFFF) - 0x8000
        us += (p.us - us + 0x80000000 & 0xFFFFFFFF) - 0x80000000
        slots.setdefault(event, []).append(p._replace(event=event, us=us))
    return slots


def stretches(slots: dict[int, list[Packet]]) -> list[tuple[float, int, int]]:
    """(interval in ms, first slot, last slot) for every part with one connection interval."""
    starts = [(n, s[0].us) for n, s in sorted(slots.items()) if s[0].from_console]
    out: list[tuple[float, int, int]] = []
    for (n0, t0), (n1, t1) in zip(starts, starts[1:]):
        ms = round((t1 - t0) / (n1 - n0) / 1250) * 1.25
        if out and out[-1][0] == ms:
            out[-1] = (ms, out[-1][1], n1)
        else:
            out.append((ms, n0, n1))
    return [s for s in out if s[2] - s[1] >= MIN_SLOTS]


def split_reports(slots: dict[int, list[Packet]]) -> tuple[list[int], dict[int, str]]:
    """For reports split over several packets: the packet lengths of one report, and a result for each slot."""
    results: dict[int, str] = {}
    messages: list[tuple[list[int], list[int]]] = []      # (slots, packet lengths)
    last_sn, previous = None, None
    for n in sorted(slots):
        if previous is not None and n != previous + 1:
            last_sn = None
        previous = n
        for p in slots[n]:
            if p.from_console:
                continue
            if not p.crc_ok:
                last_sn = None
                continue
            repeat, unknown, last_sn = p.sn == last_sn, last_sn is None, p.sn
            if p.length == 0 or p.llid == 3:
                results.setdefault(n, "no report")
            elif repeat:
                results.setdefault(n, "resent")
            elif p.llid == 2:
                messages.append(([n], [p.length]))
            elif messages and not unknown:
                messages[-1][0].append(n)
                messages[-1][1].append(p.length)
    common = Counter(tuple(lens) for _, lens in messages if sum(lens) >= MIN_REPORT_LEN)
    if not common:
        return [], {}
    report = list(common.most_common(1)[0][0])
    for where, lens in messages:
        for n in where:
            results[n] = "part" if lens == report else "no report"
        if lens == report:
            results[where[-1]] = "new report"
    return report, results


def classify(slots: dict[int, list[Packet]], first: int, last: int, report_len: int) -> list[str]:
    results = []
    last_sn: int | None = None               # None: unknown, because a packet was missed
    for n in range(first, last + 1):
        sent = [p for p in slots.get(n, []) if not p.from_console]
        result = "no report" if sent else "not seen"
        for p in sent:
            if not p.crc_ok:
                last_sn = None
                if result == "no report":
                    result = "not seen"
                continue
            repeat = p.sn == last_sn
            last_sn = p.sn
            if p.llid == 2 and p.length == report_len:
                if not repeat:
                    result = "new report"
                elif result != "new report":
                    result = "resent"
        if not sent:
            last_sn = None
        results.append(result)
    return results


def longest_run(results: list[str]) -> tuple[int, int]:
    """Longest run of slots without a new report, and how many of those were not seen."""
    best = (0, 0)
    run = unseen = 0
    for r in results:
        if r == "new report":
            run = unseen = 0
            continue
        run += 1
        unseen += r == "not seen"
        best = max(best, (run, -unseen))
    return best[0], -best[1]


def motion_sample(report: bytes) -> bytes | None:
    """Accelerometer and gyro values, without the timestamp and orientation that change in every report."""
    if report[14] != MOTION_LEN:
        return None
    return bytes([report[27] >> 4]) + report[28 : 15 + MOTION_LEN]


def print_freshness(name: str, values: list[bytes | None], ms: float) -> None:
    """values: one per slot with a readable new report or without a new report (None = not known)."""
    gaps = []                                # (slots, unknown slots) between two changes
    last: bytes | None = None
    size = unknown = 0
    for v in values:
        size += 1
        if v is None:
            unknown += 1
        elif v != last:
            if last is not None:
                gaps.append((size, unknown))
            last, size, unknown = v, 0, 0
    if size * ms >= PAUSE_MS:
        gaps.append((size, unknown))
    moving = [g for g in gaps if g[0] * ms < PAUSE_MS]
    pauses = [g[0] * ms for g in gaps if g[0] * ms >= PAUSE_MS]
    if moving:
        seconds = sum(s - u for s, u in moving) * ms / 1000
        longest, unseen = max(moving, key=lambda g: (g[0], -g[1]))
        print(f"    New {name} data per second: {len(moving) / seconds:.1f}, while changing ({seconds:.1f} s)")
        print(f"    Longest {name} freeze: {longest * ms:g} ms"
              + (f" (may be shorter: {unseen} slots in it are unknown)" if unseen else ""))
    else:
        print(f"    The {name} data never changed.")
    if pauses:
        print(f"    {name.capitalize()} data unchanged for {PAUSE_MS} ms or more: {len(pauses)} times, up to"
              f" {max(pauses) / 1000:.1f} s. Not counted above: not moved, or frozen.")


def print_contents(results: list[str], first: int, reports: dict[int, bytes], ms: float) -> None:
    sticks: list[bytes | None] = []
    motion: list[bytes | None] = []
    unreadable = 0
    current: bytes | None = None
    for n, result in enumerate(results, first):
        if result == "new report":
            current = reports.get(n)
            unreadable += current is None
        # Without a new report, the console still has the previous data.
        known = current if result != "not seen" else None
        sticks.append(known[5:11] if known else None)
        motion.append(motion_sample(known) if known else None)
    if unreadable:
        print(f"    {unreadable} reports are not readable Pro Controller 2 reports.")
    if any(sticks):
        print_freshness("stick", sticks, ms)
    if any(motion):
        print_freshness("motion", motion, ms)


def print_connection(address: int, packets: list[Packet], keys: list[bytes]) -> bool:
    slots = by_slot(packets)
    report, split = split_reports(slots)
    if not report:
        return False
    report_len = report[0]
    printed = False
    reports: dict[int, bytes] | None = None
    key_error = ""
    if keys:
        try:
            reports = read_reports(slots, keys)
        except ValueError as exc:
            key_error = str(exc)
    for ms, first, last in stretches(slots):
        carrying = [n for n in range(first, last + 1) if split.get(n) == "new report"] if len(report) > 1 else [
                    n for n in range(first, last + 1)
                    if any(p.crc_ok and not p.from_console and p.llid == 2 and p.length == report_len
                           for p in slots.get(n, []))]
        if not carrying or carrying[-1] - carrying[0] < MIN_SLOTS:
            continue
        if len(report) > 1:
            results = [split.get(n, "not seen") for n in range(carrying[0], carrying[-1] + 1)]
        else:
            results = classify(slots, carrying[0], carrying[-1], report_len)
        count = Counter(results)
        total, seen = len(results), len(results) - count["not seen"]
        run, unseen = longest_run(results)
        print(f"\n  Connection {address:08x}, {ms:g} ms slots, {total * ms / 1000:.1f} s of reports"
              f" ({' + '.join(map(str, report))}-byte packets)")
        for name in ("new report", "part", "resent", "no report", "not seen"):
            print(f"    {name:<12}{count[name]:>7}  {count[name] / total * 100:5.1f}%")
        print(f"    New reports per second: {count['new report'] / seen * 1000 / ms:.1f} of {1000 / ms:.1f} possible")
        print(f"    Longest wait for a new report: {(run + 1) * ms:g} ms"
              + (f" (may be shorter: {unseen} slots in it were not seen)" if unseen else ""))
        if reports is not None:
            print_contents(results, carrying[0], reports, ms)
        elif key_error:
            print(f"    Stick and motion data not read: {key_error}.")
        if count["not seen"] > NOT_SEEN_LIMIT * total:
            print("    WARNING: the sniffer missed many packets, so these numbers are not reliable.")
        printed = True
    return printed


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("captures", nargs="+", type=Path, metavar="FILE", help="nRF sniffer capture (.pcapng or .pcap)")
    ap.add_argument("--key", metavar="KEY", help="pairing key: 32 hex digits, a file with those, or a U2W flash dump")
    args = ap.parse_args()
    keys: list[bytes] = []
    if args.key:
        try:
            keys = load_keys(args.key)
        except (OSError, ValueError) as exc:
            ap.error(f"--key: {exc}")
    failed = False
    for path in args.captures:
        print(path.name)
        try:
            connections = read_connections(path)
        except (OSError, ValueError) as exc:
            print(f"  ERROR: {exc}", file=sys.stderr)
            failed = True
            continue
        if not any([print_connection(a, p, keys) for a, p in connections.items()]):
            print(f"  Nothing to measure: no connection with {MIN_SLOTS} or more slots of reports. Start the capture before connecting.")
            failed = True
    return int(failed)


if __name__ == "__main__":
    sys.exit(main())
