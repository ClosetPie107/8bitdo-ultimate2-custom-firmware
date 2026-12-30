# Ultimate 2 Bluetooth — Controller Custom Firmware

[← Back to README](../README.md) · Related: [Ultimate 2 Bluetooth 2.4G Receiver](u2bt-dongle.md)

Unofficial open-source firmware patch for the **8BitDo Ultimate 2 Bluetooth Controller** (Switch layout, `PID 0x600f`, stock **v2.02**, Yichip `YC3121-L`). It adds **D-Input over Bluetooth and USB** (stock has no D-Input mode), **Xbox over Bluetooth**, **4 Bluetooth slots**, **choosing the USB mode while plugging in**, and **faster wired XInput and 2.4G gyro**. Stock Switch and Switch 2 Bluetooth (including waking the Switch 2) and 2.4G XInput keep working as before.

> [!WARNING]
> - **Supported hardware ONLY:** **8BitDo Ultimate 2 Bluetooth Controller** (Switch layout, logical PID `0x600f`, type 97) running **stock firmware v2.02** (or v2.01).
> - **Do NOT flash** onto the *Ultimate 2 Wireless* (`0x6012`), the *Ultimate 2 Bluetooth 2.4G receiver* (`0x6011`), or any other controller/version. The flasher checks `CMD_IDENTIFY == 0x600f` and requires installed version `202` (v2.02) or `201` (v2.01) before erasing anything.
> - If anything goes wrong, power off (hold **Home** ~15 s if needed), hold **LB + RB** while plugging in USB to enter `2dc8:3208` boot mode, and restore stock v2.02 with `--restore` or 8BitDo's official updater.
> - No proprietary 8BitDo binaries are distributed; the flasher downloads stock v2.02 directly from 8BitDo, verifies its SHA-256, and patches it locally.

## Features

- **D-Input over Bluetooth and USB**
  - Gyro, rumble and all 4 extra buttons (`L4`, `R4`, `PL`, `PR`) in Steam, without the 2.4G receiver. Stock has no D-Input mode.
  - **Square** is sent as an extra button. Steam does not show it, but remapping apps can use it, for example for screenshots. See [Using the Square Button](square-button.md).
- **Xbox over Bluetooth**, chosen when flashing with `--xbox`
  - **`one-s` (default):** Xbox One S. Works in the most places, including XInput on Windows, Linux and iPadOS 15.
  - **`elite`:** Xbox Elite Series 2 with **4 separate paddles** (`P1` = `R4`, `P2` = `PR`, `P3` = `L4`, `P4` = `PL`). Works on Windows, Linux and Android.
- **4 Bluetooth slots** (stock only has Switch mode over Bluetooth)
  - Each D-pad direction remembers its own mode and pairing, so pairing a PC or phone never replaces your Switch pairing.
  - Defaults: `Up` = D-Input, `Down` = Switch, `Left` = Xbox, `Right` = Switch (this one can wake a Switch 2).
- **Choose the USB mode while plugging in** (stock picks XInput or Switch Pro by itself)
  - Hold `B` for D-Input, `X` for XInput or `Y` for Switch Pro. The controller remembers your choice.
- **Faster wired XInput:** a report every 3 ms instead of 4 ms. Wired D-Input runs at 3 ms too.
- **Faster Bluetooth Switch Pro mode on PC:** ~132 reports per second. On stock, Linux gets only ~76, unevenly spaced.
- **Faster 2.4G gyro:** 250 Hz instead of 100 Hz. D-Input over 2.4G needs the [custom receiver firmware](u2bt-dongle.md).

### Measured Speed

On Linux. Your Bluetooth adapter and distance affect the wireless numbers.

