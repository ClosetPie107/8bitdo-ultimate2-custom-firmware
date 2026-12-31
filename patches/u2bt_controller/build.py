#!/usr/bin/env python3
"""Build the Xbox Elite Series 2 (Bluetooth Classic) patch for the Ultimate 2
Bluetooth controller (type 97, YC3121-L), on top of stock public v2.02.

Compiles patches/u2bt_controller/ (elite.c, hooks.S, link.ld) with arm-none-eabi-gcc,
optionally exports a redistribution-safe JSON patch (zero proprietary 8BitDo bytes)
to dist/u2bt-controller-v2.02-elite.patch.json, and/or writes a flashable section-1 .dat.

Usage:
    python3 patches/u2bt_controller/build.py --fetch \
        --export-patch dist/u2bt-controller-v2.02-elite.patch.json
    python3 patches/u2bt_controller/build.py --base backups/u2bt-controller-stock-v2.02.dat \
        -o /tmp/u2bt-elite.dat
"""

from __future__ import annotations

import argparse
import json
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SRC = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT / "tools"))
import u2bt_ctrl_patch as cp  # noqa: E402
import u2bt_ctrl_repack as rp  # noqa: E402

DEFAULT_CACHE = ROOT / "backups" / "u2bt-controller-stock-v2.02.dat"

CC = [
    "arm-none-eabi-gcc", "-mcpu=cortex-m0", "-mthumb", "-Os", "-ffreestanding",
    "-fno-builtin", "-nostdlib", "-ffunction-sections", "-fno-common",
    "-Wall", "-Wextra", "-Werror",
]


def thumb_bl(src: int, dst: int) -> bytes:
    off = (dst & ~1) - (src + 4)
    if not -(1 << 22) <= off < (1 << 22):
        raise ValueError("bl out of range")
    off = (off >> 1) & 0x3FFFFF
    hi = 0xF000 | (off >> 11)
    lo = 0xF800 | (off & 0x7FF)
    return struct.pack("<HH", hi, lo)


PROFILES = {
    "elite": {
        "cflags": [],
        "report1": cp.REPORT1,
        "pnp_pid": cp.PNP_PID_ELITE,
        "report_len": 40,   # HIDP 0xa1 + report ID 0x01 + 38 data bytes
        "report2_ac_home": False,
    },
    "one-s": {
        "cflags": ["-DXBOX_ONE_S"],
        "report1": cp.REPORT1_ONE_S,
        "pnp_pid": cp.PNP_PID_ONE_S,
        "report_len": 18,   # HIDP 0xa1 + report ID 0x01 + 16 data bytes
        "report2_ac_home": True,
        "extra_hooks": [
            # Distinct mode-3 BD_ADDR so switching between elite (0b05) and one-s (02fd)
            # never collides with cached Windows/macOS/Linux Bluetooth SDP/HID entries:
            # 0x0101f0a2: `adds r1, r1, #1` (0x1c49) -> `adds r1, r1, #7` (0x1dc9).
            (0x0101F0A2, bytes.fromhex("c91d"), "mode 3 BD_ADDR salt for one-s"),
        ],
    },
}
DEFAULT_XBOX = "one-s"

# --radio-log: these replace the hook at the same address, or add one. See radio_log.c.
RADIO_LOG_SOURCES = ("radio_log.c", "radio_log_hooks.S")
RADIO_LOG_HOOKS = {
    0x0102A5D8: ("log_boot_select", "boot: clear the log state"),
    0x0102AF4C: ("log_usb_send", "wired Switch report: send the log in the motion data"),
    0x0102DF96: ("log_poll", "main loop: watch the Bluetooth send queue"),
    0x01021E04: ("log_queue_free", "report task: log the queue check"),
    0x0103237E: ("log_queue_send", "Bluetooth send: log the time"),
    0x0101A236: ("log_next_event", "Bluetooth events: count them"),
    0x0101A646: ("log_sniff_entry", "BT sniff SysTick: log the interval"),
}


