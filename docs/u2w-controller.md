# Ultimate 2 Wireless — Controller Custom Firmware

[← Back to README](../README.md) · Related: [Ultimate 2 Wireless 2.4G Receiver](u2w-dongle.md)

Unofficial open-source firmware patches for the **8BitDo Ultimate 2 Wireless Controller** (Xbox layout, `PID 0x6012`, stock **v1.10**, Telink TLSR8258). Adds native **Nintendo Switch 2 BLE**, **Xbox BLE** (with optional separate paddles), **wired USB Nintendo Switch modes**, **4 universal Bluetooth slots**, **333 Hz IMU polling**, and a **Linux / Steam Input Bluetooth fix**, while keeping stock 8BitDo Bluetooth, 2.4G dongle, and USB modes intact.

> [!WARNING]
> - **Supported hardware ONLY:** **8BitDo Ultimate 2 Wireless** (Xbox layout, logical PID `0x6012`) running **stock firmware v1.10**.
> - **Do NOT flash** onto the *Ultimate 2 Bluetooth* (Switch layout), *Ultimate 2C*, or any other controller/version. The flasher checks `CMD_IDENTIFY` and stock SHA-256 before writing anything.
> - Interrupting power or USB mid-write can brick your controller. No proprietary 8BitDo binaries are distributed; the flasher backs up and patches your own stock v1.10 firmware locally.

## Features

- **Native Nintendo Switch 2 BLE Pro Controller:**
  - 200 Hz (5 ms) BLE 5.0 connection with pairing, bond persistence, and **wake Switch 2 from sleep** with Home.
  - **6-axis gyro & accelerometer**, streaming **HD Rumble 2** + system UI vibration presets, and battery/profile LED reporting.
  - **Rear paddles → GL / GR** and **Square (Map) → Capture**.
- **Wired USB Nintendo Switch modes:**
  - **Switch 2 build (default):** wired **Pro Controller 2** (`057e:2069`) with cable pairing (bond carries over to Bluetooth), HD rumble, and 6-axis motion.
  - **Switch 1 build (`--variant switch1`):** wired **Switch 1 Pro Controller** (`057e:2009`) with rumble and 6-axis IMU (verified on Switch 1, Switch 2, and Linux `hid-nintendo`/Steam).
  - Remembers your last wired mode and **auto-detects Switch consoles** on a plain plug-in.
