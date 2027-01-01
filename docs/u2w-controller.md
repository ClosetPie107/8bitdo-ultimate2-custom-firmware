# Ultimate 2 Wireless — Controller Custom Firmware

[← Back to README](../README.md) · Related: [Ultimate 2 Wireless 2.4G Receiver](u2w-dongle.md)

Unofficial open-source firmware patches for the **8BitDo Ultimate 2 Wireless Controller** (Xbox layout, `PID 0x6012`, stock **v1.10**). They add **Switch 2 Bluetooth**, **Xbox Bluetooth** (optionally with separate paddles), **wired Switch modes**, **4 Bluetooth slots**, **1000 Hz wired D-Input** and **faster gyro**, and fix **stick freezes** and **Steam Input over Bluetooth on Linux**. Stock 8BitDo Bluetooth, 2.4G and wired XInput keep working.

> [!WARNING]
> - **Supported hardware ONLY:** **8BitDo Ultimate 2 Wireless** (Xbox layout, logical PID `0x6012`) running **stock firmware v1.10**.
> - **Do NOT flash** onto the *Ultimate 2 Bluetooth* (Switch layout), *Ultimate 2C*, or any other controller/version. The flasher checks `CMD_IDENTIFY` and stock SHA-256 before writing anything.
> - Interrupting power or USB mid-write can brick your controller. No proprietary 8BitDo binaries are distributed; the flasher backs up and patches your own stock v1.10 firmware locally.

## Features

- **Switch 2 over Bluetooth**
  - Works as a Pro Controller 2 with gyro, HD Rumble 2 and battery level, at 200 Hz.
  - Reconnects by itself and **wakes the Switch 2 from sleep** with Home.
  - Rear paddles act as **GL / GR**, and **Square (Map)** as **Capture**.
- **Wired Switch modes**
  - Default build: **Pro Controller 2**. Pairing over the cable also pairs Bluetooth.
  - `--variant switch1` build: **Switch 1 Pro Controller**, for Switch 1, Switch 2 and Linux.
  - Remembers your last wired mode and detects a Switch when you just plug it in.
- **Xbox over Bluetooth**, chosen when flashing with `--xbox`
  - **`series` (default):** Xbox Series X|S. Works in the most places, including XInput on Windows (Xbox app / Game Pass). **Square** is **Share**. Paddles are not separate buttons, but you can still map them on the controller with `Paddle + Button + Square`.
  - **`elite`:** Xbox Elite Series 2 with XInput on Windows and **4 separate paddles** in Steam. On Windows this needs Steam's *Xbox Extended Feature Support* driver (*Steam → Settings → Controller*).
  - **`elite-legacy`:** Xbox Elite Series 2 with **4 separate paddles** on **macOS, iOS, iPadOS and tvOS**, and in Steam on Linux (needs the `udev` rule below). No XInput on Windows, so use `elite` there.
- **4 Bluetooth slots** (stock only has 8BitDo mode over Bluetooth)
  - Each D-pad direction remembers its own mode and pairing, so you can switch between devices, even several Switch 2 consoles.
  - Defaults: `Up` and `Down` = 8BitDo, `Left` = Xbox, `Right` = Switch 2.
