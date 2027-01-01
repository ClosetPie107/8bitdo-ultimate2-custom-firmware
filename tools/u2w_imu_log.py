#!/usr/bin/env python3
"""Show the logs of a U2W test build made with build.py --imu-log: how old is the gyro data in Bluetooth reports?

    python3 tools/u2w_read_flash.py --boot --start 0x2a000 --length 0x1000 -o imu-log.bin
    python3 tools/u2w_imu_log.py imu-log.bin

The build takes turns between the old timer (a request every 3 ms) and several lead times (IMU_LEAD_* in csa2.c),
512 reports each, and saves one log at each disconnect. Flashing any build erases the logs.
"""
import struct
import sys
from pathlib import Path


def stats(bins: list[int], step: float) -> str:
    n = sum(bins)
    if not n:
        return "no data"

    def pct(p: float) -> float:
        left = n * p
        for i, b in enumerate(bins):
            left -= b
            if left <= 0:
                break
        return (i + 1) * step

    mean = sum((i + 0.5) * step * b for i, b in enumerate(bins)) / n
    return f"average {mean:.2f} ms, half within {pct(.5):.1f}, 90% {pct(.9):.1f}, 99% {pct(.99):.1f}, 99.9% {pct(.999):.1f}"


def main() -> None:
    if len(sys.argv) != 2 or sys.argv[1].startswith("-"):
        sys.exit(__doc__)
    data = Path(sys.argv[1]).read_bytes()
    for off in range(0, len(data), 0x200):
        if data[off : off + 4] != b"LOG2":
            continue
        interval, mode, _, *v = struct.unpack_from("<H2B4H40H4H16H128H", data, off + 8)
        lead, latency, reports, samples, age = v[:4], v[4:44], v[44:48], v[48:64], v[64:]
        print(f"== {'D-Input' if mode else 'Switch 2'}, connection interval {interval / 1000:g} ms")
        print("  request to reply:", stats(latency, .128))
        for k in range(4):
            n = max(1, reports[k])
            print(f"  {f'lead {lead[k] / 1000:g} ms' if lead[k] else 'old timer':11s} {reports[k]:5d} reports; new samples per report: "
                  + ", ".join(f"{i}{'+' if i == 3 else ''}: {s / n:.1%}" for i, s in enumerate(samples[4 * k : 4 * k + 4]))
                  + "; age " + stats(age[32 * k : 32 * k + 32], .256))


if __name__ == "__main__":
    main()
