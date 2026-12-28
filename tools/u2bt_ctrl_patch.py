#!/usr/bin/env python3
"""Shared patch layout, verification, and 8BitDo API fetch helpers for U2BT controller (type 97).

Contains no proprietary 8BitDo firmware bytes — only pinned SHA-256 verification hashes,
our Elite Series 2 HID Report 1 descriptor, and redistribution-safe JSON patch application.
"""

from __future__ import annotations

import hashlib
import json
import os
import struct
import sys
import tempfile
import urllib.request
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import u2bt_ctrl_repack as rp  # noqa: E402

PATCH_FORMAT = "u2bt-ctrl-yc3121-patch-v1"

BASE = rp.APP_ADDR                        # 0x01018000
CAVE = 0x01038C00                         # stock section-1 end (0x20c00 bytes)
STOCK_APP_LEN = CAVE - BASE               # 0x20c00

STOCK_DAT_SHA256 = "313f4ce6e21cdbc5aa4e4402dc70080bdbfee5d499cf7aa99f1db29a1306964b"
STOCK_APP_SHA256 = "e1b3ea0876e2eec43c6945e8380564869e531db5305747eeef1699838b01522c"

SDP_ADDR, SDP_LEN = 0x01037A11, 0x2D9     # stock mode-3 SDP blob (HID + PnP records)
SDP_PTR_LIT = 0x01028E08                  # literal: blob address (SET_SDP + log)
SDP_LEN_ADDS = (0x01028CC6, 0x01028CD4)   # `adds r1, #0xb0` after ldr r1, =0x229
DESC_OFF, DESC_LEN = 0xE3, 306            # HID descriptor inside the stock SDP blob
DESC_TAIL = 140                           # stock reports 2/3/4, kept verbatim
SDP_LEN_FIELDS = (0x0D, 0xD8, 0xDB, 0xE0)
PNP_OFF = 0x01037CD3 - 0x01037A11         # 09 02 02 09 <pid be>

# Stock mode-1 ("GAMEPAD_J_M") SDP blob (shared by mode 5, so mode 1 uses a cave copy).
MODE1_SDP_ADDR, MODE1_SDP_LEN = 0x01037CEA, 0x1F6
MODE1_DESC_OFF, MODE1_DESC_LEN = 0xD8, 116
MODE1_PNP_OFF = 0x1DF                     # 09 02 02 09 60 0f
PNP_PID_DINPUT = bytes.fromhex("6012")
USB_PID_DINPUT_ADDR = 0x01036853          # wired D-Input device descriptor idProduct (little-endian)
# 0x6012 = Ultimate 2 Wireless (works with older SDL/Steam); 0x6011 = Ultimate 2 Bluetooth receiver
# (SDL 3.4.22+; Steam only has a generic profile for it).
DEFAULT_DINPUT_PID = 0x6012
DINPUT_PIDS = (0x6012, 0x6011)
DINPUT_SDP_META_PLACEHOLDER = struct.pack("<II", 0x44495344, MODE1_SDP_LEN)

# Ultimate 2 34-byte D-Input HID Report Descriptor for BT Classic (116 bytes):
# identical to the 2.4G dongle's RDESC_34B (Report ID 0x01: hat, sticks, triggers,
# 24 buttons incl. L4/R4/PL/PR, battery, 12-byte 6-axis IMU; Report ID 0x05 rumble),
# without the USB-only 0x02/0x81 vendor reports.
RDESC_34B_BT = bytes.fromhex(
    "05010905a1018501050115002507463b01950175046514093981427501950481"
    "01150026ff0009300931093209359504750881020502150026ff0009c409c595"
    "0275088102050919012918150025017501951881020506092015002564750895"
    "178102050f0970850515002564750895049102c0"
)

# 136-byte wired USB D-Input HID Report Descriptor (RDESC_34B_BT + stock 0x02/0x81
# vendor reports, identical in layout and length to stock 0x01036aec & dongle RDESC_34B).
RDESC_34B_USB = RDESC_34B_BT[:-1] + bytes.fromhex(
    "850209027508953f8103858109037508953f9183c0"
)

