# Ultimate 2 Bluetooth — Controller Custom Firmware

[← Back to README](../README.md) · Related: [Ultimate 2 Bluetooth 2.4G Receiver](u2bt-dongle.md)

Unofficial open-source firmware patch for the **8BitDo Ultimate 2 Bluetooth Controller** (Switch layout, `PID 0x600f`, stock **v2.01**, Yichip `YC3121-L`). Unlocks **133 Hz D-Input Bluetooth Classic** mode (Ultimate 2 34-byte report `2dc8:6012` with **6-axis gyro**, **rumble**, and all **4 extra buttons `L4`/`R4`/`PL`/`PR`**), **wired USB mode switching with remembered mode** (including **3 ms / 333 Hz nominal wired D-Input + gyro**), and **133 Hz Xbox Bluetooth Classic** mode (Xbox One S or Xbox Elite Series 2 with 4 independent paddles), adds **4 universal Bluetooth slots**, and raises **2.4G D-Input + gyro polling to 250 Hz**, while keeping stock Switch / Switch 2 Bluetooth (including Switch 2 wake) and 2.4G XInput intact.

> [!WARNING]
> - **Supported hardware ONLY:** **8BitDo Ultimate 2 Bluetooth Controller** (Switch layout, logical PID `0x600f`, type 97) running **stock firmware v2.01**.
> - **Do NOT flash** onto the *Ultimate 2 Wireless* (`0x6012`), the *Ultimate 2 Bluetooth 2.4G receiver* (`0x6011`), or any other controller/version. The flasher checks `CMD_IDENTIFY == 0x600f` and requires installed version `201` (v2.01) before erasing anything.
> - If anything goes wrong, power off (hold **Home** ~15 s if needed), hold **LB + RB** while plugging in USB to enter `2dc8:3208` boot mode, and restore stock v2.01 with `--restore` or 8BitDo's official updater.
> - No proprietary 8BitDo binaries are distributed; `--fetch` downloads stock public v2.01 directly from 8BitDo's API, verifies its SHA-256, and patches it locally.

## Features

- **D-Input Bluetooth Classic mode (`8BitDo Ultimate 2 Controller`, `2dc8:6012`, 133 Hz):**
  - Uses the same Ultimate 2 34-byte D-Input report (`Report ID 0x01`) as the [custom U2BT 2.4G receiver firmware](u2bt-dongle.md) and Ultimate 2 Wireless: sticks, analog/digital triggers, **24 buttons including `L4`/`R4`/`PL`/`PR`**, battery, **live 6-axis gyro + accelerometer**, and continuous PWM **`Report ID 0x05` rumble**.
  - Runs at **~133 Hz (`7.5 ms` / 12-slot Bluetooth Sniff)** with 100% fresh IMU samples and eliminates Active-mode Bluetooth poll stalls.
  - Advertises PnP `2dc8:6012` (USB-IF source) so Steam Input, SDL (`SDL_hidapi_8bitdo.c`), and Linux `60-steam-input.rules` expose native gyro, rumble, and extra buttons directly over Bluetooth without the 2.4G receiver.