- **Wired D-Input at 1000 Hz** (hold `B` while plugging in), with gyro, rumble and all 4 extra buttons. Stock only has XInput over USB.
- **Faster gyro:** 333 Hz instead of 133 Hz over 2.4G. It is **400 Hz** in wired D-Input, and over 2.4G with the optional [faster receiver patch](u2w-dongle.md#optional-faster-24g-d-input).
- **Fewer repeated stick positions on the cable**, also in wired XInput.
- **Faster Bluetooth:** 133 reports per second in 8BitDo, Xbox and Switch 1 mode, evenly spaced. Stock is slower and only has 8BitDo mode.
- **Square (Map) as Capture over 2.4G** in the receiver's Switch mode, together with the [receiver patch](u2w-dongle.md).
- **Square (Map) as an extra button in D-Input:** wired, over Bluetooth (8BitDo mode), and over 2.4G with the [receiver patch](u2w-dongle.md). Steam does not show it, but remapping apps can use it, for example for screenshots. See [Using the Square Button](square-button.md).
- **Finer sticks:** 12 bits (4096 steps) instead of 8 (256 steps) in Switch 2, Switch 1 and Xbox mode. D-Input [stays at 8 bits](measurements.md#stick-resolution).
- **Stick freeze fix:** a bug in the controller's stick chip could stop both sticks for about 17 ms now and then. This firmware works around it.
- **Steam Input over Bluetooth on Linux:** Steam now recognises the controller in 8BitDo mode, with gyro and all 4 extra buttons (`L4`, `R4`, `PL`, `PR`).
- **Switch 1 mode over Bluetooth for PC and Mac** (`--variant switch1`): replaces the Switch 2 mode with a Switch 1 Pro Controller for macOS, Linux and other PCs. If gyro does not work there, another app such as Steam may have turned it off.

> [!NOTE]
> **Bluetooth does not work with a Switch 1.** The console needs Bluetooth Classic, and this controller only supports Bluetooth LE. Use the **2.4G receiver** (`Home + Y`, see [u2w-dongle.md](u2w-dongle.md)) or a cable with `--variant switch1` instead.

Report rates of every mode, compared with stock: [Measurements](measurements.md).

## Recommended Bluetooth Mode by Host

| Host | Recommended | Notes |
| --- | --- | --- |
| **Windows** | Xbox (`--xbox series` or `elite`) | XInput and rumble, also outside Steam (Xbox app / Game Pass). For separate paddles in Steam, use `elite` with Steam's *Xbox Extended Feature Support* driver. 8BitDo mode also works in Steam, with gyro and 4 extra buttons, but has no XInput. |
| **Linux / Steam Deck** | Stock 8BitDo, or Xbox (`--xbox elite`) | 8BitDo mode has gyro and all 4 extra buttons in Steam. `elite` has separate paddles without extra setup; `elite-legacy` needs the `udev` rule below. |
| **macOS / iOS / iPadOS / tvOS** | Xbox (`--xbox elite-legacy`) | Separate paddles and rumble. `series` also works, without separate paddles; `elite` is untested. On iPadOS 15 the paddles work in apps like Steam Link, but are not listed in Settings. |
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
| `D-pad + B / X / Y + Home` | Assign that slot's mode (`B` = Stock 8BitDo, `X` = Xbox, `Y` = Switch 2); changing the mode erases that slot's pairing |
| `Home + B / X / Y` | Jump to the last-used slot of that mode (if there is none, the current slot changes to it) |
| Hold `Pair` | Pair the current slot with a new device |

> Holding a rear paddle and pressing **Square** clears that paddle's mapping on the controller (as in stock), so avoid taking a screenshot while holding a paddle.

### 2.4G Dongle (rear switch on **2.4G**, from off)

Stock has the same three modes, but does not remember your choice.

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
| `B` | D-Input (`2dc8:6012`, 1000 Hz, with gyro, rumble and `L4`/`R4`/`PL`/`PR`) |
| `Y` | Wired Nintendo Switch (**Pro Controller 2**, or **Switch 1 Pro** with `--variant switch1`). With the default build, plugging into a Switch 2 also pairs your last-used Switch 2 Bluetooth slot, so it reconnects wirelessly when you unplug. |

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

Checks that this is the right controller, saves a copy of stock v1.10 to `backups/u2w-stock-v1.10.image.bin`, and shows what would change. Nothing is written to the controller. The copy comes from the controller itself, or from 8BitDo if the controller already has this patch.

### 3. Flash the Controller
```bash
python3 tools/flash.py --execute                        # Switch 2 + Xbox Series X|S (default)
python3 tools/flash.py --xbox elite --execute           # Xbox Elite Series 2 (0b22): Windows XInput + Windows/Linux Steam paddles
python3 tools/flash.py --xbox elite-legacy --execute    # Xbox Elite Series 2 (0b05): Apple paddles + Linux Steam (udev rule)
python3 tools/flash.py --variant switch1 --execute      # Switch 1 Pro BLE & wired (combinable with --xbox)
```
Wait ~15–25 seconds until you see `SUCCESS: ... sector(s) flashed and verified`.

### 4. Power-Cycle & Pair
1. Unplug USB and slide the rear switch to **BT**.
2. Power on into the slot you want and hold **Pair**:
   - **Switch 2:** `Home + Right` (or `Home + Y`) → open **Controllers → Change Grip/Order** on the Switch 2.
   - **8BitDo (PC / Steam Deck):** `Home + Up` or `Home + Down` (or `Home + B`).
   - **Xbox:** `Home + Left` (or `Home + X`) → pair `Xbox Wireless Controller`.

> **Linux:** right after pairing, the controller can show up without a product ID (`0000:0000`), and Steam does not recognise it. Turn it off and on once.

## Upgrading, Changing Options or Restoring Stock

Put the controller in USB boot mode first, as above.

- **Upgrade to a newer patch** (when already running custom firmware):
  ```bash
  python3 tools/flash.py --execute
  ```
  - Add the same `--xbox` and `--variant` options as before, otherwise you get the defaults.
  - Always use `tools/` and `dist/` from the same checkout.
  - Your pairings are kept. Only when you come from an old version without Bluetooth slots, pair the Switch 2 once more.
- **Change the `--xbox` option:** run the upgrade command with the new option, then remove the Xbox pairing on your device and pair again. If macOS still shows the old name, reassign the slot (`D-pad + X + Home`).
- **Change between `switch1` and `switch2`:** the Switch slots are shared. If you pair a slot in Switch 1 mode, a Switch 2 that was paired to that slot has to be paired again later. Use a different slot to avoid that.
- **Restore exact stock v1.10:**
  ```bash
  python3 tools/flash.py --restore --execute
  ```
  *(You can also restore stock firmware anytime via 8BitDo's official updater while in `LB + RB + USB` boot mode.)*
- **Optional full 512 KiB flash dump (read-only, saved `0600`):**
  ```bash
  python3 tools/u2w_read_flash.py --boot --start 0 --length 0x80000 -o backups/u2w-full-512k.bin
  ```

---

<details>
<summary><strong>Technical details</strong></summary>

- **Switch 2 BLE:** BLE 5.0 CSA #2 channel selection, 2M PHY, 5 ms (200 Hz) interval, `0x15` pairing handshake + LTK encryption with dual-sector flash bond persistence (`0x2b000` / `0x2c000`), native 30-byte `0x09` motion packing (the form a real controller sends at this rate) with fixed-point quaternion integration, HD Rumble 2 (handle `0x0012`), and UI vibration presets (`0x0A/02`).
- **200 Hz reports to a Switch 2:** Bluetooth LE connections start with a limit of 27 bytes per packet, and the Switch 2 does not ask for more. A report takes 70 bytes with its headers, so it was split over three connection events, and a fourth stayed empty. The controller now asks for 70 bytes itself (`LL_LENGTH_REQ`, sent by stock code 1.1 s after connecting once its limit at `0x844a00` is above 27), and the console accepts. The TX FIFO (`0x844670`) keeps its 640 bytes, but as 8 entries of 80 instead of 16 of 40 ([`csa2.c`](../patches/u2w/csa2.c)). Right after a new pairing the console uses 15 ms, and switches to 5 ms by itself once you continue from the pairing screen.
- **Switch 2 rotation:** The controller adds up the gyro into one rotation for the console, and every gyro sample counts in it. It uses the full 2000°/s of the sensor; up to v1.3.0 it stopped at 500°/s, so fast turns came up short. Rounding in that calculation also made the rotation drift by up to about 0.4°/s. The clock next to it runs at 800 Hz, like a real Pro Controller 2; it was 960 Hz, and a Switch 2 seems to use it for the turning speed, so gyro was about 17% too slow. [`tools/rotation_check.py`](../tools/rotation_check.py) checks the rotation against gravity in wired Switch 2 mode. The sensor itself also has a zero offset (about 0.65°/s on the test controller). The controller measures it whenever it lies completely still for about 3 seconds, removes it from the rotation, and keeps it until it turns off. Offsets up to 10°/s per axis count. Some controllers have a BMI160 sensor, for which the data sheet gives ±3°/s as typical; this is not tested on one.
- **Pairing that got stuck:** When a host connects in pairing mode, stock erases and rewrites the flash sector with its Bluetooth address (`0xd482` → `0xfa14`), which blocks the radio for 60–75 ms. A Switch 2 sends a packet every 15 ms and gives up after 6 without an answer, so pairing sometimes failed, and the controller stayed silent with its light on. Stock needs that write for the new address it makes for each pairing, but this firmware handles addresses itself, so it only wrote back the same data. The call is removed, and the controller now answers the first packet ([`hooks.s`](../patches/u2w/hooks.s)).
- **Switch 1 Bluetooth (`--variant switch1`):** BLE HID over GATT as `057e:2009`, with `0x3F` simple reports, `0x30` full reports with IMU, and `0x21` subcommand replies. PC software such as Steam, SDL and Chromium can turn the IMU off (subcommand `0x40`) or go back to simple reports (`0x03`), until another app changes it again. Switch 1 slots use a different Bluetooth address than Switch 2 slots, so hosts do not reuse a cached GATT table.
- **Bluetooth slots:** Pairing or changing a slot's mode gives that slot a new Bluetooth address. That is why a console paired to a slot no longer finds it after you pair the slot again with the other `--variant`.
- **Wired USB:** Switch 2 build enumerates as `057e:2069` (30-byte compact motion at 250 Hz); Switch 1 build enumerates as `057e:2009` (USB handshake + `0x30` full reports); D-Input (`2dc8:6012`) sends 34-byte reports with Report ID `0x05` rumble at 1000 Hz. Both Switch modes prepare each report shortly before the host asks for it, timed from when it collected the previous one. With a free-running timer, wired Switch 1 mode missed a turn 4–5 times a second. Linux 7.4 and newer have a driver for the Switch 2 mode (`hid-nintendo-switch2-usb`); on older kernels a program such as Steam has to start it. Auto-detection alternates XInput (~1 s) and Switch (~3 s) up to 10 times before settling on XInput.
- **333 Hz IMU & 2.4G radio queue:** Replaces the stock IMU poller (`0xe528`), and with it lowers the `UART cmd 0x17` poll interval from `120,000` ticks (7.5 ms / 133.3 Hz) to `48,000` ticks (3.0 ms / 333 Hz), which stays below the ODR the CH32X035 peer MCU already sets on either sensor (400 Hz on BMI160, 800 Hz on ICM-42670-type parts; no peer MCU flash needed). Caps `type 5` stick/button packets in the shared 4-slot 2.4G RF TX ring buffer (`0x06be` / `0x1360`) to 2 queued entries while always admitting one packet so buttons still get through on a weak link. On stock, stick packets fill that queue, so IMU samples get lost while the sticks move.
- **No gyro requests without gyro:** Stock also polls the IMU in modes that never send its data: any Bluetooth mode, and wired XInput with the rear switch on BT. The new poller skips the Xbox modes and wired XInput, waits for a Bluetooth connection, and in Switch mode follows the console's gyro setting. Every request keeps the stick chip busy for ~0.5 ms.
- **Gyro requests timed to Bluetooth reports:** Up to v1.3.0, the controller asked for gyro data every 3 ms, whenever that fell between two reports. Now the last request goes out just before each report ([`csa2.c`](../patches/u2w/csa2.c)): 2.75 ms before it in 8BitDo and Switch 1 mode (one request per report), and 2 ms before it in Switch 2 mode, with one more every 2.5 ms (two per report at 200 Hz). A reply takes 1.4 ms on average and up to 3 ms. In Switch 2 mode the newest sample is now 0.9 ms old on average when the report is made, instead of 1.9 ms. Measured on the controller with `build.py --imu-log` and [`tools/u2w_imu_log.py`](../tools/u2w_imu_log.py).
- **Stick scan on the cable:** Stock scans buttons and sticks when more than 1 ms has passed since the last scan (RAM `0x794`), so the rest of the main loop pass comes on top, and it scans less often than the sticks update. On the cable, the scan now runs when a new stick frame arrives, as it already did over 2.4G with the faster receiver patch ([`rf_combo.c`](../patches/u2w/rf_combo.c)). D-Input pays for the extra stick data with slightly fewer reports and less gyro data.
- **400 Hz IMU over 2.4G:** When the receiver supports combined stick + IMU packets ([details](u2w-dongle.md)), the controller polls the IMU every 2.5 ms and sends each sample along with a stick packet ([`rf_combo.c`](../patches/u2w/rf_combo.c)). With any other receiver it keeps sending separate packets at 333 Hz.
- **1000 Hz wired D-Input:** Stock contains USB descriptors for D-Input, but never turns that mode on (nothing in v1.10 sets the mode flag at `0x84651b`). This firmware does, replaces the HID report descriptor (`0x1bc8c`), lowers the EP4 IN `bInterval` in the configuration descriptor (`0x1be3d`) from 4 to 1 ms, and polls the IMU at 400 Hz in this mode. Also moves the USB buffers of EP4 IN and EP5 OUT apart (`0x00` / `0x40` instead of `0x50` / `0x70`), because each 34-byte report would overwrite the first 2 bytes of a rumble command that is still waiting (earlier versions of this firmware had that bug, at 250 Hz). XInput gets the stock layout back on the next attach.
- **Square over 2.4G:** The stock button remap drops Square, so a hook in the button scan (`0x569e`) puts the raw bit back before the report is compared and sent. The receiver's Switch mode turns it into Capture, and its D-Input mode into button 16.
- **Square in D-Input:** Wired and Bluetooth D-Input share one stock report function. The code for three of its buttons (`0xe2d8`) is rewritten in the same space to also send Square as button 16 (`0x80` in report byte 9), which the report descriptors already declare.
- **Stick freeze workaround:** The stock stick chip (CH32X035) sometimes misreads its 256-byte receive buffer when it wraps and answers old requests again, which stops both sticks for ~17 ms. Shortly before each wrap, the patch pads one IMU request with zero bytes, so the chip is busy and does not look at the buffer while it wraps ([`peer_uart.c`](../patches/u2w/peer_uart.c)). To know where the buffer wraps on every controller, it sends the stick chip nothing after power-on until its first stick data arrives, and counts the bytes from there.
- **Bluetooth send queue limit:** In stock 8BitDo, Xbox and Switch 1 mode, a new input report is skipped while two or more packets still wait to be sent, so old reports do not pile up and arrive late. One waiting packet is allowed, because hosts such as macOS only acknowledge it at the next connection event.
- **133 Hz reports over Bluetooth:** In 8BitDo, Xbox and Switch 1 mode, stock code decides with a free-running timer when to send a report, so reports are over 8 ms apart on average and some connection events stay empty. The patch times each report to 2 ms before the next connection event ([`csa2.c`](../patches/u2w/csa2.c)), which gives one report per event at a 7.5 ms interval. With less than 2 ms, more reports miss their event and arrive 7.5 ms later.
- **Slow Bluetooth connection on Linux:** Stock lists 25–50 ms as its preferred connection interval (`0x1b558`), but asks for 7.5 ms a second after connecting. BlueZ reads the listed value on the first connection after a fresh pairing or after Bluetooth starts (which can include waking from sleep), and switches to it. That change is still in progress when the controller's request arrives, so the request gets lost and the connection stays at 45 ms until the next reconnect. The patch lists 7.5 ms too, in 8BitDo and Xbox mode.
- **Linux BLE PnP ID fix:** Changes stock v1.10's invalid BLE PnP ID Vendor Source byte from `0x12` → `0x02` so BlueZ exposes `2dc8:6012` to `60-steam-input.rules`.
- **12-bit sticks:** The stick chip sends averaged 12-bit ADC readings as 16-bit values (raw words at `0x846d48` and `0x846d4c`, `0x7fff` at rest). The stock D-Input report keeps only the top 8 bits. The Switch and Xbox reports are built from the top 12 bits of the raw words ([`stick12.h`](../patches/u2w/stick12.h)); the bits below that are mostly noise.
- **Xbox BLE report formats:** `--xbox series` uses a 16-byte Xbox Series X|S (`045e:0b13`) descriptor based on ESP32-BLE-CompositeHID. `--xbox elite` (`045e:0b22`, fw 5.13+) matches the genuine Elite 2 report map (sticks, `Brake`/`Accelerator` triggers, sparse buttons, profile byte, paddle nibble). `--xbox elite-legacy` (`045e:0b05`) uses the 39-byte `8bitdo-ultimate-toolkit` report format with Apple Core Haptics quadratic / SDL linear rumble scaling and live 6-axis IMU in raw report `bytes 23–34`.
- **Flashing safety & layout:** Verifies stock v1.10 (`SHA-256 43d8cd22...`), keeps the RISC-V peer image byte-identical, checks Telink CRC-32 + checksum, writes header sector `0x5000` last, and verifies every sector on read-back. Restoring replaces `[0x5000, 0x2b000)` (including `.cave_tail` at `0x286b0` and `.cave_ext` at `0x28800`) while leaving bond/mode sectors (`0x2b000`/`0x2c000`) untouched.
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
python3 tools/test_u2w_flash.py

# Build a patched image (Xbox Elite 0b05 by default; add --xbox-series or --xbox-modern)
python3 patches/u2w/build.py --base backups/u2w-stock-v1.10.image.bin --variant switch2

# Check that the compiler did not make mistakes in s2_proto.c: simulates the machine code of the last switch2 build
python3 patches/u2w/test_s2_target.py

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

> **Space:** the `switch2` build has 420 bytes left in `.cave` and about 7.5 KB in `.cave_ext` (`0x28800`–`0x2b000`, erased in stock).

> **GATT alignment note:** Switch 2 GATT declaration values share UUID bytes with their value attributes. Keep those UUID pointers word-aligned for the stock ATT lookup. When changing this layout, verify uncached Find Information, Read By Type (`0x2803` and a 128-bit characteristic UUID), and a direct declaration read on hardware.

</details>

<details>
<summary><strong>Credits &amp; references</strong></summary>

### 8BitDo Firmware, Bootloader & Flashing
- [craigmdennis/8bitdo-ultimate-toolkit](https://github.com/craigmdennis/8bitdo-ultimate-toolkit/blob/u2w-xbox-rumble/u2w_xbox/README.md) — Xbox Elite Series 2 (`045e:0b05`) BLE identity, 39-byte HID report layout, paddle mapping, and Core Haptics / SDL rumble scaling
- [Mystfit/ESP32-BLE-CompositeHID](https://github.com/Mystfit/ESP32-BLE-CompositeHID) — Xbox Series X|S (`045e:0b13`) BLE HID descriptor and 16-byte report; [WikDra/esp32-hid-gamepad-bridge](https://github.com/WikDra/esp32-hid-gamepad-bridge) & [lemmingDev/ESP32-BLE-Gamepad](https://github.com/lemmingDev/ESP32-BLE-Gamepad) — Windows `xinputhid` BLE PID allowlist (`0b13`, `0b20`–`0b27`)
- [sibwase/8BitDo-U2W-Enhanced](https://github.com/sibwase/8BitDo-U2W-Enhanced) (PR #6 by Sultan Mahmudov) — Switch 1 Pro Controller BLE HOGP (`057e:2009`) emulation adapted as `--variant switch1`; also the wired Switch 1 reply queue (PR #11) and the Bluetooth send queue limit (PR #23)
- [Strykar](https://github.com/Strykar) (PR #20 by Avinash H. Duduskar) — security fix for Switch 2 pairing over Bluetooth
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
