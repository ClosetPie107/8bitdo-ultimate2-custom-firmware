# Ultimate 2 Wireless — 2.4G USB Receiver Custom Firmware

[← Back to README](../README.md) · Related: [Ultimate 2 Wireless Controller](u2w-controller.md)

Unofficial open-source firmware patch for the **8BitDo Ultimate 2 Wireless 2.4G USB Receiver** (`PID 0x6013`, stock **v1.06**, Telink).

## Features

- **125 Hz (8 ms) Switch Pro polling over 2.4G:** Fixes a timing bug in stock v1.06 that skipped every other USB tick and capped Switch mode to **62.5 Hz (16 ms)**, bringing it up to **125 Hz (8.0 ms)** to match a wired Nintendo Switch Pro Controller.
- **Switch mode stick centre:** Corrects the stick calibration data stock v1.06 reports to the PC, which made resting sticks read about 0.8% off centre.

> [!WARNING]
> - **Supported hardware ONLY:** **8BitDo Ultimate 2 Wireless 2.4G USB Receiver** (`PID 0x6013`) running **stock v1.06**.
> - The flasher verifies `PID 0x6013`, the bootloader SHA-256, and that v1.06 is installed (and aborts if an official update is staged on the dongle). Pass `--force` only to override the version check when recovering from an interrupted flash.

## Flashing Instructions

Requires **Python 3.10+** and `pip install hidapi`. Turn **off** the U2W controller first so the dongle sits in idle `2dc8:6013` mode.

### 1. Dry-Run (Read-Only)
```bash
python3 tools/u2w_dongle_flash.py
```
*(Pass `--stock <v1.06 file>` to preview the exact byte diff without reading from the dongle.)*

### 2. Flash the 125 Hz Patch
```bash
python3 tools/u2w_dongle_flash.py --execute
```
Reads stock v1.06 from the dongle's built-in staging slot if no local backup exists, updates only 2 sectors, and verifies read-back. **Unplug and replug** the receiver once finished.

### 3. Restore Stock v1.06 (62.5 Hz)
```bash
python3 tools/u2w_dongle_flash.py --restore --execute
```

---

<details>
<summary><strong>Technical details &amp; tests</strong></summary>

- **Root cause & patch:** Stock v1.06 calls its Switch Pro USB task every **8 ms (125 Hz)** (`ms_counter += 8`), but gates `0x30` report transmission at `0x0a1f4` (`+0x51f4`) with `last_tx_ms + 10 > ms_counter` (`tadds r1, #10`). Because `ms_counter` steps by `8`, every odd 8 ms tick is skipped (yielding 16 ms / 62.5 Hz). [`tools/u2w_dongle_flash.py`](../tools/u2w_dongle_flash.py) applies a 1-byte timing fix (`0x0a` → `0x08`) and recalculates the Telink CRC-32 and byte-sum checksums.
- **Stick centre:** Stock sends `0xfff - (raw >> 4)` = `0x800` at rest, but its factory calibration (SPI `0x603d`, flash `0x0d145`) says centre and range are `0x7f0`. The patch sets centre `0x800`, range `0x7ff`, plus the same resting value in `0x21` replies and the initial report.
- **Combined 2.4G stick + IMU packets (experimental, not in the default flash):** Measured in D-Input with both sticks moving: ~910 stick updates/s (was ~650) with IMU still at ~325/s. The patched dongle advertises support in ACK byte 5. A patched controller ([`rf_combo.c`](../patches/u2w/rf_combo.c)) then appends the latest IMU sample to stick packets (19 → 31 bytes) instead of spending a separate packet on it. Any mix with stock or older firmware keeps using separate packets. Code lives in the erased tail of the last app sector (`0xee00..0xefff`) and only runs when the controller sends something. Flash sector `0x5000` is not touched and the checksums are written last, so the bootloader can still restore stock after an interrupted flash. Needs the TC32 toolchain:
  ```bash
  python3 patches/u2w_dongle/build.py --base backups/u2w-dongle-v1.06-full.bin
  # Dry-run; add --execute to flash. --restore --execute goes back to stock.
  python3 tools/u2w_dongle_flash.py --rf-patch patches/u2w_dongle/build/u2w-dongle-v1.06-combined-rf.patch.json
  ```
- **Untouched flash regions:** The bootloader (`0x0000..0x4fff`), intact stock v1.06 staging copy (`0x12000..0x1ce00`, used for automatic bootloader recovery), and pairing records (`0x1e000..0x1ffff`) are never modified.
- **Unit tests:**
  ```bash
  python3 tools/test_u2w_dongle_flash.py
  ```

</details>