# Report 1, 38 data bytes (39 with report ID 0x01). Byte n here = SDL data[n].
#  1-8  X Y Z Rz u16 (Z/Rz right stick, as Android and SDL expect)
#  9-12 Brake (LT), Accelerator (RT): 10 bits + 6 pad each
#  13   hat nibble + pad
#  14-15 Buttons 1-15 (sparse Xbox BT layout) + pad
#  16   Consumer Record (share) + pad
#  17   Consumer Assign Selection: paddles P1..P4 nibble + pad
#  18   Buttons 21-24: same paddles + pad
#  19   Consumer Order Movie: profile (0 = unmapped)
#  20-38 constant
REPORT1 = bytes.fromhex("""
05 01 09 05 a1 01 85 01
09 30 09 31 09 32 09 35 15 00 27 ff ff 00 00 95 04 75 10 81 02
05 02 09 c5 15 00 26 ff 03 95 01 75 0a 81 02 15 00 25 00 75 06 95 01 81 03
05 02 09 c4 15 00 26 ff 03 95 01 75 0a 81 02 15 00 25 00 75 06 95 01 81 03
05 01 09 39 15 01 25 08 75 04 95 01 81 42
75 04 95 01 15 00 25 00 81 03
05 09 19 01 29 0f 15 00 25 01 75 01 95 0f 81 02
15 00 25 00 75 01 95 01 81 03
05 0c 0a b2 00 15 00 25 01 95 01 75 01 81 02
15 00 25 00 75 07 95 01 81 03
05 0c 0a 81 00 15 00 25 0f 75 04 95 01 81 02
15 00 25 00 75 04 95 01 81 03
05 09 19 15 29 18 15 00 25 01 75 01 95 04 81 02
15 00 25 00 75 04 95 01 81 03
05 0c 0a 85 00 15 00 26 ff 00 75 08 95 01 81 02
15 00 25 00 75 08 95 13 81 03
""")

# Report 1 for Xbox One S (045e:02fd, fw 4.8+), 16 data bytes (17 with report ID
# 0x01; 18 on the wire with HIDP header 0xa1 0x01). Matches the genuine Microsoft
# 045e:02fd fw 4.8+ Report 1 layout (Physical stick collections, Brake/Accelerator
# triggers, Hat with physical range/units, sparse Buttons 1-15, Consumer AC Back).
REPORT1_ONE_S = bytes.fromhex("""
05 01 09 05 a1 01 85 01
09 01 a1 00 09 30 09 31 15 00 27 ff ff 00 00 95 02 75 10 81 02 c0
09 01 a1 00 09 32 09 35 15 00 27 ff ff 00 00 95 02 75 10 81 02 c0
05 02 09 c5 15 00 26 ff 03 95 01 75 0a 81 02 15 00 25 00 75 06 95 01 81 03
05 02 09 c4 15 00 26 ff 03 95 01 75 0a 81 02 15 00 25 00 75 06 95 01 81 03
05 01 09 39 15 01 25 08 35 00 46 3b 01 66 14 00 75 04 95 01 81 42
75 04 95 01 15 00 25 00 35 00 45 00 65 00 81 03
05 09 19 01 29 0f 15 00 25 01 75 01 95 0f 81 02
15 00 25 00 75 01 95 01 81 03
05 0c 0a 24 02 15 00 25 01 95 01 75 01 81 02
15 00 25 00 75 07 95 01 81 03
""")

PNP_PID_ELITE = bytes.fromhex("0b05")
PNP_PID_ONE_S = bytes.fromhex("02fd")


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def atomic_write_bytes(path: Path, data: bytes, *, mode: int = 0o644) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    fd, tmp_name = tempfile.mkstemp(prefix=f".{path.name}.", dir=path.parent)
    tmp_path = Path(tmp_name)
    try:
        os.chmod(tmp_path, mode)
        with os.fdopen(fd, "wb") as f:
            f.write(data)
            f.flush()
            os.fsync(f.fileno())
        os.replace(tmp_path, path)
    except Exception:
        try:
            tmp_path.unlink(missing_ok=True)
        except Exception:
            pass
        raise


