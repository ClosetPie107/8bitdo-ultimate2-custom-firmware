# 8BitDo Ultimate 2 — Custom Firmware

Unofficial open-source firmware patches for all four **8BitDo Ultimate 2** hardware targets.

> [!IMPORTANT]
> The **Ultimate 2 Wireless** (Xbox A/B/X/Y layout) and **Ultimate 2 Bluetooth** (Switch B/A/Y/X layout) are **completely different hardware platforms**. Pick the row matching your device below.

| Hardware Target | Layout | Stock FW | Highlights | Guide |
| --- | --- | --- | --- | --- |
| **Ultimate 2 Wireless Controller** (`0x6012`) | Xbox (A/B/X/Y) | v1.10 | Switch 2 Bluetooth + wired Switch, Xbox Bluetooth (Series / Elite paddles), 4 Bluetooth slots, 1000 Hz wired D-Input, up to 400 Hz gyro, stick freeze fix, Linux Steam Input fix | **[docs/u2w-controller.md](docs/u2w-controller.md)** |
| **Ultimate 2 Wireless 2.4G Receiver** (`0x6013`) | Xbox (A/B/X/Y) | v1.06 | 125 Hz Switch Pro mode (up from 62.5 Hz), stick centre fix, Square as Capture, optional faster sticks and 400 Hz gyro in D-Input | **[docs/u2w-dongle.md](docs/u2w-dongle.md)** |
| **Ultimate 2 Bluetooth Controller** (`0x600f`) | Switch (B/A/Y/X) | v2.02 | D-Input over Bluetooth and USB (gyro, rumble, extra buttons), Xbox Bluetooth (One S / Elite paddles), 4 Bluetooth slots, USB mode choice (D-Input / XInput / Switch), faster wired XInput and 2.4G gyro | **[docs/u2bt-controller.md](docs/u2bt-controller.md)** |
| **Ultimate 2 Bluetooth 2.4G Receiver** (`0x6011`) | Switch (B/A/Y/X) | v1.03 | D-Input with 6-axis gyro, rumble & paddles (`2dc8:6012`), 125 Hz Switch Pro, runtime mode switching | **[docs/u2bt-dongle.md](docs/u2bt-dongle.md)** |

> [!WARNING]
> **Flashing custom firmware carries risk.**
> - These are **unofficial**, community-made patches with **no warranty** of any kind. Interrupting power or USB mid-write can brick a device.
> - **Do not mix hardware models or versions** (e.g., Ultimate 2 Wireless vs. Ultimate 2 Bluetooth vs. Ultimate 2C). Every flasher verifies hardware identity and firmware version before erasing anything and aborts on a mismatch.
> - **No proprietary 8BitDo binaries are distributed here.** Each flasher patches your own stock firmware locally (from your device or directly from 8BitDo's official API) and saves a backup before writing. Every target can be restored to stock at any time.

## Prerequisites (All Targets)

- **Python 3.10+** and **`hidapi`**:
  ```bash
  pip install hidapi
  ```
- **Linux:** you may need `sudo` or a `udev` rule granting access to boot mode (`2dc8:3208`) and receiver VID/PIDs.
- **No compiler needed to flash:** prebuilt patch files in `dist/` contain only our patch sections.

## More Guides

- [Using the Square button in D-Input](docs/square-button.md): map it to screenshots or another action, on all four devices
- [Measurements](docs/measurements.md): report rates of stock and custom firmware compared, in every mode

## Repository Layout

- [`docs/`](docs/) — User guides, flashing instructions, and technical/developer notes for each target
- [`tools/`](tools/) — Python flashers, backup/restore utilities, and Linux `udev` rules
- [`dist/`](dist/) — Precompiled patch JSON files (zero 8BitDo bytes)
- [`patches/`](patches/) — C/assembly patch sources, build scripts, and host unit tests

## License

MIT — see [LICENSE](LICENSE). Hardware, protocol, and tooling credits are listed in each target's guide under [`docs/`](docs/).
