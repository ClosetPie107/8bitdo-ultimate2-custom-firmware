# Ultimate 2 Wireless — 2.4G USB Receiver Custom Firmware

[← Back to README](../README.md) · Related: [Ultimate 2 Wireless Controller](u2w-controller.md)

Unofficial open-source firmware patch for the **8BitDo Ultimate 2 Wireless 2.4G USB Receiver** (`PID 0x6013`, stock **v1.06**, Telink).

## Features

- **125 Hz Switch Pro mode:** Stock v1.06 only sends every other report in Switch mode (62.5 Hz). This brings it to 125 Hz, the same as a wired Switch Pro Controller.
- **Switch mode stick centre:** Resting sticks no longer read about 0.8% off centre on a PC.
- **Square (Map) as Capture in Switch mode:** Needs an up-to-date [custom controller firmware](u2w-controller.md); stock firmware never sends this button to the receiver.
- **Square (Map) as an extra button in D-Input:** For remapping apps; Steam does not show it. Also needs the custom controller firmware. See [Using the Square Button](square-button.md).
- **Faster D-Input (optional):** More stick updates and 400 Hz gyro instead of 333 Hz, together with the [custom controller firmware](u2w-controller.md). See [below](#optional-faster-24g-d-input).

The first two work with any controller firmware, including stock.

> [!WARNING]
> - **Supported hardware ONLY:** **8BitDo Ultimate 2 Wireless 2.4G USB Receiver** (`PID 0x6013`) running **stock v1.06**.
> - The flasher verifies `PID 0x6013`, the bootloader SHA-256, and that v1.06 is installed (and aborts if an official update is staged on the dongle). It also stops if the receiver's own recovery copy of v1.06 is missing or damaged, because the receiver has no recovery button. Pass `--force` only to override these version and recovery copy checks when recovering from an interrupted flash.

## Flashing Instructions

Requires **Python 3.10+** and `pip install hidapi`. Turn **off** the U2W controller first so the dongle sits in idle `2dc8:6013` mode.

### 1. Dry-Run (Read-Only)
```bash
python3 tools/u2w_dongle_flash.py
```
*(Pass `--base <v1.06 file>` to preview the exact byte diff without reading from the dongle.)*

### 2. Flash the Standard Patch
```bash
python3 tools/u2w_dongle_flash.py --execute
```
Checks the receiver's recovery copy of stock v1.06 first (and uses it if you have no local backup), and checks everything it writes. **Unplug and replug** the receiver when it is done. Your pairing is kept.

### Optional: Faster 2.4G D-Input
```bash
python3 tools/u2w_dongle_flash.py --rf-patch dist/u2w-dongle-v1.06-combined-rf.patch.json --execute
```
Flash this instead of the command above; it includes the other fixes too. It only makes a difference with the current [custom controller firmware](u2w-controller.md). With stock or older controller firmware, the receiver works as usual.

| D-Input, both sticks moving | Stock controller | Standard patch | Faster patch |
| --- | --- | --- | --- |
| New stick positions per second | ~840 | ~650 | ~740 |
| New gyro data per second | ~117 | ~325 | ~395 |

Every mode compared with stock: [Measurements](measurements.md).

To go back, run the standard command again.

### 3. Restore Stock v1.06
```bash
python3 tools/u2w_dongle_flash.py --restore --execute
```

---

<details>
<summary><strong>Technical details &amp; tests</strong></summary>

- **Root cause & patch:** Stock v1.06 calls its Switch Pro USB task every **8 ms (125 Hz)** (`ms_counter += 8`), but gates `0x30` report transmission at `0x0a1f4` (`+0x51f4`) with `last_tx_ms + 10 > ms_counter` (`tadds r1, #10`). Because `ms_counter` steps by `8`, every odd 8 ms tick is skipped (yielding 16 ms / 62.5 Hz). [`tools/u2w_dongle_flash.py`](../tools/u2w_dongle_flash.py) applies a 1-byte timing fix (`0x0a` → `0x08`), changes only sectors `0xa000`, `0xb000`, `0xd000` and `0xe000`, and recalculates the Telink CRC-32 and byte-sum checksums.
- **Stick centre:** Stock sends `0xfff - (raw >> 4)` = `0x800` at rest, but its factory calibration (SPI `0x603d`, flash `0x0d145`) says centre and range are `0x7f0`. The patch sets centre `0x800`, range `0x7ff`, plus the same resting value in `0x21` replies and the initial report.
- **Square as Capture:** The controller firmware adds Square (bit 27) to the button word it sends over 2.4G. The receiver's Switch report code (`0x0b914`) is rewritten in the same space to turn it into the Capture bit. Older firmware on either side just leaves Capture unused.
- **Square in D-Input:** The D-Input report code (`0x0bad2`) is rewritten in the same way to send Square as button 16 (`0x80` in report byte 9), which the stock descriptor already declares.
- **Combined 2.4G stick + IMU packets (`--rf-patch`):** Stock sends sticks and IMU samples as separate packets, so the IMU takes up part of the ~1000 packets/s the link can carry. The patched receiver advertises support in ACK byte 5. A patched controller ([`rf_combo.c`](../patches/u2w/rf_combo.c)) then appends the latest IMU sample to its stick packets (19 → 31 bytes) and polls the IMU at 400 Hz. Any mix with stock or older firmware keeps using separate packets.
  - The code ([`rf_combo_rx.c`](../patches/u2w_dongle/rf_combo_rx.c)) sits in the erased end of the last app sector (`0xee00..0xefff`) and only runs when the controller sends something.
  - Sector `0x5000` is not touched and the checksums are written last, so the bootloader can still restore stock after an interrupted flash.
  - Rebuilding needs the TC32 toolchain: `python3 patches/u2w_dongle/build.py --base backups/u2w-dongle-v1.06-full.bin --out dist/u2w-dongle-v1.06-combined-rf.patch.json`
- **Untouched flash regions:** The bootloader (`0x0000..0x4fff`), intact stock v1.06 staging copy (`0x12000..0x1ce00`, used for automatic bootloader recovery), and pairing records (`0x1e000..0x1ffff`) are never modified.
- **Unit tests:**
  ```bash
  python3 tools/test_u2w_dongle_flash.py
  ```

</details>