- **Xbox BLE mode (`Xbox Wireless Controller`), chosen at flash time with `--xbox`:**
  - **`--xbox series` (default):** Xbox Series X|S (`045e:0b13`). Broadest compatibility — native **Windows XInput** over Bluetooth (Xbox app / Game Pass), rumble, battery, and **Square → Share**, plus standard Xbox support on macOS/iOS/iPadOS, Linux, and Steam. No paddle fields (map paddles on-controller via `Paddle + Button + Square`).
  - **`--xbox elite`:** Xbox Elite Series 2 (`045e:0b22`). Native **Windows XInput** + **all 4 independent paddles (`P1`–`P4`)** in **Linux Steam** (out of the box) and **Windows Steam** (requires Steam's *Xbox Extended Feature Support* driver under *Steam → Settings → Controller*).
  - **`--xbox elite-legacy`:** Xbox Elite Series 2 (`045e:0b05`). **All 4 independent paddles (`P1`–`P4`)** and rumble on **macOS / iOS / iPadOS / tvOS** (Apple GameController) and **Linux Steam** (with the `udev` rule below), plus raw 6-axis IMU in the report tail. Generic HID only on Windows (use `elite` on Windows).
  - *Note:* Holding a rear paddle and pressing **Square** clears that paddle's on-controller mapping (stock behavior), so avoid pressing Share/Capture while holding a paddle.
- **4 Universal Bluetooth device slots (persisted across power cycles):**
  - Each D-pad direction (**Up**, **Down**, **Left**, **Right**) stores its own **BLE mode**, **MAC address**, and **pairing bond** (you can even pair multiple Switch 2 consoles).
  - **Factory defaults:** `Up` = Stock 8BitDo, `Down` = Stock 8BitDo, `Left` = Xbox, `Right` = Switch 2.
- **333 Hz IMU polling (up from stock 133.3 Hz):**
  - Raises IMU polling over 2.4G and wired USB to 333 Hz and prevents fast stick movement from starving gyro packets over 2.4G.
- **Linux / Steam Input Bluetooth fix:**
  - Fixes stock v1.10's invalid BLE PnP ID so Linux exposes `2dc8:6012` and Steam grants native gyro + all 4 extra buttons (`L4`, `R4`, `PL`, `PR`) over Bluetooth.
- **Optional Switch 1 Pro BLE variant (`--variant switch1`):**
  - Replaces the Switch 2 BLE mode with **Switch 1 Pro Controller BLE HOGP (`057e:2009`)** for macOS/Linux/PC hosts, and makes wired Hold `Y` a USB Switch 1 Pro Controller. *(PC apps like Steam, SDL, and Chromium may disable the IMU via subcommand `0x40` until another app re-enables it.)*

> [!NOTE]
> **Why Switch 2 Bluetooth only (no Switch 1 Bluetooth)?**
> The Ultimate 2 Wireless uses a **Telink TLSR8258**, which supports **BLE only** (no Bluetooth Classic BR/EDR). Switch 1 requires Bluetooth Classic, whereas Switch 2 uses BLE. For Switch 1, use the **2.4G receiver** (`Home + Y`, see [u2w-dongle.md](u2w-dongle.md)) or wired USB with `--variant switch1`.

## Recommended Bluetooth Mode by Host

| Host | Recommended | Notes |
| --- | --- | --- |
| **Windows** | Xbox (`--xbox series` or `elite`) | Native XInput (Game Pass / non-Steam games) + rumble. Use `elite` + Steam's *Xbox Extended Feature Support* driver for P1–P4 paddles in Steam. Stock 8BitDo mode also works in Steam for gyro + 4 extra buttons (not XInput). |
| **Linux / Steam Deck** | Stock 8BitDo, or Xbox (`--xbox elite`) | Stock mode gives Steam Input gyro + all 4 extra buttons. `--xbox elite` gives P1–P4 paddles using Steam's built-in `udev` rules. `--xbox elite-legacy` also exposes P1–P4 after installing [`tools/udev/61-u2w-xbox-elite.rules`](../tools/udev/61-u2w-xbox-elite.rules). |
| **macOS / iOS / iPadOS / tvOS** | Xbox (`--xbox elite-legacy`) | P1–P4 paddles + rumble via Apple GameController. (`series` works as a standard Xbox controller without paddles; `elite` is untested on Apple platforms. On iPadOS 15 paddles work in apps like Steam Link, though not listed in Settings.) |
| **Switch 2** | Switch 2 mode | Default on `Right` slot. |

Linux `udev` rule (only needed for `--xbox elite-legacy`):
```bash
sudo cp tools/udev/61-u2w-xbox-elite.rules /etc/udev/rules.d/
sudo udevadm control --reload && sudo udevadm trigger
```
Then reconnect the controller and restart Steam.

> **xpadneo note:** Some Linux gaming distros (e.g., Nobara) ship `xpadneo`, which can shift button mappings in non-Steam games for all Xbox modes (Steam is unaffected). Use Stock 8BitDo mode or the kernel `hid-microsoft` driver instead.

## Controls & Mode Switching

### Bluetooth (rear switch on **BT**, from off)

| Combo | Action |
| --- | --- |
| `Home` | Reconnect to the **last-used** slot |
| `Home + Up / Down / Left / Right` | Recall that slot in its saved BLE mode |
| `D-pad + B / X / Y + Home` | Assign that slot's mode (`B` = Stock 8BitDo, `X` = Xbox, `Y` = Switch 2); changing mode resets its MAC & bond for clean pairing |
| `Home + B / X / Y` | Jump to the last-used slot of that mode (or reassign active slot if none) |

### 2.4G Dongle (rear switch on **2.4G**, from off)

| Combo | Mode (remembered across power cycles) |
| --- | --- |
| `Home` | Last-used 2.4G mode (defaults to XInput) |
| `Home + X` | XInput |
| `Home + B` | D-Input |
| `Home + Y` | Switch Pro |

### Wired USB (cold boot or hot-plug)

The controller remembers the last wired mode you selected (defaults to XInput). Wired gyro works with the rear switch in **either** position (BT or 2.4G).

| Hold while plugging in | Mode |
| --- | --- |
| *(none)* | Last-used wired mode. If XInput is saved, waits ~1 s for a PC XInput driver; if none responds, alternates to wired Switch mode so plugging into a Switch just works. *(On hosts without XInput like macOS, pick D-Input `B` once to avoid reconnect probing.)* |
| `X` | XInput (`2dc8:310b`, stock) |
| `B` | D-Input (`2dc8:6012`, 1000 Hz with 6-axis gyro, `L4`/`R4`/`PL`/`PR`, and rumble) |
| `Y` | Wired Nintendo Switch (**Pro Controller 2** on default build; **Switch 1 Pro** on `--variant switch1`). On Switch 2, cable pairing stores the bond in your last-used Switch 2 Bluetooth slot so unplugging reconnects wirelessly. |

## Flashing Instructions

### Prerequisites
1. Update your controller to **stock v1.10** using 8BitDo's official Ultimate Software / Firmware Updater.
2. Install **Python 3.10+** and `pip install hidapi`.

### 1. Enter USB Boot Mode
1. Unplug the controller and power it **off** (hold **Home** until LEDs turn off).
2. Hold **LB + RB** together and plug the controller into your PC via **USB**.
3. Release the bumpers. The controller enumerates as `2dc8:3208`.

### 2. Dry-Run First (Read-Only)
```bash
python3 tools/flash.py
```
*(Use `sudo` on Linux if `/dev/hidraw*` requires root.)*

Verifies the device is a U2W (`0x6012`) running stock v1.10, saves a local backup to `backups/u2w-stock-v1.10.image.bin`, verifies the patch in memory, and prints which sectors would change without writing anything.

### 3. Flash the Controller
```bash
python3 tools/flash.py --execute                        # Switch 2 + Xbox Series X|S (default)
python3 tools/flash.py --xbox elite --execute           # Xbox Elite Series 2 (0b22): Windows XInput + Windows/Linux Steam paddles
python3 tools/flash.py --xbox elite-legacy --execute    # Xbox Elite Series 2 (0b05): Apple paddles + Linux Steam (udev rule)
python3 tools/flash.py --variant switch1 --execute      # Switch 1 Pro BLE & wired (combinable with --xbox)
```
Wait ~15–25 seconds until you see `SUCCESS: ... sector(s) flashed and verified`.

> **Switching `--xbox` profiles later:** Re-flash with the new choice and **remove + re-pair** the Xbox slot on your host so the OS drops cached descriptors/names. On macOS, reassign the slot (`D-pad + X + Home`) if apps still show an older cached name. On Linux, if the first connection after pairing shows `0000:0000`, power-cycle the controller once.

### 4. Power-Cycle & Pair
1. Unplug USB and slide the rear switch to **BT**.
2. Power on into your target slot and hold **Pair**:
   - **Switch 2:** `Home + Right` (or `Home + Y`) → open **Controllers → Change Grip/Order** on Switch 2. *(Upgrading from a pre-slots build requires a one-time re-pair.)*
   - **Stock 8BitDo (PC / Steam Deck):** `Home + Up` or `Home + Down` (or `Home + B`).
   - **Xbox BLE:** `Home + Left` (or `Home + X`) → pair `Xbox Wireless Controller`.

## Upgrading or Restoring Stock v1.10

- **Upgrade to a newer patch** (when already running custom firmware):
  ```bash
  python3 tools/flash.py --base backups/u2w-stock-v1.10.image.bin --execute
  ```
  Always use `tools/` and `dist/` from the same checkout.
- **Restore exact stock v1.10:**
  ```bash
  python3 tools/flash.py --restore backups/u2w-stock-v1.10.image.bin --execute
  ```
  *(You can also restore stock firmware anytime via 8BitDo's official updater while in `LB + RB + USB` boot mode.)*
- **Optional full 512 KiB flash dump (read-only, saved `0600`):**
  ```bash
  python3 tools/u2w_read_flash.py --boot --start 0 --length 0x80000 -o backups/u2w-full-512k.bin
  ```

---

<details>
<summary><strong>Technical details</strong></summary>

- **Switch 2 BLE:** BLE 5.0 CSA #2 channel selection, 2M PHY, 5 ms (200 Hz) interval, `0x15` pairing handshake + LTK encryption with dual-sector flash bond persistence (`0x2b000` / `0x2c000`), native 40-byte `0x09` motion packing with fixed-point quaternion integration, HD Rumble 2 (handle `0x0012`), and UI vibration presets (`0x0A/02`).
- **Wired USB:** Switch 2 build enumerates as `057e:2069` (30-byte compact motion at 250 Hz); Switch 1 build enumerates as `057e:2009` (USB handshake + `0x30` full reports); D-Input (`2dc8:6012`) sends 34-byte reports with Report ID `0x05` rumble at 1000 Hz. Auto-detection alternates XInput (~1 s) and Switch (~3 s) up to 10 times before settling on XInput.
- **333 Hz IMU & 2.4G RF fix:** Lowers the Telink `UART cmd 0x17` IMU poll interval (`0xe5bc` and wired USB) from `120,000` ticks (7.5 ms / 133.3 Hz) to `48,000` ticks (3.0 ms / 333 Hz), which stays below the ODR the CH32X035 peer MCU already sets on either sensor (400 Hz on BMI160, 800 Hz on ICM-42670-type parts; no peer MCU flash needed). Caps `type 5` stick/button packets in the shared 4-slot 2.4G RF TX ring buffer (`0x06be` / `0x1360`) to 2 queued entries while always admitting one packet so buttons still get through on a weak link. Measured over 1000 Hz 2.4G D-Input in a 25 s line-of-sight stress test (continuous stick swirling + 100 Hz rumble): `~325 Hz` fresh IMU (`p50 = 3.0 ms`, `p99 = 5.0 ms`, 2 gaps > 10 ms, max 16 ms) alongside `~635 Hz` sticks.
- **1000 Hz wired D-Input:** Lowers the EP4 IN `bInterval` in the stock D-Input configuration descriptor (`0x1be3d`) from 4 to 1 ms, and polls the IMU at 400 Hz in this mode. Also moves the USB buffers of EP4 IN and EP5 OUT apart (`0x00` / `0x40` instead of `0x50` / `0x70`), because each 34-byte report overwrote the first 2 bytes of a rumble command that was still waiting. XInput gets the stock layout back on the next attach.
- **Stick freeze workaround:** The stock stick chip (CH32X035) sometimes misreads its 256-byte receive buffer when it wraps and answers old requests again, which stops both sticks for ~17 ms. The patch pads one IMU request shortly before each wrap, so the chip is busy while it happens ([`peer_uart.c`](../patches/u2w/peer_uart.c)). No freezes in 5 minutes of wired D-Input (up to 6 before).
- **Bluetooth send queue limit:** In stock 8BitDo, Xbox and Switch 1 mode, a new input report is skipped while two or more packets still wait to be sent, so old reports do not pile up and arrive late.
- **Linux BLE PnP ID fix:** Changes stock v1.10's invalid BLE PnP ID Vendor Source byte from `0x12` → `0x02` so BlueZ exposes `2dc8:6012` to `60-steam-input.rules`.
- **Xbox BLE report formats:** `--xbox series` uses a 16-byte Xbox Series X|S (`045e:0b13`) descriptor based on ESP32-BLE-CompositeHID. `--xbox elite` (`045e:0b22`, fw 5.13+) matches the genuine Elite 2 report map (sticks, `Brake`/`Accelerator` triggers, sparse buttons, profile byte, paddle nibble). `--xbox elite-legacy` (`045e:0b05`) uses the 39-byte `8bitdo-ultimate-toolkit` report format with Apple Core Haptics quadratic / SDL linear rumble scaling and live 6-axis IMU in raw report `bytes 23–34`.
- **Flashing safety & layout:** Verifies stock v1.10 (`SHA-256 43d8cd22...`), keeps the RISC-V peer image byte-identical, checks Telink CRC-32 + checksum, writes header sector `0x5000` last, and verifies every sector on read-back. Restoring replaces `[0x5000, 0x28800)` (including `.cave_tail` at `0x286b0`) while leaving bond/mode sectors (`0x2b000`/`0x2c000`) untouched.
- **Hardware ID notes:** Radio MCU is **Telink TLSR8258** (QFN48, per [FCC ID `2AOWF-24GULT2` internal photos](https://fccid.io/2AOWF24GULT2/Internal-Photos/Internal-Photos-8068309)). Peer MCU is **WCH CH32X035** (stock v1.09/v1.10 handle UART4 at `0x40004c00` on IRQ 43, matching [CH32X035 SDK](https://github.com/openwch/ch32x035/blob/main/EVT/EXAM/SRC/Peripheral/inc/ch32x035.h) vs. IRQ 61/66 on [CH32V20x](https://github.com/openwch/ch32v20x/blob/main/EVT/EXAM/SRC/Peripheral/inc/ch32v20x.h); also confirmed on hardware by [Biase-d](https://gist.github.com/barraIhsan/783a82bcf32bed896c85d27dbb8018a5?permalink_comment_id=6490288)).

</details>

<details>
<summary><strong>Building from source (Developers)</strong></summary>

Requires the Telink `tc32-elf-gcc` toolchain (on `PATH`, at `~/.local/opt/tc32/bin`, or via `TC32_BIN=/path/to/tc32/bin`) and a local stock v1.10 image (`backups/u2w-stock-v1.10.image.bin` or `u2w-1.10.dat`):

```bash
# Run host unit tests
cc -std=gnu99 -Wall -Wextra -Werror -DHOST_TEST \
    patches/u2w/csa2.c patches/u2w/s2_gatt.c patches/u2w/s2_proto.c patches/u2w/test_s2_proto.c -o /tmp/test_s2_proto
/tmp/test_s2_proto
cc -std=gnu99 -Wall -Wextra -Werror -DHOST_TEST \
    patches/u2w/elite.c patches/u2w/test_elite.c -o /tmp/test_elite
/tmp/test_elite
for xbox in "-DELITE_SERIES" "-DELITE_SERIES -DELITE_MODERN"; do
  cc -std=gnu99 -Wall -Wextra -Werror -DHOST_TEST $xbox \
      patches/u2w/elite.c patches/u2w/test_elite_xbox.c -o /tmp/test_elite_xbox && /tmp/test_elite_xbox
done
python3 patches/u2w/test_csa2.py
cc -std=gnu99 -Wall -Wextra -Werror -DHOST_TEST patches/u2w/rf_combo.c \
    patches/u2w_dongle/rf_combo_rx.c patches/u2w/test_rf_combo.c -o /tmp/test_rf_combo && /tmp/test_rf_combo
cc -std=gnu99 -Wall -Wextra -Werror -DHOST_TEST patches/u2w/peer_uart.c \
    patches/u2w/test_peer_uart.c -o /tmp/test_peer_uart && /tmp/test_peer_uart

# Build a patched image (Xbox Elite 0b05 by default; add --xbox-series or --xbox-modern)
python3 patches/u2w/build.py --base backups/u2w-stock-v1.10.image.bin --variant switch2

# Regenerate dist/ with all --xbox choices
python3 patches/u2w/export_dist.py --base backups/u2w-stock-v1.10.image.bin \
    --variant switch2 --out dist/u2w-v1.10-switch2.patch.json

# Optional Switch 1 Pro BLE HOGP variant
cc -std=gnu99 -Wall -Wextra -Werror -DHOST_TEST -DSW1_MODE \
    patches/u2w/csa2.c patches/u2w/sw1_gatt.c patches/u2w/sw1_proto.c patches/u2w/test_sw1_proto.c -o /tmp/test_sw1_proto
/tmp/test_sw1_proto
python3 patches/u2w/export_dist.py --base backups/u2w-stock-v1.10.image.bin \
    --variant switch1 --out dist/u2w-v1.10-switch1.patch.json
```

> **GATT alignment note:** Switch 2 GATT declaration values share UUID bytes with their value attributes. Keep those UUID pointers word-aligned for the stock ATT lookup. When changing this layout, verify uncached Find Information, Read By Type (`0x2803` and a 128-bit characteristic UUID), and a direct declaration read on hardware.

</details>

<details>
<summary><strong>Credits &amp; references</strong></summary>

### 8BitDo Firmware, Bootloader & Flashing
- [craigmdennis/8bitdo-ultimate-toolkit](https://github.com/craigmdennis/8bitdo-ultimate-toolkit/blob/u2w-xbox-rumble/u2w_xbox/README.md) — Xbox Elite Series 2 (`045e:0b05`) BLE identity, 39-byte HID report layout, paddle mapping, and Core Haptics / SDL rumble scaling
- [Mystfit/ESP32-BLE-CompositeHID](https://github.com/Mystfit/ESP32-BLE-CompositeHID) — Xbox Series X|S (`045e:0b13`) BLE HID descriptor and 16-byte report; [WikDra/esp32-hid-gamepad-bridge](https://github.com/WikDra/esp32-hid-gamepad-bridge) & [lemmingDev/ESP32-BLE-Gamepad](https://github.com/lemmingDev/ESP32-BLE-Gamepad) — Windows `xinputhid` BLE PID allowlist (`0b13`, `0b20`–`0b27`)
- [sibwase/8BitDo-U2W-Enhanced](https://github.com/sibwase/8BitDo-U2W-Enhanced) (PR #6 by Sultan Mahmudov) — Switch 1 Pro Controller BLE HOGP (`057e:2009`) emulation adapted as `--variant switch1`
- [Crazyawk/8bitdo-ultimate2c-macos-rumble](https://github.com/Crazyawk/8bitdo-ultimate2c-macos-rumble) — Telink `0x3208` boot-mode backup and flashing protocol
- [ascendedent/8bitdo-Linux-Software](https://github.com/ascendedent/8bitdo-Linux-Software) — Ultimate 2 protocol framing, device IDs, and firmware notes
- [crackheadakira/8BitDoRetroKeyboardFlasher](https://github.com/crackheadakira/8BitDoRetroKeyboardFlasher) — 8BitDo Telink HID flashing precedent
- [aeromodes/8cryptdo](https://github.com/aeromodes/8cryptdo) — 8BitDo `.dat` firmware encryption/decryption reference
- [fwupd/fwupd (`plugins/ebitdo`)](https://github.com/fwupd/fwupd/tree/main/plugins/ebitdo) & [fwupd/8bitdo-firmware](https://github.com/fwupd/8bitdo-firmware) — Legacy 8BitDo HID firmware format and archive
- [libsdl-org/SDL](https://github.com/libsdl-org/SDL) (`SDL_hidapi_8bitdo.c`) — Ultimate 2 Wireless IMU axis orientation and scale

### Telink TLSR8258 & TC32 Tooling
- [Telink Platform SDK Handbook](https://doc.telink-semi.cn/doc/en/software/res/sdk/driver/platform_sdk_handbook_en/) & [telink-semi/tc_ble_single_sdk](https://github.com/telink-semi/tc_ble_single_sdk) — `TLNK` image layout, flash/OTA flow, and BLE stack conventions
- [flyskywhy/tc32](https://github.com/flyskywhy/tc32) — Prebuilt `tc32-elf-*` GCC toolchain binaries
- [rgov/Ghidra_TELink_TC32](https://github.com/rgov/Ghidra_TELink_TC32) & [HackSucks/OpenTC32](https://github.com/HackSucks/OpenTC32) — TC32 Ghidra tooling

### Switch 2 BLE Protocol & Motion
- [ndeadly/switch2_controller_research](https://github.com/ndeadly/switch2_controller_research) — Switch 2 BLE GATT layout, pairing handshake, commands, rumble captures, and wired USB captures
- [novakpetya/linux-switch2](https://github.com/novakpetya/linux-switch2) — Native 40-byte `0x09` motion decoding, 30-byte USB compact motion, projective quaternion codec, and calibration layout
- [espp Switch 2 Pro BLE documentation](https://esp-cpp.github.io/espp/ble/switch2_pro.html) — Device-side Switch 2 BLE reference
- [Reverse Engineering the Switch 2 Pro Controller's Bluetooth Protocol](https://leonsnotes.ca/2026/04/04/reverse-engineering-the-switch-2-pro-controllers-bluetooth-protocol/) — Protocol analysis notes

</details>