def fetch_public_201(*, cache_path: Path | None = None) -> bytes:
    """Download stock public v2.01 (type 97) .dat directly from 8BitDo's official API."""
    if cache_path is not None and cache_path.is_file():
        cached = cache_path.read_bytes()
        if sha256(cached) == STOCK_DAT_SHA256:
            return cached

    ua = "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36"
    sel_req = urllib.request.Request(
        "https://support.8bitdo.com/restapi/link/v1/client/firmware/select",
        data=json.dumps({"firmware_type": 97, "beta": 0}).encode("utf-8"),
        headers={"Content-Type": "application/json", "User-Agent": ua},
    )
    with urllib.request.urlopen(sel_req, timeout=20) as resp:
        info = json.loads(resp.read().decode("utf-8"))
    items = info.get("data") or info.get("list") or []
    if not items:
        raise RuntimeError(f"Unexpected 8BitDo API response: {info}")

    chosen = None
    for item in items:
        ver_s = str(item.get("file_version") or item.get("version") or "").lstrip("vV")
        if ver_s == "2.01":
            chosen = item
            break
    if chosen is None:
        available = [str(i.get("file_version") or i.get("version") or "?") for i in items]
        raise RuntimeError(
            f"Pinned stock v2.01 not found in 8BitDo API (available: {available}). "
            "Provide a local stock v2.01 .dat via --base."
        )

    url = chosen.get("fileURL") or chosen.get("filePathName") or chosen.get("url")
    if not url:
        raise RuntimeError(f"No download URL in 8BitDo API item: {chosen}")
    if not url.startswith("http"):
        url = "https://support.8bitdo.com" + ("" if url.startswith("/") else "/") + url
    print(f"Fetching stock public firmware v2.01 from {url}...")
    dl_req = urllib.request.Request(url, headers={"User-Agent": ua})
    with urllib.request.urlopen(dl_req, timeout=30) as resp:
        raw = resp.read()
    actual = sha256(raw)
    if actual != STOCK_DAT_SHA256:
        raise ValueError(
            f"Downloaded .dat SHA-256 mismatch: {actual} != {STOCK_DAT_SHA256}\n"
            "  If 8BitDo updated their download archive, pass a local stock v2.01 .dat via --base."
        )
    validate_stock_dat(raw)
    if cache_path is not None:
        atomic_write_bytes(cache_path, raw)
    return raw


def validate_stock_dat(raw: bytes) -> bytes:
    """Validate a stock type 97 v2.01 .dat and return its plaintext application."""
    if sha256(raw) != STOCK_DAT_SHA256:
        raise ValueError(
            f"Stock .dat SHA-256 mismatch: {sha256(raw)} != {STOCK_DAT_SHA256}"
        )
    app = rp.extract_app(raw)
    if len(app) != STOCK_APP_LEN or sha256(app) != STOCK_APP_SHA256:
        raise ValueError(
            f"Stock app mismatch: len={len(app):#x}, sha256={sha256(app)}"
        )
    return app


def load_stock_dat(path: Path) -> bytes:
    if not path.is_file():
        raise ValueError(f"not a regular file: {path}")
    raw = path.read_bytes()
    validate_stock_dat(raw)
    return raw


REPORT2_STOCK_HDR = bytes.fromhex("05 01 09 80 85 02 a1 00 09 85")
REPORT2_AC_HOME_HDR = bytes.fromhex("05 0c 09 01 85 02 a1 00 0a 23 02")


def build_sdp(
    stock_blob: bytes,
    report1: bytes = REPORT1,
    pnp_pid: bytes = PNP_PID_ELITE,
    report2_ac_home: bool = False,
) -> bytes:
    """Rewrite mode-3 SDP HID Report 1 descriptor, fix nested lengths, set PnP PID."""
    if len(pnp_pid) != 2:
        raise ValueError(f"PnP PID must be 2 bytes, got {len(pnp_pid)}")
    blob = bytearray(stock_blob)
    desc = bytes(blob[DESC_OFF:DESC_OFF + DESC_LEN])
    if (not desc.startswith(bytes.fromhex("05010905a1018501"))
            or blob[DESC_OFF - 3:DESC_OFF] != bytes.fromhex("260132")):
        raise ValueError("mode 3 HID descriptor not found in stock SDP blob")
    tail = desc[-DESC_TAIL:]
    if not (tail.startswith(REPORT2_STOCK_HDR) and tail.endswith(b"\xc0")):
        raise ValueError("unexpected mode 3 HID descriptor tail")
    if report2_ac_home:
        tail = REPORT2_AC_HOME_HDR + tail[len(REPORT2_STOCK_HDR):]
    new_desc = report1 + tail
    if len(new_desc) in (306, 307):
        raise ValueError("descriptor length would trigger xpadneo's legacy heuristic")
    delta = len(new_desc) - DESC_LEN
    expect = (0x237, 0x13A, 0x137, 0x132)
    for off, old in zip(SDP_LEN_FIELDS, expect):
        tag = 0x26 if off == DESC_OFF - 3 else 0x36
        if blob[off] != tag or int.from_bytes(blob[off + 1:off + 3], "big") != old:
            raise ValueError(f"SDP length field at blob+{off:#x} unexpected")
        blob[off + 1:off + 3] = (old + delta).to_bytes(2, "big")
    blob[DESC_OFF:DESC_OFF + DESC_LEN] = new_desc
    p = PNP_OFF + delta
    if blob[p:p + 6] != bytes.fromhex("0902020902e0"):
        raise ValueError("SDP PnP product ID not found")
    blob[p + 4:p + 6] = pnp_pid
    return bytes(blob)