def compile_cave(work: Path, extra_cflags: list[str] | None = None,
                 extra_sources: tuple[str, ...] = ()) -> tuple[bytes, dict[str, int]]:
    objs = []
    for src in ("elite.c", "hooks.S", *extra_sources):
        o = work / (src + ".o")
        flags = CC + (extra_cflags or [] if src.endswith(".c") else [])
        subprocess.run(flags + ["-c", str(SRC / src), "-o", str(o)], check=True)
        objs.append(str(o))
    elf = work / "elite.elf"
    subprocess.run(["arm-none-eabi-ld", "-T", str(SRC / "link.ld"), "-o", str(elf), *objs],
                   check=True)
    binf = work / "elite.bin"
    subprocess.run(["arm-none-eabi-objcopy", "-O", "binary", "-j", ".cave", str(elf), str(binf)],
                   check=True)
    syms: dict[str, int] = {}
    out = subprocess.run(["arm-none-eabi-nm", str(elf)], check=True,
                         capture_output=True, text=True).stdout
    for line in out.splitlines():
        parts = line.split()
        if len(parts) == 3:
            syms[parts[2]] = int(parts[0], 16)
    return binf.read_bytes(), syms


def build_profile(raw: bytes, stock_app: bytes, profile_name: str, radio_log: bool = False) -> dict:
    prof = PROFILES[profile_name]
    app = bytearray(stock_app)

    with tempfile.TemporaryDirectory() as td:
        cave, syms = compile_cave(Path(td), prof["cflags"],
                                  RADIO_LOG_SOURCES if radio_log else ())
    print(f"[{profile_name}] cave: {len(cave)} bytes at {cp.CAVE:#010x}")
    for s in ("elite_bt_mode", "elite_boot_select", "elite_tick_select",
              "elite_keep_reboot", "elite_get_bdaddr", "elite_write_pairing_slot",
              "elite_reconnect_slot", "elite_read_wakeup_slot",
              "elite_read_sw2_wake", "elite_check_sw2_wake",
              "elite_clear_sw2_wake", "elite_save_sw2_wake",
              "dinput_sdp_meta", "dinput_set_sdp", "dinput_bt_build",
              "bt_sniff_systick",
              "dinput_hid_rx", "dinput_ctrl_rx", "dinput_name",
              "wired_usb_connect", "wired_usb_unplug",
              "wired_dinput_enum", "wired_dinput_out",
              "wired_want_digital_triggers", "stick_poll",
              "stick_parser_done", "stick_take", "report_send", "report_rearm", "wired_dinput_send", "wired_xinput_send",
              "lights_wait", "flash_begin",
              "elite_build", "elite_name"):
        print(f"  {s} = {syms[s]:#010x}")

    rlen = prof["report_len"]
    # Input stock app is already SHA-256 pinned by validate_stock_dat(), so no
    # stock instruction preimages need to be embedded here or in the JSON patch.
    hook_specs = [
        (0x0101F25C, thumb_bl(0x0101F25C, syms["elite_bt_mode"]),
         "selector: BT -> mode 0/1/3"),
        (0x0102A5D8, thumb_bl(0x0102A5D8, syms["elite_boot_select"]),
         "boot: restore 4-slot BT state + select"),
        (0x01023CC4, thumb_bl(0x01023CC4, syms["elite_tick_select"]),
         "main loop: power-on 4-slot chord window"),
        (0x01028BC8, thumb_bl(0x01028BC8, syms["elite_keep_reboot"]),
         "reconnect retry: keep active BT slot across reboot"),
        (0x0101C43E, thumb_bl(0x0101C43E, syms["elite_keep_reboot"]),
         "pair button: keep active BT slot across reboot"),
        (0x0101F05A, thumb_bl(0x0101F05A, syms["elite_get_bdaddr"]),
         "BT init BD_ADDR: per-slot salt"),
        (0x0101D42A, thumb_bl(0x0101D42A, syms["elite_get_bdaddr"]),
         "WakeUpNS BD_ADDR: per-slot salt"),
        (0x0102AFEC, thumb_bl(0x0102AFEC, syms["elite_get_bdaddr"]),
         "Switch Device Info BD_ADDR: per-slot salt"),
        (0x0101A594, thumb_bl(0x0101A594, syms["elite_write_pairing_slot"]),
         "BT pairing save: write to active flash slot"),
        (0x0102A7DC, thumb_bl(0x0102A7DC, syms["elite_write_pairing_slot"]),
         "A6 06 pairing save: write to active flash slot"),
        (0x01028A24, thumb_bl(0x01028A24, syms["elite_reconnect_slot"]),
         "BT reconnect: index active flash slot"),
        (0x0102BE6E, thumb_bl(0x0102BE6E, syms["elite_read_wakeup_slot"]),
         "WakeUpNS: copy active flash slot record"),
        (0x0101DA2E, thumb_bl(0x0101DA2E, syms["elite_read_sw2_wake"]),
         "Switch 2 BLE wake read: gate to flash slot 0 (Right)"),
        (0x01029146, thumb_bl(0x01029146, syms["elite_check_sw2_wake"]),
         "Switch 2 wake host-change check: gate to flash slot 0"),
        (0x0101C438, thumb_bl(0x0101C438, syms["elite_clear_sw2_wake"]),
         "Switch 2 wake Pair clear: gate to flash slot 0"),
        (0x0102494e, thumb_bl(0x0102494e, syms["elite_save_sw2_wake"]),
         "Switch 2 wake save: gate to flash slot 0"),
        (0x01023B8C, bytes.fromhex("052817d0"),
         "pair button: enable in all BT modes 0/1/3 (cmp r0,#5; beq skip)"),
        # Mode 1 (D-Input + 6-axis gyro + rumble over BT Classic, 2dc8:6012)
        (0x01028C72, bytes.fromhex("02e0"),
         "mode 1: keep stock LMP features (skip BT_ResetFeatures)"),
        (0x01028C82, thumb_bl(0x01028C82, syms["dinput_name"]),
         "mode 1 Bluetooth name"),
        (0x01028C96, thumb_bl(0x01028C96, syms["dinput_set_sdp"]),
         "mode 1 SDP blob in cave (leaves stock 0x01037cf6 untouched for mode 5)"),
        (0x01028CAC, bytes.fromhex("0c21"),
         "mode 1: BT_SetSniff(1, 12) (7.5 ms / 133.3 Hz; keep LMP features intact)"),
        # Mode 0 (Switch): stock never asks for Sniff here, only prints a log line.
        # Continue at mode 1's BT_SetSniff(1, 12) instead.
        (0x01028C5A, bytes.fromhex("27e0"),
         "mode 0: also BT_SetSniff(1, 12) (b.n 0x01028cac)"),
        (0x01026FE6, thumb_bl(0x01026FE6, syms["dinput_bt_build"]),
         "mode 1 34-byte D-Input + 6-axis IMU builder"),
        (0x01026FF2, bytes((35, 0x22)),
         "mode 1 report length 13 -> 35 (0xa1 0x01 + 33 payload bytes)"),
        (0x01024F50, thumb_bl(0x01024F50, syms["dinput_hid_rx"]),
         "mode 1 Report 0x05 rumble on BT Interrupt OUT (0xa2 0x05)"),
        (0x0101A3B8, thumb_bl(0x0101A3B8, syms["dinput_ctrl_rx"]),
         "mode 1 Report 0x05 rumble on BT Control SET_REPORT (0x52 0x05)"),
        (0x0101A646, thumb_bl(0x0101A646, syms["bt_sniff_systick"]),
         "BT sniff SysTick: 7 ms -> 7.6 ms (364800 cyc) so 12-slot Sniff keeps 0-packet queue"),
        (0x0102A62A, bytes.fromhex("21e0"),
         "mode 1 boot: skip hidden R+B+USB factory test-mode check"),
        # Wired USB mode switching (Hold B=D-Input / X=XInput / Y=Switch + saved mode)
        # and upgraded 333 Hz (3 ms) wired D-Input + 6-axis gyro + rumble (2dc8:6012)
        (0x010242D2, thumb_bl(0x010242D2, syms["wired_usb_connect"]),
         "USB connect: Hold B/X/Y wired mode switch + remembered wired mode"),
        (0x0102432e, thumb_bl(0x0102432e, syms["wired_usb_unplug"]),
         "USB unplug: clear wired latch + stop rumble motors"),
        (0x01024500, thumb_bl(0x01024500, syms["wired_dinput_enum"]),
         "wired D-Input enum: raise SysTick to 3 ms (333 Hz)"),
        (0x0102725A, thumb_bl(0x0102725A, syms["dinput_bt_build"]),
         "wired D-Input: 34-byte report + live 6-axis IMU + hair-trigger snap"),
        (0x0102725e, bytes((34, 0x21)),
         "wired D-Input report length 12 -> 34 (0x01 + 33 payload bytes)"),
        (0x0102E622, thumb_bl(0x0102E622, syms["wired_dinput_out"]),
         "wired D-Input EP2 OUT: Report 0x05 rumble (keep 0x81 vendor intact)"),
        (0x0102899A, thumb_bl(0x0102899A, syms["wired_want_digital_triggers"])
         + bytes.fromhex("002822d012e0"),
         "trigger scan: gate analog->digital ZL/ZR on USB_MODE while wired"),
        (0x0103685f, bytes.fromhex("1260"),
         "wired D-Input USB PID 0x600f -> 0x6012"),
        (0x01036AFF, bytes.fromhex("01"),
         "wired D-Input USB HID descriptor: Report ID 0x03 -> 0x01"),
        (0x01036B58, bytes.fromhex("17"),
         "wired D-Input USB HID descriptor: 1 -> 23 byte battery+IMU block (136 B)"),
        # Wired XInput (USB_MODE = 3): EP 0x81 already has bInterval = 1 ms; lower SysTick
        # from 4 ms (250 Hz) to 3 ms (333 Hz, matching wired D-Input) on both connect paths
        # while keeping stock usb_ep_ready handshake and ~270 ms stall grace intact.
        (0x0102F1BE, bytes.fromhex("0320"),
         "wired XInput: SysTick 4 ms (250 Hz) -> 3 ms (333 Hz)"),
        (0x01027948, thumb_bl(0x01027948, syms["wired_xinput_alt_enum"]),
         "wired XInput vendor-cmd connect: set SysTick 3 ms (333 Hz) + EP1 ready once"),
        (0x01021EC6, bytes.fromhex("0e28"),
         "wired XInput EP1 IN stall reset: 10 -> 14 ticks (keep ~270 ms grace at 3 ms)"),
        # Wired Switch Pro (USB_MODE = 0, config desc 0x01036aa6): EP 0x81 IN uses
        # bInterval = 4 ms in stock, so any drift/jitter past an 8 ms SysTick boundary
        # slips a full 4 ms to 12 ms (or skips a tick to 16 ms), averaging ~107 Hz.
        # Lower bInterval to 1 ms (matching wired D-Input and XInput) while keeping the
        # stock 8 ms SysTick report cadence (<= 125 Hz) intact for Switch 1/2 safety.
        (0x01036AC7, bytes.fromhex("01"),
         "wired Switch Pro EP 0x81 IN bInterval: 4 ms -> 1 ms"),
        # Mode 3 (Xbox Bluetooth Classic)
        (0x01027080, thumb_bl(0x01027080, syms["elite_build"]),
         "mode 3 input builder"),
        (0x010270C8, bytes((rlen, 0x22)),
         f"mode 3 report length 17 -> {rlen}"),
        (0x01028CC2, thumb_bl(0x01028CC2, syms["elite_name"]),
         "mode 3 Bluetooth name"),
        (0x01028CF0, bytes.fromhex("02e0"),
         "mode 3: keep stock LMP features (skip BT_ResetFeatures for Windows stability)"),
        (0x01028CF8, bytes.fromhex("0c210120"),
         "mode 3: BT_SetSniff(1, 12) (7.5 ms / 133.3 Hz)"),
        # 2.4G Switch/IMU radio mode (RAD_MODE = 0): raise SysTick report timer from 10 ms (100 Hz)
        # to 4 ms (250 Hz), matching XInput/D-Input so patched D-Input gyro streams ~240 Hz with
        # 100% fresh IMU samples (LSM6DS3/TR-C already runs at 416 Hz ODR).
        (0x01018FE4, bytes.fromhex("0420"),
         "2.4G RAD_MODE=0 report timer: 10 ms -> 4 ms (~240 Hz D-Input + live IMU)"),
        # Stick latency: ask the stick chip for data at the end of each tick instead of the start.
        (0x0102DF96, thumb_bl(0x0102DF96, syms["stick_poll"]),
         "main loop: time stick requests to just before the report"),
        (0x01021D40, bytes.fromhex("c046c046"),
         "report task: drop the stick request at the start of the tick"),
        (0x01025CCA, thumb_bl(0x01025CCA, syms["stick_parser_done"]),
         "stick chip parser: keep waiting bytes after a good message"),
        (0x01021F12, thumb_bl(0x01021F12, syms["stick_take"]),
         "report task: finish waiting stick replies before the report"),
        (0x01021FF8, thumb_bl(0x01021FF8, syms["report_send"]),
         "report task: ask for stick data before sending when the tick is short"),
        (0x01027264, thumb_bl(0x01027264, syms["wired_dinput_send"]),
         "wired D-Input: send without waiting up to 1 ms first"),
        (0x0102712A, thumb_bl(0x0102712A, syms["wired_xinput_send"]),
         "wired XInput: send without waiting up to 1 ms first, mark EP1 busy before"),
        (0x01027130, bytes.fromhex("c046c046"),
         "wired XInput: do not mark EP1 busy after the send"),
        # The light animation runs every 11 ticks and made the next report miss its tick (wired: 302 of 333 Hz).
        (0x0101E5CE, thumb_bl(0x0101E5CE, syms["report_rearm"]),
         "report task: plan the next report from the planned time"),
        (0x0101E5F0, thumb_bl(0x0101E5F0, syms["report_rearm"]),
         "report task: plan the next report from the planned time (2nd path)"),
        (0x01029600, thumb_bl(0x01029600, syms["lights_wait"]) + bytes.fromhex("04e0"),
         "lights: do not wait 0.9 ms until the DMA transfer is done in 2.4G, wired D-Input and XInput"),
        (0x01030D22, bytes.fromhex("00b5") + thumb_bl(0x01030D24, syms["flash_begin"])
         + bytes.fromhex("00bd"),
         "flash access: let a light transfer finish first"),
        *prof.get("extra_hooks", []),
    ]
    if radio_log:
        hook_specs = [h for h in hook_specs if h[0] not in RADIO_LOG_HOOKS]
        hook_specs += [(addr, thumb_bl(addr, syms[sym]), what)
                       for addr, (sym, what) in RADIO_LOG_HOOKS.items()]

    for addr, new, what in hook_specs:
        cp.apply_patch_bytes(app, addr, new, what, expected_len=len(new))

    # Sanity-check the in-place patched 136-byte wired USB D-Input HID report descriptor.
    usb_rdesc_off = 0x01036AF8 - cp.BASE
    if bytes(app[usb_rdesc_off:usb_rdesc_off + 136]) != cp.RDESC_34B_USB:
        sys.exit("patched wired USB D-Input report descriptor does not match RDESC_34B_USB")

    o = cp.SDP_ADDR - cp.BASE
    sdp = cp.build_sdp(
        bytes(stock_app[o:o + cp.SDP_LEN]),
        prof["report1"],
        pnp_pid=prof["pnp_pid"],
        report2_ac_home=prof["report2_ac_home"],
    )
    delta = len(sdp) - cp.SDP_LEN
    cave_raw = bytes(cave)
    cave_mut = bytearray(cave_raw)
    cave_pad_len = -len(cave_mut) % 4
    sdp_addr = cp.CAVE + len(cave_mut) + cave_pad_len
    sdp_padded = sdp + b"\xff" * (-len(sdp) % 4)

    m1_o = cp.MODE1_SDP_ADDR - cp.BASE
    dinput_sdp = cp.build_mode1_sdp(
        bytes(stock_app[m1_o:m1_o + cp.MODE1_SDP_LEN]),
        rdesc=cp.RDESC_34B_BT,
        pnp_pid=cp.PNP_PID_DINPUT,
    )
    dinput_sdp_addr = sdp_addr + len(sdp_padded)
    dinput_meta_off = syms["dinput_sdp_meta"] - cp.CAVE
    cp.patch_dinput_sdp_meta(cave_mut, dinput_meta_off, dinput_sdp_addr)
    cave_full = bytes(cave_mut) + b"\xff" * cave_pad_len + sdp_padded + dinput_sdp
    print(f"  mode-3 SDP blob: {len(sdp):#x} bytes at {sdp_addr:#010x} (stock {cp.SDP_LEN:#x}, "
          f"PnP PID {prof['pnp_pid'].hex()})")
    print(f"  mode-1 SDP blob: {len(dinput_sdp):#x} bytes at {dinput_sdp_addr:#010x} "
          f"(PnP PID {cp.PNP_PID_DINPUT.hex()}, meta @ cave+{dinput_meta_off:#x})")

    cp.apply_patch_bytes(
        app, cp.SDP_PTR_LIT, struct.pack("<I", sdp_addr),
        "mode 3 SDP pointer -> cave copy",
        expected_len=4, old=struct.pack("<I", cp.SDP_ADDR),
    )
    if not 0 <= 0xB0 + delta <= 0xFF:
        sys.exit("SDP length change does not fit adds imm8")
    for a_ in cp.SDP_LEN_ADDS:
        cp.apply_patch_bytes(
            app, a_, bytes((0xB0 + delta, 0x31)),
            f"mode 3 SDP length {cp.SDP_LEN:#x} -> {len(sdp):#x}",
            expected_len=2, old=bytes((0xB0, 0x31)),
        )

    app += cave_full
    app += b"\xff" * (-len(app) % rp.BLOCK_BYTES)
    if len(app) > rp.MAX_APP_LEN:
        sys.exit("patched application too large")

    patched_app = bytes(app)
    out_dat = rp.build(raw, patched_app)
    app_sha = cp.sha256(patched_app)
    print(f"  app {len(patched_app):#x} bytes, sha256 {app_sha}")

    choice_doc = {
        "pnp_pid": prof["pnp_pid"].hex(),
        "patched_app_len": len(patched_app),
        "patched_app_sha256": app_sha,
        "cave_hex": cave_raw.hex(),
        "report1_hex": prof["report1"].hex(),
        "dinput_pnp_pid": cp.PNP_PID_DINPUT.hex(),
        "dinput_rdesc_hex": cp.RDESC_34B_BT.hex(),
        "dinput_sdp_meta_off": dinput_meta_off,
        **({"report2_ac_home": True} if prof["report2_ac_home"] else {}),
        "patches": [
            {
                "addr": f"{addr:#010x}",
                "len": len(new),
                "new_hex": new.hex(),
                "what": what,
            }
            for addr, new, what in hook_specs
        ],
    }
    return {
        "choice_doc": choice_doc,
        "patched_app": patched_app,
        "out_dat": out_dat,
    }


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    src_g = ap.add_mutually_exclusive_group(required=True)
    src_g.add_argument("--fetch", action="store_true",
                       help="fetch stock public v2.02 from 8BitDo API (cached under backups/)")
    src_g.add_argument("--base", type=Path, help="local stock type 97 v2.02 .dat")
    ap.add_argument("--xbox", choices=tuple(PROFILES), default=DEFAULT_XBOX,
                    help=f"Xbox Bluetooth Classic profile for -o/--app-out (default: {DEFAULT_XBOX})")
    ap.add_argument("--export-patch", type=Path,
                    help="write redistribution-safe JSON patch with all --xbox profiles "
                         "(e.g. dist/u2bt-controller-v2.02-elite.patch.json)")
    ap.add_argument("-o", "--output", type=Path, help="write repacked section-1 .dat")
    ap.add_argument("--app-out", type=Path, help="also write patched plaintext app")
    ap.add_argument("--radio-log", action="store_true",
                    help="test build that logs Bluetooth timing (read it with "
                         "tools/u2bt_radio_log.py); only with -o/--app-out")
    a = ap.parse_args()
    if a.radio_log and a.export_patch:
        ap.error("--radio-log cannot be combined with --export-patch")

    raw = cp.fetch_stock_dat(cache_path=DEFAULT_CACHE) if a.fetch else cp.load_stock_dat(a.base)
    stock_app = cp.validate_stock_dat(raw)

    if a.export_patch:
        built = {name: build_profile(raw, stock_app, name) for name in PROFILES}
        def_doc = built[DEFAULT_XBOX]["choice_doc"]
        doc = {
            "format": cp.PATCH_FORMAT,
            "target": "8BitDo Ultimate 2 Bluetooth Controller (type 97, YC3121-L, v2.02)",
            "base_dat_sha256": cp.STOCK_DAT_SHA256,
            "base_app_sha256": cp.STOCK_APP_SHA256,
            "cave_addr": cp.CAVE,
            **def_doc,
            "options": {
                "xbox": {
                    "default": DEFAULT_XBOX,
                    "choices": {name: built[name]["choice_doc"] for name in PROFILES},
                }
            },
        }
        cp.atomic_write_bytes(a.export_patch, (json.dumps(doc, indent=2) + "\n").encode("utf-8"))
        # Self-check: applying every profile (and the default) must reproduce out_dat identically.
        for name in PROFILES:
            rt_dat, rt_app = cp.apply_patch_file(raw, a.export_patch, {"xbox": name})
            if rt_app != built[name]["patched_app"] or rt_dat != built[name]["out_dat"]:
                sys.exit(f"SELF-TEST FAILED: JSON patch round-trip mismatch for xbox={name}")
        rt_dat, rt_app = cp.apply_patch_file(raw, a.export_patch)
        if rt_app != built[DEFAULT_XBOX]["patched_app"] or rt_dat != built[DEFAULT_XBOX]["out_dat"]:
            sys.exit("SELF-TEST FAILED: JSON patch default round-trip mismatch")
        print(f"wrote {a.export_patch} (round-trip verified for {', '.join(PROFILES)}; "
              f"default xbox={DEFAULT_XBOX})")
        chosen = built[a.xbox]
    else:
        chosen = build_profile(raw, stock_app, a.xbox, a.radio_log)

    if a.output:
        cp.atomic_write_bytes(a.output, chosen["out_dat"])
        print(f"wrote {a.output} ({len(chosen['out_dat'])} bytes)")
    if a.app_out:
        cp.atomic_write_bytes(a.app_out, chosen["patched_app"])
        print(f"wrote {a.app_out} ({len(chosen['patched_app'])} bytes)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