| Connection | Reports per second | New gyro data per second | Stock |
| --- | --- | --- | --- |
| Wired D-Input | ~334 | ~334 | not in stock |
| Wired XInput | ~324 | – | ~214 |
| Wired Switch Pro | 125 | 125 | ~101 |
| 2.4G D-Input, custom receiver firmware | ~246 | ~246 | not in stock *(100 with custom receiver)* |
| 2.4G XInput | ~250 | – | ~231 |
| 2.4G Switch Pro, custom receiver firmware | 125 | 125 | 83 *(from its 12 ms timer, not measured)* |
| Bluetooth, D-Input | ~132 | ~132 | not in stock |
| Bluetooth, Xbox | ~132 | – | not in stock |
| Bluetooth, Switch Pro | ~132 | ~132 | ~76 |

Every mode compared with stock: [Measurements](measurements.md).

In the D-Input modes, every report has new gyro data; in Switch Pro mode, each report's three motion slots form a sliding window with one new sample per report. On Linux, Bluetooth drops to about 90 reports per second while a game sends rumble commands non-stop, and recovers within half a second.

## Controls & Mode Switching

With the rear slider on **Bluetooth**, turn the controller on with one of these. Keep holding the buttons for about 1.5 seconds:

| Combo | Action |
| --- | --- |
| `Home` | Reconnect to the **last-used** slot (defaults to `Right` / Switch) |
| `Home + Up / Down / Left / Right` | Recall that slot in its saved mode |
| `Home + D-pad + B / X / Y` | Assign that slot's mode (`B` = D-Input, `X` = Xbox, `Y` = Switch); changing the mode erases that slot's pairing |
| `Home + B` / `Home + X` / `Home + Y` | Jump to a D-Input, Xbox or Switch slot (if there is none, the current slot changes to it) |
| Hold `Pair` (~1–2 s) | Pair the current slot. It shows up as `8BitDo Ultimate 2 Controller`, `Xbox Wireless Controller` or `Pro Controller` |

> **Tips**
> - Only the **`Right`** slot can wake a Switch 2, so pair your Switch 2 there.
> - Each slot holds one pairing. For two PCs, use two slots, for example `Up` for one and `Home + Down + B` for the other.
> - If a PC no longer finds the controller after you paired that slot with something else, remove the old pairing on that PC first.

### Wired USB (cold boot or hot-plug, rear switch in BT or 2.4G)

The controller remembers the last wired mode you selected (default: XInput):

| Hold while plugging in | Mode |
| --- | --- |
| *(none)* | Last-used wired mode. If that is XInput and no PC responds, it tries Switch Pro, so plugging into a Switch just works. |
| `B` | **D-Input** (`2dc8:6012`), with gyro, rumble and `L4`/`R4`/`PL`/`PR` |
| `X` | **XInput** (`2dc8:310b`) |
| `Y` | **Switch Pro** (`057e:2009`), right away without trying XInput first |

*(Hold **`LB + RB`** while plugging in from off to enter `2dc8:3208` USB boot mode as usual.)*

## Host Compatibility

| Host | Status | Notes |
| --- | --- | --- |
| **Windows** | Verified | D-Input and Xbox (`one-s` and `elite`) over Bluetooth. The `elite` paddles are untested on Windows. |
| **Linux / Steam Input** | Verified | All modes, with rumble. All 4 paddles work in `elite`. |
| **iPadOS 15** | Verified (`one-s`) | Pairing with `elite` times out, so use `one-s`. |
| **Android** | Verified (`elite`) | All buttons, triggers, sticks and paddles. `one-s` should work too, without separate paddles. |
| **Switch / Switch 2** | Verified | Works as in stock, including waking the Switch 2. |
| **macOS / newer iPadOS** | Untested | `one-s` or D-Input over Bluetooth, and wired D-Input, should work. |

## Flashing Instructions

### Prerequisites
1. Update your controller to **stock v2.02** using 8BitDo's official Ultimate Software / Firmware Updater. You can skip this if it is on v2.01, with or without this patch.
2. Install **Python 3.10+** and `pip install hidapi`.

