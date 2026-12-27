# Ultimate 2 Bluetooth — 2.4G USB Receiver Custom Firmware

[← Back to README](../README.md) · Related: [Ultimate 2 Bluetooth Controller](u2bt-controller.md)

Unofficial open-source firmware patch for the **8BitDo Ultimate 2 Bluetooth 2.4G USB Receiver** (`PID 0x6011`, stock **v1.03**, JieLi BR22). Adds **D-Input with 6-axis gyro, rumble, and all 4 extra buttons (`L4`/`R4`/`PL`/`PR`)**, **125 Hz Switch Pro polling**, **runtime mode switching**, and a **USB mode-switch stability fix**.

> [!WARNING]
> - **Supported hardware ONLY:** **8BitDo Ultimate 2 Bluetooth 2.4G USB Receiver** (logical PID `0x6011`, type 98, JieLi BR22).
> - **Do NOT flash** onto the *Ultimate 2 Bluetooth controller*, the *Ultimate 2 Wireless controller*, or the *Ultimate 2 Wireless 2.4G receiver*. The flasher checks `CMD_IDENTIFY == 0x6011` and aborts on any other hardware.
> - Unlike the controller, the 2.4G receiver has **no hardware recovery button**. The flasher never touches the bootloader or config blocks, verifies the device's first-4K CRC before rebooting, and supports `--restore` (or 8BitDo's official updater) as long as the receiver can enter `2dc8:3208` boot mode.
> - No proprietary 8BitDo binaries are distributed; `--fetch` downloads stock public v1.03 directly from 8BitDo's API, verifies its SHA-256, and patches it locally.

## Features

- **D-Input with 6-axis gyro, rumble & all 4 extra buttons:**
  - Replaces stock v1.03's legacy 15-button D-Input mode with the Ultimate 2 34-byte report (sticks, triggers, 24 buttons including `L4`/`R4`/`PL`/`PR`, battery, and 6-axis IMU).
  - Defaults D-Input USB PID to **`2dc8:6012`** so Steam Input and Linux `60-steam-input.rules` immediately expose full gyro, rumble, and paddles (pass `--pid 0x6011` to keep the stock PID).
  - Automatically starts IMU streaming in D-Input mode (**100 Hz** with a stock U2BT controller, or **~238.5 Hz** with the [custom U2BT controller firmware](u2bt-controller.md)) and keeps rumble at full strength alongside gyro.
- **125 Hz (8 ms) Switch Pro polling:**
  - Upgrades Switch Pro (`057e:2009`) polling from stock **83.3 Hz** to a steady **125 Hz (8.0 ms)** matching a wired Switch Pro Controller.
- **Runtime mode switching:**
  - Switch between D-Input Gyro, XInput, Switch Pro, and Default on the fly; your selection is saved in receiver flash across controller restarts and dongle unplugs.
- **USB mode-switch stability fix:**
  - Fixes a stock USB interrupt-IN deadlock that could freeze the receiver for ~4 s or fail USB re-enumeration when switching modes while connected.

## Controls (Runtime Mode Switching)

Hold for **2 seconds** while connected over 2.4G:

| Combo | Mode (persisted in receiver flash) |
| --- | --- |
| `SELECT + B` | **D-Input Gyro** (`2dc8:6012`) |
| `SELECT + X` | **XInput** (`2dc8:310b` active / `2dc8:3109` idle) |
| `SELECT + Y` | **Switch Pro** (`057e:2009`) |
| `SELECT + START` | **Default** (restores stock automatic XInput/Switch boot behavior) |

## Flashing Instructions

Requires **Python 3.10+** and `pip install hidapi`. Plug in your **Ultimate 2 Bluetooth 2.4G receiver** (unplug other 8BitDo devices first, or pass `--path`).

### 1. Dry-Run First (No USB Writes)
```bash
python3 tools/u2bt_flash.py --fetch
```
Downloads stock public v1.03 (cached to `backups/u2bt-dongle-stock-v1.03.dat`), verifies SHA-256 and CRCs, and checks visible receiver interfaces without writing anything.

### 2. Flash the Receiver
```bash
python3 tools/u2bt_flash.py --fetch --execute
```
Automatically reboots the receiver into `2dc8:3208` boot mode, verifies `PID 0x6011`, updates only the application region, verifies checksums, and resets back to app mode. *(If the controller is off afterward, the receiver may briefly enumerate as XInput before settling into `2dc8:3109` idle.)*