def _walk_sdp_elem(buf: bytes, pos: int) -> int:
    """Validate one SDP data element starting at pos and return its end offset."""
    if pos >= len(buf):
        raise ValueError(f"SDP element truncated at {pos:#x}")
    hdr = buf[pos]
    typ, sz_code = hdr >> 3, hdr & 7
    pos += 1
    if sz_code <= 4:
        n = 1 << sz_code
    elif sz_code == 5:
        n = buf[pos]
        pos += 1
    elif sz_code == 6:
        n = int.from_bytes(buf[pos:pos + 2], "big")
        pos += 2
    elif sz_code == 7:
        n = int.from_bytes(buf[pos:pos + 4], "big")
        pos += 4
    else:
        raise ValueError(f"invalid SDP size code {sz_code}")
    end = pos + n
    if end > len(buf):
        raise ValueError(f"SDP element overrun ({end:#x} > {len(buf):#x})")
    if typ == 6:  # Data Element Sequence
        p = pos
        while p < end:
            p = _walk_sdp_elem(buf, p)
        if p != end:
            raise ValueError(f"SDP sequence misaligned ({p:#x} != {end:#x})")
    return end


def build_mode1_sdp(
    stock_blob: bytes,
    rdesc: bytes = RDESC_34B_BT,
    pnp_pid: bytes = PNP_PID_DINPUT,
) -> bytes:
    """Rewrite mode-1 SDP HID descriptor (fixing stock's 9-byte length bug) and PnP PID."""
    if len(stock_blob) != MODE1_SDP_LEN:
        raise ValueError(f"mode 1 SDP blob length {len(stock_blob):#x} != {MODE1_SDP_LEN:#x}")
    if len(rdesc) != MODE1_DESC_LEN:
        raise ValueError(f"mode 1 HID descriptor length {len(rdesc)} != {MODE1_DESC_LEN}")
    if len(pnp_pid) != 2:
        raise ValueError(f"PnP PID must be 2 bytes, got {len(pnp_pid)}")
    blob = bytearray(stock_blob)
    # Stock mode-1 SDP has a 9-byte overrun bug (35 83 35 81 08 22 25 7d instead of
    # 35 7a 35 78 08 22 25 74 for the 116-byte HID descriptor at +0xd8..+0x14b).
    if bytes(blob[0xD0:0xD8]) != bytes.fromhex("358335810822257d"):
        raise ValueError("unexpected mode 1 SDP HIDDescriptorList header")
    if bytes(blob[MODE1_DESC_OFF:MODE1_DESC_OFF + 8]) != bytes.fromhex("05010905a1018503"):
        raise ValueError("mode 1 HID descriptor not found in stock SDP blob")
    if bytes(blob[MODE1_PNP_OFF:MODE1_PNP_OFF + 6]) != bytes.fromhex("09020209600f"):
        raise ValueError("mode 1 SDP PnP product ID not found")

    blob[0xD0:0xD8] = bytes.fromhex("357a357808222574")
    blob[MODE1_DESC_OFF:MODE1_DESC_OFF + MODE1_DESC_LEN] = rdesc
    blob[MODE1_PNP_OFF + 4:MODE1_PNP_OFF + 6] = pnp_pid

    # Strict SDP structure check: both HID and PnP records must parse cleanly to exact ends.
    out = bytes(blob)
    if _walk_sdp_elem(out, 0x0D) != 0x17E:
        raise ValueError("mode 1 HID SDP record did not terminate at 0x17e")
    if _walk_sdp_elem(out, 0x18B) != MODE1_SDP_LEN:
        raise ValueError("mode 1 PnP SDP record did not terminate at end of blob")
    return out