### 1. Enter USB Boot Mode
1. Unplug the controller and turn it **off** (hold **Home** ~3 s until LEDs turn off).
2. Hold **LB + RB** together and plug the controller into your PC via **USB**.
3. Release the bumpers. The controller enumerates as `2dc8:3208`.

### 2. Dry-Run First (Read-Only)
```bash
python3 tools/u2bt_ctrl_flash.py
```
*(Use `sudo` on Linux if `/dev/hidraw*` requires root.)*

Downloads stock v2.02 from 8BitDo (and keeps a copy in `backups/`), checks that this is the right controller, and backs up your pairings to `backups/`. Nothing is written to the controller.

### 3. Flash the Controller
```bash
python3 tools/u2bt_ctrl_flash.py --execute                # Xbox One S (045e:02fd, default)
python3 tools/u2bt_ctrl_flash.py --xbox elite --execute   # Xbox Elite Series 2 (045e:0b05, 4 paddles)
```
Wait ~1–2 minutes until you see `application and persistent records verified`, `save-info OK`, and `reset sent`.

To upgrade later, run the same command again with the same options. This also works from the v2.01 version of this patch. Your pairings are kept. If you change the `--xbox` option, remove the Xbox pairing on your device and pair again.

#### Optional: D-Input Product ID (`--pid`)

In D-Input mode, the controller identifies as an Ultimate 2 **Wireless** (`0x6012`) by default. Add `--pid 0x6011` to identify as an Ultimate 2 **Bluetooth** instead, over both cable and Bluetooth. The [receiver](u2bt-dongle.md) has the same option.

| | `0x6012` (default) | `0x6011` |
| --- | --- | --- |
| **Support** | Wider: also works with older versions of Steam and SDL | Needs a recent Steam, or SDL 3.4.22 or newer |
| **A/B/X/Y in Steam** | Xbox layout, so A/B and X/Y are swapped compared to the buttons on the controller. You can remap them in Steam Input. | Match the controller |
| **Picture in Steam** | Ultimate 2 | Generic controller |
| **Extra buttons in Steam** | `L4`, `R4`, `PL`, `PR` | `L4`, `R4`, `L5`, `R5` |

Gyro, rumble and all 4 extra buttons work in Steam with both.

After changing this option, remove the D-Input pairing on your device and pair again.

