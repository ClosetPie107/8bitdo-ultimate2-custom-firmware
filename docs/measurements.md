# Measurements: Stock vs. Custom Firmware

[← Back to README](../README.md)

Report rates of all four devices, measured on 30 December 2026 with [`tools/measure.py`](../tools/measure.py) on one Linux PC (kernel 7.4), while circling both sticks. Each mode was measured at least twice, and the runs of a mode agreed within 1% (gyro in stock 2.4G D-Input: 4%). The tables show averages; [`measurements.json`](measurements.json) has the results of every run.

- **New stick data:** reports in which the sticks changed. A report that repeats the previous position does not count.
- **Late:** reports that came more than 1.5 times the normal interval after the previous one. Lower is better.
- **99% within:** 99% of the gaps between reports were this long or shorter.

These are rates, **not latency**: a firmware can send as many reports and still send older data.

## Ultimate 2 Wireless

Stock: controller v1.10, receiver v1.06. Custom: both devices with custom firmware, the receiver with the [faster receiver patch](u2w-dongle.md#optional-faster-24g-d-input).

| Mode | Firmware | Reports/s | New stick data/s | New gyro data/s | Late/s | 99% within |
| --- | --- | --- | --- | --- | --- | --- |
| **Wired XInput** | Stock | 1000 | 961 | – | – | 2 ms |
| | Custom | 1000 | **986** | – | – | 2 ms |
| **Wired D-Input** | Custom only | 977 | 932 | 389 | 24 | 2 ms |
| **Wired Switch 2** | Custom only | 250 | 250 | 249 | 0.3 | 4 ms |
| **Wired Switch 1** (`--variant switch1`) | Custom only | 125 | 125 | 125 | 0 | 8 ms |
| **2.4G XInput** | Stock | 1000 | 964 | – | – | 2 ms |
| | Custom | 1000 | **978** | – | – | 2 ms |
| **2.4G D-Input** | Stock | 1000 | **842** | 117 | 0.3 | 1 ms |
| | Custom | 1000 | 738 | **395** | 0.8 | 1 ms |
| **2.4G Switch** | Stock | 62.5 | 62.5 | 62.5 | 0 | 16 ms |
| | Custom | **125** | **125** | **125** | 0.2 | 8 ms |
| **Bluetooth, 8BitDo mode** | Stock | 121 | 121 | 120 | 17.5 | 15 ms |
| | Custom | **133** | **133** | **133** | 0.5 | 9 ms |
| **Bluetooth, Xbox** | Custom only | 133 | 133 | – | 0.4 | 9 ms |
| **Bluetooth, Switch 1** (`--variant switch1`) | Custom only | 133 | 133 | 133 | 0.6 | 9 ms |
| **Bluetooth, Switch 2** (on a Switch 2) | Custom only | 200 | 200 | 199 | 0.3 | 5 ms |

- **2.4G D-Input** is a trade-off: more than three times as much gyro data, for 12% less stick data.
- **XInput:** Linux hides reports in which nothing changed, so the 1000 reports per second come from a separate recording of the raw USB traffic. That was not repeated after the last change to the cable timing.
- **Wired XInput, stock:** measured with the rear switch on 2.4G. On Bluetooth it was 952.
- **Wired Switch 1** was measured just before the last change to the cable timing.
- **Bluetooth, Switch 2** was measured once, for 45 seconds, by recording the radio traffic between the controller and a Switch 2 with an nRF52 sniffer and [`tools/sniff_slots.py`](../tools/sniff_slots.py).

## Ultimate 2 Bluetooth

Stock: controller v2.02, receiver v1.03. Custom: both devices with custom firmware.

| Mode | Firmware | Reports/s | New gyro data/s | Late/s | 99% within |
| --- | --- | --- | --- | --- | --- |
| **Wired XInput** | Stock | 214 | – | 57 | 8 ms |
| | Custom | **324** | – | 6.7 | 5 ms |
| **Wired D-Input** | Custom only | 334 | 334 | 1.1 | 4 ms |
| **Wired Switch** | Stock | 101 | 101 | 13 | 16 ms |
| | Custom | **125** | **125** | 0 | 10 ms |
| **2.4G XInput** | Stock | 231 | – | 32 | 7 ms |
| | Custom | **250** | – | 5 | 6 ms |
| **2.4G D-Input** | Custom only | 246 | 246 | 18 | 6 ms |
| **2.4G Switch** | Stock | 83 | not measured | – | – |
| | Custom | **125** | **125** | 0 | 8 ms |
| **Bluetooth, Switch** | Stock | 76 | 76 | 34 | 45 ms |
| | Custom | **132** | **132** | 10 | 15 ms |
| **Bluetooth, D-Input** | Custom only | 132 | 132 | 9.7 | 15 ms |
| **Bluetooth, Xbox** | Custom only | 132 | – | 9.5 | 15 ms |

- Nearly every report has new stick data here, so there is no separate column for it.
- **XInput:** only reports in which something changed count, because Linux hides the others.
- **2.4G Switch on stock** was not measured: the 83 follows from the 12 ms timer in its firmware. The stock receiver picks XInput by itself on a PC.
- **Bluetooth Switch mode** is about a PC. A Switch chooses the Bluetooth timing itself, so the rate there can be different. It has not been measured.

## Longest Gaps

The raw results also list the longest gap of each run, but it says little about the firmware. In every mode except XInput, the script notes the time when it reads a report, so a short pause of the PC can look like a gap. Gaps of 10–20 ms showed up that way with stock firmware too. In XInput, Linux itself records the arrival time.

## Measure It Yourself

```bash
python3 tools/measure.py --save before.json
python3 tools/measure.py --save after.json
python3 tools/measure.py --compare before.json after.json
```

Close Steam, browsers and games first. Only compare runs made on the same PC, in the same mode and at the same distance.