def patch_dinput_sdp_meta(cave: bytearray, meta_off: int, dinput_sdp_addr: int) -> None:
    """Write the runtime cave address of the mode-1 SDP blob into dinput_sdp_meta[0]."""
    if meta_off < 0 or meta_off + 8 > len(cave):
        raise ValueError(f"dinput_sdp_meta offset {meta_off:#x} out of cave bounds")
    if bytes(cave[meta_off:meta_off + 8]) != DINPUT_SDP_META_PLACEHOLDER:
        raise ValueError(
            f"unexpected dinput_sdp_meta placeholder at cave+{meta_off:#x}: "
            f"{bytes(cave[meta_off:meta_off + 8]).hex()}"
        )
    cave[meta_off:meta_off + 4] = struct.pack("<I", dinput_sdp_addr)


def apply_patch_bytes(
    app: bytearray,
    addr: int,
    new: bytes,
    what: str,
    *,
    expected_len: int | None = None,
    old: bytes | None = None,
) -> None:
    if not new:
        raise ValueError(f"{what} @ {addr:#010x}: empty patch payload")
    if expected_len is not None and len(new) != expected_len:
        raise ValueError(
            f"{what} @ {addr:#010x}: payload length {len(new)} != expected {expected_len}"
        )
    o = addr - BASE
    if o < 0 or o + len(new) > STOCK_APP_LEN:
        raise ValueError(
            f"{what} @ {addr:#010x}: range [{o:#x}, {o + len(new):#x}) outside stock app [0, {STOCK_APP_LEN:#x})"
        )
    if old is not None:
        if len(old) != len(new):
            raise ValueError(
                f"{what} @ {addr:#010x}: old_hex length {len(old)} != new_hex length {len(new)}"
            )
        if bytes(app[o:o + len(old)]) != old:
            raise ValueError(
                f"{what} @ {addr:#010x}: expected {old.hex(' ')}, "
                f"found {bytes(app[o:o + len(old)]).hex(' ')}"
            )
    app[o:o + len(new)] = new


def patch_options(patch_path: Path) -> dict[str, tuple[str, list[str]]]:
    """Return {option: (default, [choices])} declared by a patch file."""
    doc = json.loads(patch_path.read_text(encoding="utf-8"))
    return {
        name: (opt["default"], list(opt["choices"]))
        for name, opt in (doc.get("options") or {}).items()
    }