### 3. Restore Stock Public v1.03
```bash
python3 tools/u2bt_flash.py --fetch --restore --execute
```
*(Or pass `--base backups/u2bt-dongle-stock-v1.03.dat --restore --execute` offline, or use 8BitDo's official Firmware Updater.)*

### Optional Flags
- `--pid 0x6011` — Keep stock D-Input PID instead of `0x6012`.
- `--name "8BitDo UM 2 Receiver"` — Custom 20-character ASCII USB product string for D-Input mode.
- `--base <path/to/stock.dat>` — Use a local stock public v1.03 `.dat` instead of `--fetch`.

---

<details>
<summary><strong>Technical details</strong></summary>

- **Hardware & flash safety:** JieLi BR22-family SoC (`pi32v2`, firmware type `98`, `JL-BR22`/`br22xx` SDK strings). Only the application region (`>= 0x4000`) is written; `uboot.boot` and `isd_config.ini` are untouched, and JLFS/BANKCB/app CRCs plus the first-4K CRC are verified before rebooting. [`dist/u2bt-dongle-v1.03-dinput-gyro.patch.json`](../dist/u2bt-dongle-v1.03-dinput-gyro.patch.json) contains our compiled `pi32v2` sections and HID descriptor.
- **D-Input 34-byte report & rumble:** Replaces stock v1.03's 145-byte D-Input HID descriptor with a 136-byte Ultimate 2 descriptor preserving stock `0x02`/`0x81` vendor report IDs (`Report ID 0x01`, 34 bytes: hat, sticks, analog/hair-trigger snapped triggers, 24 buttons, battery, 12-byte 6-axis IMU via the shared [`patches/u2bt_common/dinput_34b.h`](../patches/u2bt_common/dinput_34b.h) packer). Automatically sends `[a1 a5 dd 00]` to start IMU streaming and forwards `Report ID 0x05` rumble with keep-alive refresh.
- **125 Hz Switch Pro fix:** Lowers `sys_hi_timer` Switch Pro report interval (`0x1e008b4`) from `12 ms` (83.33 Hz, alternating 8/16 ms) to `8 ms` (125.00 Hz) and lowers `EP 1 IN` `bInterval` (`0x1e11496`) from `8` → `4` (4 ms USB polling) to eliminate USB SOF drift slips.
- **USB interrupt-IN deadlock fix (`usb_g_intr_write` @ `0x1e02384`):** Stock v1.03 calls `usb_g_intr_write()` from Priority-3 `sys_hi_timer` (IRQ 5) using a Priority-1 `jiffies` timeout while blocking Priority-3 USB ISR (IRQ 9), and never clears `usb_configured` on re-enumeration. With runtime mode switching active, switching modes while connected (especially XInput → Switch) could hang until a ~4 s watchdog reset or fail `SET_CONFIGURATION #1` (`-110`). The replacement gates IN writes on `USB_CON0` bit 2 and `USB_STATE_CONFIGURED` (`4`), and replaces the Priority-1 timeout with Priority-6 Timer0 (`2 ms`) plus per-endpoint non-blocking backoff that recovers as soon as the host polls.

</details>

<details>
<summary><strong>Building from source (Developers)</strong></summary>

Requires the JieLi `pi32v2` LLVM toolchain (install to `~/.local/opt/pi32v2` from `https://pkgman.jieliapp.com/s/linux-toolchain`, or set `PI32V2_BIN=/path/to/pi32v2/bin`):

```bash
# Run host unit tests (C report packer, hotkeys, USB TX fix + Python JLFS/repack tests)
cc -std=gnu99 -Wall -Wextra -Werror -DHOST_TEST \
    patches/u2bt_dongle/dinput_gyro.c \
    patches/u2bt_dongle/usb_tx_fix.c \
    patches/u2bt_dongle/test_u2bt_dongle.c -o /tmp/test_u2bt_dongle
/tmp/test_u2bt_dongle
python3 patches/u2bt_dongle/test_u2bt_tools.py

# Rebuild patched .dat and regenerate dist/
python3 patches/u2bt_dongle/build.py \
    --fetch \
    --export-patch dist/u2bt-dongle-v1.03-dinput-gyro.patch.json
```

</details>

<details>
<summary><strong>Credits &amp; references</strong></summary>

- [kagaimiq/jielie](https://kagaimiq.github.io/jielie/datafmt/newfw.html) & [kagaimiq/jl-misctools](https://github.com/kagaimiq/jl-misctools) — JieLi BR22 JLFS/BANKCB container format, ENC/SFC scrambling, and chip-key derivation
- [JieLi `pi32v2` Linux LLVM toolchain](https://pkgman.jieliapp.com/s/linux-toolchain) — Compiler, linker, and disassembler for JieLi `pi32v2`
- [libsdl-org/SDL](https://github.com/libsdl-org/SDL) (`SDL_hidapi_8bitdo.c`) — Ultimate 2 34-byte D-Input report layout and IMU format

</details>
