# Measurements: Stock vs. Custom Firmware

[← Back to README](../README.md)

Report rates of all four devices with stock firmware and with **custom firmware v1.2.0**, measured on 30 December 2026 with [`tools/measure.py`](../tools/measure.py) on one [Linux PC](#test-setup), while circling both sticks. Each mode was measured at least twice, and the runs of a mode agreed within 1% (gyro in stock 2.4G D-Input: 4%). The tables show averages; [`measurements.json`](measurements.json) has the results of every run, with `stock`, `v1.2.0` or `v1.3.0` in each name.

v1.3.0 has [finer sticks](#stick-resolution) in some modes. The report rates of those modes stayed the same, so the rate tables still show v1.2.0.

- **New stick data:** reports in which the sticks changed. A report that repeats the previous position does not count.
- **Late:** reports that came more than 1.5 times the normal interval after the previous one. Lower is better.
- **99% within:** 99% of the gaps between reports were this long or shorter.

These are rates, **not latency**: a firmware can send as many reports and still send older data.

## Ultimate 2 Wireless

Stock: controller v1.10, receiver v1.06. v1.2.0: both devices with custom firmware, the receiver with the [faster receiver patch](u2w-dongle.md#optional-faster-24g-d-input).

| Mode | Firmware | Reports/s | New stick data/s | New gyro data/s | Late/s | 99% within |
| --- | --- | --- | --- | --- | --- | --- |
| **Wired XInput** | Stock | 1000 | 961 | – | – | 2 ms |
| | v1.2.0 | 1000 | **986** | – | – | 2 ms |
| **Wired D-Input** | v1.2.0 *(not in stock)* | 977 | 932 | 389 | 24 | 2 ms |
| **Wired Switch 2** | v1.2.0 *(not in stock)* | 250 | 250 | 249 | 0.3 | 4 ms |
| **Wired Switch 1** (`--variant switch1`) | v1.2.0 *(not in stock)* | 125 | 125 | 125 | 0.1 | 8 ms |
| **2.4G XInput** | Stock | 1000 | 964 | – | – | 2 ms |
| | v1.2.0 | 1000 | **978** | – | – | 2 ms |
| **2.4G D-Input** | Stock | 1000 | **842** | 117 | 0.3 | 1 ms |
| | v1.2.0 | 1000 | 738 | **395** | 0.8 | 1 ms |
| **2.4G Switch** | Stock | 62.5 | 62.5 | 62.5 | 0 | 16 ms |
| | v1.2.0 | **125** | **125** | **125** | 0.2 | 8 ms |
| **Bluetooth, 8BitDo mode** | Stock | 121 | 121 | 120 | 17.5 | 15 ms |
| | v1.2.0 | **133** | **133** | **133** | 0.5 | 9 ms |
| **Bluetooth, Xbox** | v1.2.0 *(not in stock)* | 133 | 133 | – | 0.4 | 9 ms |
| **Bluetooth, Switch 1** (`--variant switch1`) | v1.2.0 *(not in stock)* | 133 | 133 | 133 | 0.6 | 9 ms |
| **Bluetooth, Switch 2** (on a Switch 2) | v1.2.0 *(not in stock)* | 200 | 200 | 199 | 0.3 | 5 ms |

- **2.4G D-Input** is a trade-off: more than three times as much gyro data, for 12% less stick data.
- **2.4G D-Input without the faster receiver patch:** about 640 new stick and 325 new gyro updates per second. Measured with v1.1.0 or older, not again since.
- **XInput:** Linux hides reports in which nothing changed, so the 1000 reports per second come from a separate recording of the raw USB traffic. That was not repeated after the last change to the cable timing.
- **Wired XInput, stock:** measured with the rear switch on 2.4G. On Bluetooth it was 952.
- **Bluetooth, Switch 2** was measured once, for 45 seconds, by recording the radio traffic between the controller and a Switch 2 with an nRF52 sniffer and [`tools/sniff_slots.py`](../tools/sniff_slots.py).

## Ultimate 2 Bluetooth

Stock: controller v2.02, receiver v1.03. v1.2.0: both devices with custom firmware.

| Mode | Firmware | Reports/s | New stick data/s | New gyro data/s | Late/s | 99% within |
| --- | --- | --- | --- | --- | --- | --- |
| **Wired XInput** | Stock | 214 | 214 | – | 57 | 8 ms |
| | v1.2.0 | **324** | **324** | – | 6.7 | 5 ms |
| **Wired D-Input** | v1.2.0 *(not in stock)* | 334 | 334 | 334 | 1.1 | 4 ms |
| **Wired Switch** | Stock | 101 | 101 | 101 | 13 | 16 ms |
| | v1.2.0 | **125** | **125** | **125** | 0 | 10 ms |
| **2.4G XInput** | Stock | 231 | 231 | – | 32 | 7 ms |
| | v1.2.0 | **250** | **250** | – | 5 | 6 ms |
| **2.4G D-Input** | v1.2.0 *(not in stock)* | 246 | 246 | 246 | 18 | 6 ms |
| **2.4G Switch** | Stock | 83 | not measured | not measured | – | – |
| | v1.2.0 | **125** | **125** | **125** | 0 | 8 ms |
| **Bluetooth, Switch** | Stock | 76 | 76 | 76 | 34 | 45 ms |
| | v1.2.0 | **132** | **132** | **132** | 10 | 15 ms |
| **Bluetooth, Switch** (on a Switch 1) | v1.3.0, test build | 189 | not measured | not measured | about 10 | 10 ms |
| **Bluetooth, Switch** (on a Switch 2) | v1.3.0, test build | 187 | not measured | not measured | about 12 | 11 ms |
| **Bluetooth, D-Input** | v1.2.0 *(not in stock)* | 132 | 132 | 132 | 9.7 | 15 ms |
| **Bluetooth, Xbox** | v1.2.0 *(not in stock)* | 132 | 132 | – | 9.5 | 15 ms |

- **XInput:** Linux hides reports in which nothing changed, so only the others are counted. That makes both columns the same, and the real report rate can be higher.
- **2.4G Switch on stock** was not measured: the 83 follows from the 12 ms timer in its firmware. The stock receiver picks XInput by itself on a PC.
- **Bluetooth, Switch** without a console name is about a PC. Stock was not measured on a console.
- **Bluetooth on a Switch 1 and Switch 2** was measured once each on 31 December 2026, for 2 and 3 minutes of normal play. Both run the connection at 5 ms (200 Hz), while a PC uses the 7.5 ms the controller asks for. About 4–5% of the reports are skipped because the previous one is still waiting to be sent. A report waits 1.2 ms on average before the Bluetooth chip takes it.
  - The numbers come from a [test build](u2bt-controller.md) (see "Building from source" there) that records the timing inside the controller, read with [`tools/u2bt_radio_log.py`](../tools/u2bt_radio_log.py). It cannot see the radio itself, so packets that had to be sent again do not show. The results are not in `measurements.json`.
- **Rumble over Bluetooth on Linux:** with 20 rumble commands per second, the rate drops to about 90 reports per second. Measured with an older version.

## Stick Resolution

How finely the reports describe a stick position, per axis: 8 bits is 256 steps, 12 bits is 4096. The hardware measures the sticks with 12 bits. Values finer than that come from averaging, and part of the extra detail is noise.

| Device | Mode | v1.2.0 | v1.3.0 |
| --- | --- | --- | --- |
| **U2W** | Switch 2, wired and Bluetooth | 8 bits | **12 bits** |
| | Switch 1, wired and Bluetooth | 8 bits | **12 bits** |
| | Xbox, Bluetooth | 8 bits | **12 bits** |
| | XInput, wired and 2.4G | 12 bits or more | same |
| | Switch, 2.4G | 12 bits | same |
| **U2BT** | Xbox, Bluetooth | 8 bits | **12 bits** |
| | XInput and Switch, all connections | 12 bits | same |
| **Both** | D-Input, all connections (on the U2W also 8BitDo mode over Bluetooth) | 8 bits | same |

- **Measured:** these are the sizes of the values in the reports. In 30 seconds of circling, the script saw 1750 to 2700 different values per axis in the changed modes, instead of 256. That is too short to see every step. Switch 2 over Bluetooth was not measured separately; it uses the same code as over the cable.
- **Noise at rest:** none, except up to 4 of the 4096 steps on the right stick of the U2BT.
- **Why D-Input stays at 8 bits:** its report has one byte per stick axis, and SDL, which many games use, [reads exactly those bytes](https://github.com/libsdl-org/SDL/blob/main/src/joystick/hidapi/SDL_hidapi_8bitdo.c) for these controllers. A report with larger stick fields would no longer match and would break the controller there. Extra detail elsewhere in the report would be ignored, unless SDL adds support for it.

## Effect of Single Changes

Measured during development, each time just before and after the change. "Before" is the previous build of this firmware, unless it says stock. These were separate tests, so the numbers can differ slightly from the tables above.

| Device | Change | Measured | Before | After |
| --- | --- | --- | --- | --- |
| **U2W** | Longer Bluetooth packets to a Switch 2 | Reports/s | 50 | **200** |
| | Preferred Bluetooth speed on Linux | Reports/s on the first connection after Bluetooth starts | 22 | **133** |
| | Bluetooth reports timed to the radio | Reports/s in 8BitDo mode | 115–120 | **133** |
| | Bluetooth reports sent 2 ms instead of 3 ms ahead | Age of the data | – | **1 ms newer** |
| | Stick scan on the cable | New stick data/s in XInput | 920 | **986** |
| | | New stick data/s in D-Input | 788 | **932** |
| | | Reports/s in D-Input | **990** | 977 |
| | No gyro requests without gyro, one shared poller *(v1.3.0, one run)* | New stick data/s in wired D-Input | 932 | **966** |
| | | New gyro data/s in wired D-Input | 389 | **400** |
| | | Reports/s in wired D-Input | **977** | 969 |
| | Wired reports timed to the host | Reports/s in Switch 1 mode | 120.5 | **125** |
| | Stick freeze workaround | Freezes in 5 minutes of wired D-Input | up to 6 | **0** |
| | Gyro requests timed to Bluetooth reports *(v1.4.0)* | Age of the gyro data in Switch 2 mode, average | 1.9 ms | **0.9 ms** |
| | | Same, 90% within | 3.3 ms | **1.3 ms** |
| | Gyro drift fixes *(v1.4.0, one run)* | Drift at rest in wired Switch 2 mode | 0.7°/s | **0.03°/s** |
| | | Tilt error after turning 90° and back, 5 times | 10–12° | **0.6–0.8°** |
| **U2BT** | No skipped wired reports | Reports/s in D-Input | 302 | **334** |
| | | New stick data/s in XInput | 262 | **324** |
| | No repeated stick values | Repeats in wired D-Input | 15% | **0%** |
| | No waiting for the lights | Reports/s in 2.4G D-Input | 227 | **246** |
| | Later stick requests | Stick delay, wired *(calculated)* | 7.2 ms *(stock)* | **2.8 ms** |
| | | Stick delay, Bluetooth *(calculated)* | 18.5 ms *(stock)* | **5.1 ms** |

The gyro rows are from one U2W, and the sensor differs per controller:

- **Age of the gyro data:** counted by the controller itself in a [test build](../tools/u2w_imu_log.py) that switches between the old and new timing, about 3500 reports each. It runs from the moment the controller has the newest sample until it makes the report, so it is not the total delay. In 8BitDo mode the old timing gave 2.0 ms and the new one should give 1.1–1.8 ms: requests 2.5 and 3 ms ahead were measured, and the firmware uses 2.75.
- **Drift and tilt error:** measured on a table with [`tools/rotation_check.py`](../tools/rotation_check.py), 5 times to the right and 5 times to the left. Only up/down and roll can be checked, because gravity does not show left/right. "Before" already had the fix for fast turns, which these slow turns do not need. Most of the drift came from the zero offset of the sensor.

The stick delays come from running the firmware code in an emulator with a model of the stick chip. They have not been measured on a controller.

## Longest Gaps

The raw results also list the longest gap of each run, but it says little about the firmware. In every mode except XInput, the script notes the time when it reads a report, so a short pause of the PC can look like a gap. Gaps of 10–20 ms showed up that way with stock firmware too. In XInput, Linux itself records the arrival time.

## Test Setup

| | |
| --- | --- |
| **CPU** | AMD Ryzen 5 9600X |
| **Mainboard** | Gigabyte B650 Eagle AX |
| **USB** | Port on the AMD 600 series chipset controller |
| **Bluetooth** | Intel AX210, BlueZ 5.88 |
| **System** | CachyOS, Linux 7.4.0 |

The Bluetooth adapter matters most: another one can give different Bluetooth results. The CPU should make little difference, because reading 1000 reports per second is light work.

## Measure It Yourself

```bash
python3 tools/measure.py --save before.json
python3 tools/measure.py --save after.json
python3 tools/measure.py --compare before.json after.json
```

Close Steam, browsers and games first. Only compare runs made on the same PC, in the same mode and at the same distance.