def apply_patch_file(
    stock_dat: bytes,
    patch_path: Path,
    options: dict[str, str] | None = None,
    dinput_pid: int = DEFAULT_DINPUT_PID,
) -> tuple[bytes, bytes]:
    """Apply a redistribution-safe u2bt-ctrl-yc3121-patch-v1 JSON file onto stock v2.01 .dat.

    dinput_pid replaces the D-Input product ID (wired and Bluetooth) after the image hash is checked.
    Returns (repacked_section1_dat, patched_plaintext_app).
    """
    if dinput_pid not in DINPUT_PIDS:
        raise ValueError(f"unsupported D-Input PID {dinput_pid:#06x}")
    stock_app = validate_stock_dat(stock_dat)
    doc = json.loads(patch_path.read_text(encoding="utf-8"))

    if doc.get("format") != PATCH_FORMAT:
        raise ValueError(f"unsupported patch format: {doc.get('format')!r}")
    if doc.get("base_dat_sha256") != STOCK_DAT_SHA256:
        raise ValueError("patch base_dat_sha256 does not match stock v2.01")
    if doc.get("base_app_sha256") != sha256(stock_app):
        raise ValueError("patch base_app_sha256 does not match stock v2.01 app")
    if doc.get("cave_addr") != CAVE:
        raise ValueError(f"unexpected cave_addr {doc.get('cave_addr')!r}")

    declared = doc.get("options") or {}
    requested = dict(options or {})
    for name in requested:
        if name not in declared:
            raise ValueError(f"patch file has no option {name!r}")

    active = doc
    for name, opt in declared.items():
        choice = requested.get(name, opt["default"])
        if choice not in opt["choices"]:
            raise ValueError(
                f"invalid --{name} choice {choice!r} "
                f"(valid: {', '.join(opt['choices'])})"
            )
        active = opt["choices"][choice]

    app = bytearray(stock_app)
    for entry in active["patches"]:
        addr = int(entry["addr"], 0) if isinstance(entry["addr"], str) else int(entry["addr"])
        new = bytes.fromhex(entry["new_hex"])
        expected_len = int(entry["len"]) if "len" in entry else len(new)
        old = bytes.fromhex(entry["old_hex"]) if "old_hex" in entry else None
        apply_patch_bytes(
            app, addr, new, entry.get("what", "patch"),
            expected_len=expected_len, old=old,
        )

    cave = bytearray.fromhex(active["cave_hex"])
    report1 = bytes.fromhex(active["report1_hex"])
    pnp_pid = bytes.fromhex(active.get("pnp_pid", PNP_PID_ELITE.hex()))
    report2_ac_home = bool(active.get("report2_ac_home", False))
    o = SDP_ADDR - BASE
    sdp = build_sdp(
        bytes(stock_app[o:o + SDP_LEN]),
        report1,
        pnp_pid=pnp_pid,
        report2_ac_home=report2_ac_home,
    )
    delta = len(sdp) - SDP_LEN
    cave_pad_len = -len(cave) % 4
    sdp_addr = CAVE + len(cave) + cave_pad_len
    sdp_padded = sdp + b"\xff" * (-len(sdp) % 4)

    if "dinput_sdp_meta_off" in active:
        dinput_rdesc = bytes.fromhex(active.get("dinput_rdesc_hex", RDESC_34B_BT.hex()))
        dinput_pnp = bytes.fromhex(active.get("dinput_pnp_pid", PNP_PID_DINPUT.hex()))
        m1_o = MODE1_SDP_ADDR - BASE
        dinput_sdp = build_mode1_sdp(
            bytes(stock_app[m1_o:m1_o + MODE1_SDP_LEN]),
            rdesc=dinput_rdesc,
            pnp_pid=dinput_pnp,
        )
        dinput_sdp_addr = sdp_addr + len(sdp_padded)
        patch_dinput_sdp_meta(cave, int(active["dinput_sdp_meta_off"]), dinput_sdp_addr)
        cave_full = bytes(cave) + b"\xff" * cave_pad_len + sdp_padded + dinput_sdp
    else:
        cave_full = bytes(cave) + b"\xff" * cave_pad_len + sdp

    apply_patch_bytes(
        app, SDP_PTR_LIT, struct.pack("<I", sdp_addr),
        "mode 3 SDP pointer -> cave copy",
        expected_len=4, old=struct.pack("<I", SDP_ADDR),
    )
    if not 0 <= 0xB0 + delta <= 0xFF:
        raise ValueError("SDP length change does not fit adds imm8")
    for a_ in SDP_LEN_ADDS:
        apply_patch_bytes(
            app, a_, bytes((0xB0 + delta, 0x31)),
            f"mode 3 SDP length {SDP_LEN:#x} -> {len(sdp):#x}",
            expected_len=2, old=bytes((0xB0, 0x31)),
        )

    app += cave_full
    app += b"\xff" * (-len(app) % rp.BLOCK_BYTES)
    if len(app) > rp.MAX_APP_LEN:
        raise ValueError(f"patched application too large ({len(app):#x} > {rp.MAX_APP_LEN:#x})")

    patched_app = bytes(app)
    if len(patched_app) != active.get("patched_app_len"):
        raise ValueError(
            f"patched app length {len(patched_app):#x} != expected {active.get('patched_app_len')!r}"
        )
    if sha256(patched_app) != active.get("patched_app_sha256"):
        raise ValueError(
            f"patched app SHA-256 mismatch: {sha256(patched_app)} != {active.get('patched_app_sha256')}"
        )

    if dinput_pid != DEFAULT_DINPUT_PID:
        if "dinput_sdp_meta_off" not in active:
            raise ValueError("patch file has no D-Input mode")
        out = bytearray(patched_app)
        for addr, order in ((USB_PID_DINPUT_ADDR, "little"),
                            (dinput_sdp_addr + MODE1_PNP_OFF + 4, "big")):
            off = addr - BASE
            if out[off:off + 2] != DEFAULT_DINPUT_PID.to_bytes(2, order):
                raise ValueError(f"D-Input PID not found at {addr:#010x}")
            out[off:off + 2] = dinput_pid.to_bytes(2, order)
        patched_app = bytes(out)

    out_dat = rp.build(stock_dat, patched_app)
    return out_dat, patched_app