### 4. Restore Stock Public v2.02
Enter `LB + RB + USB` boot mode and run:
```bash
python3 tools/u2bt_ctrl_flash.py --restore --execute
```
*(Works offline if you flashed from this computer before. You can also use 8BitDo's official Firmware Updater.)*

---

<details>
<summary><strong>Technical details</strong></summary>

- **Hardware & flash layout:** Yichip `YC3121-L` (ARM Cortex-M0, QFN56, firmware type `97`). Only section 1 (application at `0x01018000`) and bootloader metadata (`0x01017000`, via `save-info`) are written; section 0, bootloader, and persistent pairing records (`0x0107c000–0x01080000`) are never touched and verified unchanged before committing.
- **D-Input Bluetooth Classic (`2dc8:6012`):**
  - **Mode:** Revives stock's dormant mode 1 (`GAMEPAD_J_M`) with a cave copy of its 502-byte SDP blob. This fixes stock's 9-byte `HIDDescriptorList` length overrun and leaves `0x01037cf6` untouched for 2.4G mode 5.
  - **Reports:** Embeds the 116-byte descriptor of the Ultimate 2 34-byte report (`Report ID 0x01` + `0x05` rumble, PnP `2dc8:6012` with USB-IF source). Inputs go through the shared [`patches/u2bt_common/dinput_34b.h`](../patches/u2bt_common/dinput_34b.h) packer, with live 6-axis IMU (`0x0101f46c`) and hair-trigger snap. Square (bit 22 of the button word) is button 16.
  - **Rumble:** Handles `Report ID 0x05` on both Interrupt OUT (`0xa2`) and Control `SET_REPORT` (`0x52`) via `0x0102f254`.
  - **Timing:** Skips `BT_ResetFeatures` and negotiates `BT_SetSniff(1, 12)` (7.50 ms / 133.3 Hz) instead of stock's 24 slots (15 ms). Stock would round the matching SysTick down to 7 ms, faster than the radio, so reports could queue up. The hook at `0x0101a646` (`bt_sniff_systick`) sets 7.60 ms (`364,800` cycles) instead. Measured: 131.6–131.9 Hz, `p50 = 7.8 ms`, `max = 15.0 ms`, 100% fresh IMU.
  - **Test mode:** Disables stock's hidden `R + B + USB` test-mode branch (`0x0102a62a`).
  - **Product ID (`--pid 0x6011`):** The flasher checks the normal image against its SHA-256, then changes the ID in the USB device descriptor (`0x0103685f`) and in the cave copy of the SDP PnP record.
- **Bluetooth and rumble on Linux:** For every packet it sends, Linux takes the link out of Sniff mode for about 150–450 ms. With 20 rumble commands per second, the rate measured with an Intel AX210 was ~90 Hz. A steady rumble does not affect it.
- **Xbox profiles & Windows stability fix:**
  - `--xbox one-s` (`045e:02fd`): genuine Xbox One S fw 4.8+ Bluetooth Classic HID descriptor (16-byte input report, `X`/`Y`/`Z`/`Rz` sticks, 10-bit `Brake`/`Accelerator` triggers with hair-trigger snap, hat, sparse 15-button layout + `AC Back`, Report 2 `AC Home` Guide, Report 3 rumble).
  - `--xbox elite` (`045e:0b05`): 231-byte Report 1 HID descriptor for a 39-byte Elite Series 2 Bluetooth input report exposing `P1`–`P4` as both Consumer Assign Selection (SDL/Steam/xpadneo) and Buttons 21–24 (Linux `hid-generic`/Android).
  - Skips dormant mode 3's `BT_ResetFeatures` (keeping LMP Sniff advertised for Windows stability) and replaces `BT_SetSniff(0, 0)` with **`BT_SetSniff(1, 12)` (`7.50 ms` / 133.3 Hz; ~132.8 Hz steady-state and ~131.8 Hz during steady rumble with `p95 = 9.0 ms`)**.
- **Bluetooth Switch Pro (mode 0):** Stock sends no Sniff request in this mode. On Linux the link then had no steady rhythm: 69 reports/s, with reports in bunches and gaps up to 57 ms. The jump at `0x01028c5a` also runs `BT_SetSniff(1, 12)`, like D-Input: 132 reports/s, longest gap 21 ms. A Switch can set its own interval, so the rate there may not change. Tested on a Switch 2: buttons, sticks, rumble, gyro and wake.
- **Wired USB mode switching:**
  - Hooks stock's only USB connect call (`0x010242d2` → `wired_usb_connect`) and unplug reset (`0x0102432e` → `wired_usb_unplug`). A per-attach `WIRED_LATCHED` guard keeps stock's XInput ↔ Switch auto-probe (`0x000201bf == 5`) working when XInput is selected, while Switch (`0`) and D-Input (`1`) stay locked.
  - Scans buttons via `0x01028760`, and ignores Bluetooth power-on chords while VBUS (`GPIO(0, 2)`) is high.
  - Stores the mode in 2 unused bytes at `0x0107d09c` (RAM `0x000250f4`, magic `0xA500 | mode`), written via `0x01030f7c` only when it changes.
  - Only turns analog triggers into digital `ZL`/`ZR` for the wired mode that needs it (`0x0102899a` → `wired_want_digital_triggers`), so XInput keeps the full 0–255 range in both rear-switch positions. Stops rumble on unplug.
- **Wired D-Input (`USB_MODE == 1`, 3 ms):**
  - Patches the USB PID at `0x0103685f` (`600f` → `6012`) and stock's unused 136-byte HID report descriptor in place (`0x01036aff`: ID `0x03` → `0x01`, `0x01036b58`: count `1` → `23`), keeping the `0x02`/`0x81` vendor reports.
  - Reuses `dinput_bt_build()` at `0x0102725a` with length `12` → `34` (`0x0102725e`), and handles `Report ID 0x05` rumble on EP2 OUT (`0x0102e622` → `wired_dinput_out`).
  - Sets SysTick to 3 ms on enumeration (`0x01024500` → `wired_dinput_enum`). 333 Hz.
- **Wired Switch Pro (`USB_MODE == 0`, 125 Hz):** Lowers `EP 0x81 IN` `bInterval` (`0x01036ac7`) from `4` → `1` ms while keeping the stock 8 ms SysTick (`0x01033ec8`). Stock's 4 ms USB polling delayed `usb_ep_ready` re-arming and quantized 8 ms ticks into 12/16 ms slips (`~107 Hz` measured); at 1 ms, wired Switch Pro holds `125.5 Hz` (`avg 7.98 ms`, `6–10 ms`, zero skipped ticks) with 125 Hz fresh gyro.
- **Wired XInput (`USB_MODE == 3`, 3 ms):**
  - Lowers SysTick from 4 to 3 ms (`EP 0x81` already advertises `bInterval = 1 ms`), both on the main connect path (`0x0102f1be`) and in the vendor-command connect helper (`0x01027948` → `wired_xinput_alt_enum`). 333 Hz.
  - Keeps stock's `usb_ep_ready` handshake, and scales the EP1 IN stall-reset counter (`0x01021ec6`: `10` → `14`) to keep the ~270 ms disconnect grace window.
- **4-slot storage:** Each slot has its own BD_ADDR and 28-byte pairing record in `0x0107e000` (`Right` → slot 0 with Switch 2 BLE wake, `Up` → slot 1, `Down` → slot 2, `Left` → slot 3; shared 5-entry link-key cache at `0x0107f000` holds all 4 without eviction). Active slot and 4 × 2-bit per-slot modes (Switch / D-Input / Xbox) are stored in the unused trailing 2 bytes (`0x0107d09e`, v3 magic `0xD800` with lossless v2 `0xE5xx` and v1 `0xE258` migration) alongside the remembered wired mode (`0x0107d09c`) in stock's 160-byte user-settings struct (`0x0107d000`) and flushed via stock's settings saver (`0x01030f7c`) only on mode/slot changes (zero flash writes on normal boot/reconnect/plug-in).
- **250 Hz 2.4G IMU:** Lowers `RAD_MODE = 0` SysTick report timer (`0x01018fe4`) from stock `10 ms` (100 Hz) to `4 ms` (250 Hz), matching stock 2.4G XInput (`~243 Hz`) while keeping the LSM6DS3/TR-C IMU at its stock 416 Hz hardware ODR (`~238.5 Hz`, 4.0 ms median, ~230 Hz during active rumble with the custom dongle).
- **Faster sticks and triggers:** A separate RISC-V chip samples the sticks and triggers. It answers each request with the average of all samples since the previous one. Stock asks at the start of each SysTick period (`0x01021d40`) and sends the answer in the next one, so a stick move arrives about two periods later than a button press. The patch asks twice at the end of the period instead (`0x0102df96` → `stick_poll`): 1.7 ms before the next report to restart the average, and 0.8 ms before it to read it. A wired report often ends too late for that, so the first request then goes out just before the report is sent (`0x01021ff8` → `report_send`). Average delay from a full stick flick to the report, with the firmware code in an emulator and a model of the stick chip: 7.2 → 2.8 ms wired, 18.5 → 5.1 ms over Bluetooth. The delay is not measured on hardware yet.
- **Fewer repeated stick values:** Stock parses each stick chip reply in 6 steps, one per main loop pass, and then drops all bytes that are still waiting. A pass can take over 2 ms, so wired reports often repeated the old sticks (15%). The patch finishes all waiting replies just before the report (`0x01021f12` → `stick_take`) and keeps the waiting bytes (`0x01025cca` → `stick_parser_done`). Measured in D-Input while circling both sticks, together with the change below: no repeats wired, over 2.4G or over Bluetooth.
- **No skipped wired reports:** Building and sending a wired report takes about 2.2 of the 3 ms, including a wait of up to 1 ms before the USB send. Every 11 ticks stock also updates the light animation (1.4 ms), so the next report was skipped: 302 instead of 333 per second. In 2.4G and in wired D-Input and XInput the patch no longer waits 0.9 ms for the DMA transfer to the lights (`0x01029600` → `lights_wait`; in 2.4G D-Input this gives 246 instead of 227 reports per second), and it plans each report from its planned time instead of from the end of the previous one (`0x0101e5ce`, `0x0101e5f0` → `report_rearm`). The controller must not read or write its flash during such a transfer: it then switched itself off on most starts in 2.4G, just as it connected. So every flash access first lets a running transfer finish (`0x01030d22` → `flash_begin`). In wired D-Input and XInput it also sends without that wait (`0x01027264` → `wired_dinput_send`, `0x0102712a` → `wired_xinput_send`). XInput now marks the endpoint busy before the send instead of after it, so a fast "sent" interrupt cannot get lost. Measured in D-Input: 334 reports per second, 0.2% of the gaps over 4.5 ms (was 9.5%), and no lost or duplicate reports in a test with a counter in each report. In XInput, new stick values while circling both sticks went from 262 to 324 per second.
- **Patch distribution:** [`dist/u2bt-controller-v2.02-elite.patch.json`](../dist/u2bt-controller-v2.02-elite.patch.json) contains only our compiled ARM Thumb code cave, Xbox Report 1 descriptors (191-byte `one-s` / 231-byte `elite`), 116-byte D-Input BT descriptor, and replacement hook bytes.

</details>

<details>
<summary><strong>Building from source (Developers)</strong></summary>

Requires `arm-none-eabi-gcc` / `arm-none-eabi-ld` / `arm-none-eabi-objcopy` / `arm-none-eabi-nm` on `PATH`:

```bash
# Run host unit tests (4-slot state machine, BD_ADDR salting, 34-byte packer, wired USB mode/trigger logic)
cc -std=gnu99 -Wall -Wextra -Werror patches/u2bt_controller/test_u2bt_slots.c -o /tmp/test_u2bt_slots && /tmp/test_u2bt_slots

# Compile patches/u2bt_controller/, regenerate dist/, and verify JSON patch round-trip
python3 patches/u2bt_controller/build.py \
    --fetch \
    --export-patch dist/u2bt-controller-v2.02-elite.patch.json
```

</details>

<details>
<summary><strong>Credits &amp; references</strong></summary>

- [aeromodes/8cryptdo](https://github.com/aeromodes/8cryptdo) (v2.0, MIT License) — Yichip firmware cipher parameters used in `tools/u2bt_ctrl_repack.py`
- [craigmdennis/8bitdo-ultimate-toolkit](https://github.com/craigmdennis/8bitdo-ultimate-toolkit/blob/u2w-xbox-rumble/u2w_xbox/README.md) & [libsdl-org/SDL](https://github.com/libsdl-org/SDL) — Xbox Elite Series 2 (`045e:0b05`) 39-byte Bluetooth HID report layout and paddle mapping
- Hardware identification: **Yichip `YC3121-L`** (QFN56, ARM Cortex-M0) per [FCC ID `2AOWFULT2N` internal photos](https://fccid.io/2AOWFULT2N) ([YC3121-L datasheet](https://atta.szlcsc.com/upload/public/pdf/source/20211111/30894FF75D776498D9212EBEB2236820.pdf) · [Yichip YC3121 repo](https://github.com/Yichip-Microelectronics/YC3121))

</details>