- **Xbox Bluetooth Classic mode (`Xbox Wireless Controller`, 133 Hz), chosen at flash time with `--xbox`:**
  - **`--xbox one-s` (default):** Xbox One S (`045e:02fd`). Broadest compatibility — verified on **Windows** (native XInput), **Linux / Steam Input**, and **iPadOS 15**.
  - **`--xbox elite`:** Xbox Elite Series 2 (`045e:0b05`). Adds **all 4 independent paddles (`P1 = R4`, `P2 = PR`, `P3 = L4`, `P4 = PL`)** alongside sticks, analog triggers, buttons, and Guide. Verified on **Windows** (native XInput), **Linux / Steam Input**, and **Android**.
  - Both profiles include **~133 Hz (`7.5 ms` / 12-slot Sniff)** polling, **rumble**, a **Windows disconnect fix** (stock's dormant Xbox mode dropped after ~10–15 s), per-slot **Pair button** support, and distinct Bluetooth addresses so switching profiles never collides with host caches.
- **4 Universal Bluetooth device slots (saved across power cycles & firmware flashes):**
  - Each D-pad direction (**Up**, **Down**, **Left**, **Right**) is an independent slot with its own mode (**D-Input**, **Switch**, or **Xbox**), Bluetooth address, and pairing record — pairing PCs or mobile devices never overwrites your Switch / Switch 2 bond.
  - **Factory defaults:** `Up` = D-Input (`2dc8:6012` gyro + paddles), `Down` = Switch, `Left` = Xbox, `Right` = Switch (preserves Switch 2 wake). Existing v2 4-slot configs migrate losslessly without disturbing existing pairings.
- **Wired USB mode switching + 3 ms (333 Hz nominal) wired D-Input + gyro (`2dc8:6012`):**
  - Hold **`B`** (D-Input), **`X`** (XInput), or **`Y`** (Switch Pro) while plugging in USB — works from either rear-switch position (BT or 2.4G) on both cold boot and hot-plug, and remembers your last wired mode across unplugs and power cycles.
  - Upgraded wired D-Input (`2dc8:6012`) runs at **3 ms (333 Hz nominal, ~301 Hz measured)** with full 34-byte reports, live **6-axis gyro**, **rumble** (`Report ID 0x05`), hair-trigger support, and all **4 extra buttons (`L4`/`R4`/`PL`/`PR`)**, while keeping vendor `0x02`/`0x81` reports intact.
  - Defaults to XInput (`2dc8:310b`, **3 ms / 333 Hz nominal, ~283 Hz measured**) with stock's automatic Switch Pro (`057e:2009`, 125 Hz) probe so plain plug-in works on both PC and Switch consoles.
- **250 Hz 2.4G D-Input + live gyro:**
  - Raises 2.4G Switch/IMU radio polling from stock **100 Hz** to **250 Hz**. When paired with the [custom U2BT 2.4G receiver firmware](u2bt-dongle.md), D-Input + 6-axis gyro (`2dc8:6012`) runs at **~238.5 Hz** with 100% fresh IMU samples.
- **Stock Switch / Switch 2 Bluetooth & 2.4G XInput unchanged.**

## Controls & Mode Switching

With the rear slider on **Bluetooth**, power on from off (chords are read during the first 1.5 s):

| Combo | Action |
| --- | --- |
| `Home` | Reconnect to the **last-used** slot (defaults to `Right` / Switch) |
| `Home + Up / Down / Left / Right` | Recall that slot in its saved mode |
| `Home + D-pad + B` | Assign that slot to **D-Input** (`2dc8:6012` gyro + paddles; clears old pairing if mode changed) |
| `Home + D-pad + X` | Assign that slot to **Xbox** (clears old pairing if mode changed) |
| `Home + D-pad + Y` | Assign that slot to **Switch** (clears old pairing if mode changed) |
| `Home + B` / `Home + X` / `Home + Y` | Jump to a D-Input, Xbox, or Switch slot (or reassign active slot if none) |
| Hold `Pair` (~1–2 s) | Enter pairing mode for the active slot (`8BitDo Ultimate 2 Controller`, `Pro Controller`, or `Xbox Wireless Controller`) |

> **Tip:** Switch 2 sleep-wake is tied to the **`Right`** slot, so keep your Switch 2 paired on `Right` and use `Down` for a PC/Steam Switch Pro pairing.

### Wired USB (cold boot or hot-plug, rear switch in BT or 2.4G)

The controller remembers the last wired mode you selected (defaults to XInput with automatic Switch Pro detection):

| Hold while plugging in | Mode |
| --- | --- |
| *(none)* | Last-used wired mode. When XInput is saved, stock probes XInput (~1 s) and alternates to Switch Pro (~3 s) if no XInput driver responds, so plugging into a Switch works automatically. |
| `B` | **D-Input + gyro** (`2dc8:6012`, **3 ms / 333 Hz nominal**, 6-axis IMU, `L4`/`R4`/`PL`/`PR`, and `Report ID 0x05` rumble) |
| `X` | **XInput** (`2dc8:310b`, **3 ms / 333 Hz nominal**, with Switch auto-probe) |
| `Y` | **Switch Pro** (`057e:2009`, **125 Hz / 8 ms**, immediate — no auto-probe delay) |

*(Hold **`LB + RB`** while plugging in from off to enter `2dc8:3208` USB boot mode as usual.)*

## Host Compatibility

| Host | Status | Notes |
| --- | --- | --- |
| **Windows** | Verified | Native XInput (`one-s` & `elite`) and 133 Hz D-Input / Xbox One S Bluetooth verified on Windows (`elite` paddles untested on Windows) |
| **Linux / Steam Input** | Verified | Full controls + rumble (`one-s` & `elite`), plus all 4 independent paddles (`P1`–`P4`) in `elite`; auto-reconnects |
| **iPadOS 15** | Verified (`one-s`) | Connects cleanly with default `--xbox one-s`; `--xbox elite` pairing times out |
| **Android** | Verified (`elite`) | Full buttons, triggers, sticks, and paddles (`one-s` expected to work identically without paddles) |
| **Switch / Switch 2** | Verified | Stock Switch mode and Switch 2 wake unaffected |
| **USB wired (B / X / Y)** | Verified | Wired mode switching (`B` = ~301 Hz / 3 ms D-Input `2dc8:6012` gyro + rumble + hair-triggers + paddles, `X` = ~283 Hz / 3 ms XInput with `p50=3.0 ms`/`p99=6.0 ms` and full 0–255 analog & hair-triggers, `Y` = 125 Hz Switch Pro) with remembered wired mode; works in both BT and 2.4G switch positions |
| **macOS / newer iPadOS** | Untested | Expected to work over Bluetooth (`one-s` or D-Input) and wired D-Input (`Hold B + USB`) |

## Flashing Instructions

### Prerequisites
1. Update your controller to **stock v2.01** using 8BitDo's official Ultimate Software / Firmware Updater.
2. Install **Python 3.10+** and `pip install hidapi`.

### 1. Enter USB Boot Mode
1. Unplug the controller and turn it **off** (hold **Home** ~3 s until LEDs turn off).
2. Hold **LB + RB** together and plug the controller into your PC via **USB**.
3. Release the bumpers. The controller enumerates as `2dc8:3208`.

### 2. Dry-Run First (Read-Only)
```bash
python3 tools/u2bt_ctrl_flash.py --fetch
```
*(Use `sudo` on Linux if `/dev/hidraw*` requires root.)*

Downloads stock public v2.01 (cached to `backups/u2bt-controller-stock-v2.01.dat`), verifies SHA-256 and device ID (`0x600f`), and saves an owner-only (`0600`) backup of your pairing records to `backups/` without writing anything.

### 3. Flash the Controller
```bash
python3 tools/u2bt_ctrl_flash.py --fetch --execute                # Xbox One S (045e:02fd, default)
python3 tools/u2bt_ctrl_flash.py --fetch --xbox elite --execute   # Xbox Elite Series 2 (045e:0b05, 4 paddles)
```
Wait ~1–2 minutes until you see `application and persistent records verified`, `save-info OK`, and `reset sent`. When switching `--xbox` profiles later, remove the old pairing on your host and re-pair so the OS does not cache the old HID descriptor or name.

### 4. Restore Stock Public v2.01
Enter `LB + RB + USB` boot mode and run:
```bash
python3 tools/u2bt_ctrl_flash.py --fetch --restore --execute
```
*(Or pass `--base backups/u2bt-controller-stock-v2.01.dat --restore --execute` offline, or use 8BitDo's official Firmware Updater.)*

---

<details>
<summary><strong>Technical details</strong></summary>

- **Hardware & flash layout:** Yichip `YC3121-L` (ARM Cortex-M0, QFN56, firmware type `97`). Only section 1 (application at `0x01018000`) and bootloader metadata (`0x01017000`, via `save-info`) are written; section 0, bootloader, and persistent pairing records (`0x0107c000–0x01080000`) are never touched and verified unchanged before committing.
- **D-Input Bluetooth Classic (`2dc8:6012`):** Revives stock's dormant mode 1 (`GAMEPAD_J_M`) with a cave copy of its 502-byte SDP blob (fixing stock's 9-byte `HIDDescriptorList` length overrun while leaving `0x01037cea` untouched for 2.4G mode 5), embeds the 116-byte Ultimate 2 34-byte report descriptor (`Report ID 0x01` + `0x05` rumble, PnP `2dc8:6012` USB-IF source), packs inputs via the shared [`patches/u2bt_common/dinput_34b.h`](../patches/u2bt_common/dinput_34b.h) packer + live 6-axis IMU (`0x0101f460`) + hair-trigger microswitch snap, handles `Report ID 0x05` rumble on both Interrupt OUT (`0xa2`) and Control `SET_REPORT` (`0x52`) via `0x0102f248`, skips `BT_ResetFeatures` while negotiating **`BT_SetSniff(1, 12)` (`7.50 ms` / 133.3 Hz)** instead of stock's 24-slot (`15 ms`) Sniff, hooks the `0xb8` sniff SysTick update (`0x0101a646` → `bt_sniff_systick`) so truncated `7 ms` becomes `7.60 ms` (`364,800` cycles, **~131.6–131.9 Hz measured**, `avg 7.58–7.60 ms`, `p50 = 7.8 ms`, `max = 15.0 ms`, 100% fresh IMU — strictly slower than `7.50 ms` Sniff to keep the IPC TX queue empty for minimum latency), and disables stock's hidden `R + B + USB` test-mode branch (`0x0102a61e`).
- **Xbox profiles & Windows stability fix:**
  - `--xbox one-s` (`045e:02fd`): genuine Xbox One S fw 4.8+ Bluetooth Classic HID descriptor (16-byte input report, `X`/`Y`/`Z`/`Rz` sticks, 10-bit `Brake`/`Accelerator` triggers with hair-trigger snap, hat, sparse 15-button layout + `AC Back`, Report 2 `AC Home` Guide, Report 3 rumble).
  - `--xbox elite` (`045e:0b05`): 231-byte Report 1 HID descriptor for a 39-byte Elite Series 2 Bluetooth input report exposing `P1`–`P4` as both Consumer Assign Selection (SDL/Steam/xpadneo) and Buttons 21–24 (Linux `hid-generic`/Android).
  - Skips dormant mode 3's `BT_ResetFeatures` (keeping LMP Sniff advertised for Windows stability) and replaces `BT_SetSniff(0, 0)` with **`BT_SetSniff(1, 12)` (`7.50 ms` / 133.3 Hz; ~132.8 Hz steady-state and ~131.8 Hz during steady rumble with `p95 = 9.0 ms`)**. Mode 0 (Switch) remains completely stock.
- **Wired USB mode switching & 3 ms (333 Hz nominal) D-Input (`2dc8:6012`):** Hooks stock's sole USB connect call (`0x010242c6` → `wired_usb_connect`) and unplug reset (`0x01024322` → `wired_usb_unplug`) with a per-attach `WIRED_LATCHED` guard so stock's XInput ↔ Switch auto-probe (`0x000201bf == 5`) continues working untouched when XInput is selected while explicit Switch (`0`) or D-Input (`1`) stays locked. Scans buttons via `0x01028754`, stores the remembered wired mode in the unused 2 bytes at `0x0107d09c` (RAM `0x000250f4`, magic `0xA500 | mode`) flushed via `0x01030f70` only on mode changes, suppresses BT power-on chords while VBUS (`GPIO(0, 2)`) is high, gates analog→digital `ZL`/`ZR` synthesis (`0x0102898e` → `wired_want_digital_triggers`) on `USB_MODE` while wired so wired XInput keeps full `0–255` analog trigger sweep from any rear-switch position, and stops rumble on unplug. For wired D-Input (`USB_MODE == 1`), patches USB PID `0x01036853` (`600f` → `6012`), patches the stock 136-byte USB HID report descriptor in-place (`0x01036af3`: ID `0x03` → `0x01`, `0x01036b4c`: count `1` → `23`, preserving `0x02`/`0x81` vendor reports), reuses `dinput_bt_build()` at `0x0102724e` with length `12` → `34` (`0x01027252`), intercepts `Report ID 0x05` rumble on EP2 OUT (`0x0102e616` → `wired_dinput_out`), and raises SysTick to `3 ms` (**333 Hz nominal**, ~301 Hz measured with 100% fresh IMU) on enumeration (`0x010244f4` → `wired_dinput_enum`). For wired XInput (`USB_MODE == 3`, whose `EP 0x81` already advertises `bInterval = 1 ms`), lowers SysTick from `4 ms` to `3 ms` (**333 Hz nominal**; `~283 Hz` fresh `evdev` updates measured over 15 s with `p50 = 3.0 ms`, `p95 = 5.0 ms`, `p99 = 6.0 ms`, `max = 9.0 ms`) on both the main connect path (`0x0102f1b2`) and the vendor-command connect helper (`0x0102793c` → `wired_xinput_alt_enum`) while keeping stock's `usb_ep_ready` handshake intact and scaling the EP1 IN stall-reset tick counter (`0x01021eba`: `10` → `14`) to keep the ~270 ms disconnect grace window unchanged.
- **4-slot storage:** Each slot has its own BD_ADDR and 28-byte pairing record in `0x0107e000` (`Right` → slot 0 with Switch 2 BLE wake, `Up` → slot 1, `Down` → slot 2, `Left` → slot 3; shared 5-entry link-key cache at `0x0107f000` holds all 4 without eviction). Active slot and 4 × 2-bit per-slot modes (Switch / D-Input / Xbox) are stored in the unused trailing 2 bytes (`0x0107d09e`, v3 magic `0xD800` with lossless v2 `0xE5xx` and v1 `0xE258` migration) alongside the remembered wired mode (`0x0107d09c`) in stock's 160-byte user-settings struct (`0x0107d000`) and flushed via stock's settings saver (`0x01030f70`) only on mode/slot changes (zero flash writes on normal boot/reconnect/plug-in).
- **250 Hz 2.4G IMU:** Lowers `RAD_MODE = 0` SysTick report timer (`0x01018fe4`) from stock `10 ms` (100 Hz) to `4 ms` (250 Hz), matching stock 2.4G XInput (`~243 Hz`) while keeping the LSM6DS3/TR-C IMU at its stock 416 Hz hardware ODR (`~238.5 Hz`, 4.0 ms median, ~230 Hz during active rumble with the custom dongle).
- **Patch distribution:** [`dist/u2bt-controller-v2.01-elite.patch.json`](../dist/u2bt-controller-v2.01-elite.patch.json) contains only our compiled ARM Thumb code cave, Xbox Report 1 descriptors (191-byte `one-s` / 231-byte `elite`), 116-byte D-Input BT descriptor, and replacement hook bytes.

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
    --export-patch dist/u2bt-controller-v2.01-elite.patch.json
```

</details>

<details>
<summary><strong>Credits &amp; references</strong></summary>

- [aeromodes/8cryptdo](https://github.com/aeromodes/8cryptdo) (v2.0, MIT License) — Yichip firmware cipher parameters used in `tools/u2bt_ctrl_repack.py`
- [craigmdennis/8bitdo-ultimate-toolkit](https://github.com/craigmdennis/8bitdo-ultimate-toolkit/blob/u2w-xbox-rumble/u2w_xbox/README.md) & [libsdl-org/SDL](https://github.com/libsdl-org/SDL) — Xbox Elite Series 2 (`045e:0b05`) 39-byte Bluetooth HID report layout and paddle mapping
- Hardware identification: **Yichip `YC3121-L`** (QFN56, ARM Cortex-M0) per [FCC ID `2AOWFULT2N` internal photos](https://fccid.io/2AOWFULT2N) ([YC3121-L datasheet](https://atta.szlcsc.com/upload/public/pdf/source/20211111/30894FF75D776498D9212EBEB2236820.pdf) · [Yichip YC3121 repo](https://github.com/Yichip-Microelectronics/YC3121))

</details>
