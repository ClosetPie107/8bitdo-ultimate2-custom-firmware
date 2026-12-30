#!/usr/bin/env python3
"""Download one pinned stock firmware version from 8BitDo (shared by the U2BT flashers).

8BitDo usually lists only the newest version, so a pinned version can disappear at any time.
"""

from __future__ import annotations

import hashlib
import json
import urllib.error
import urllib.request

API = "https://support.8bitdo.com/restapi/link/v1/client/firmware/select"
REPO = "https://github.com/ClosetPie107/8bitdo-ultimate2-custom-firmware"
USER_AGENT = (
    "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) "
    "Chrome/131.0.0.0 Safari/537.36"
)


class FirmwareUnavailable(RuntimeError):
    """The pinned stock firmware cannot be downloaded; the message is meant for the user."""


def _get(url: str, body: dict | None = None) -> bytes:
    headers = {"User-Agent": USER_AGENT}
    data = None
    if body is not None:
        headers["Content-Type"] = "application/json"
        data = json.dumps(body).encode()
    with urllib.request.urlopen(
        urllib.request.Request(url, data=data, headers=headers), timeout=30
    ) as resp:
        return resp.read()


def fetch_stock(firmware_type: int, version: str, url: str, dat_sha256: str) -> bytes:
    """Return the stock .dat with this SHA-256: from the pinned URL, else from where the API has it now."""
    print(f"Downloading stock firmware v{version} from 8BitDo...")
    try:
        try:
            raw = _get(url)
            if hashlib.sha256(raw).hexdigest() == dat_sha256:
                return raw
        except urllib.error.HTTPError:
            pass  # moved or removed: ask the API

        info = json.loads(_get(API, {"firmware_type": firmware_type, "beta": 0}))
        listed = {item["file_version"]: item["fileURL"] for item in info["data"]}
        if version in listed:
            raw = _get(listed[version])
            if hashlib.sha256(raw).hexdigest() == dat_sha256:
                return raw
    except (OSError, ValueError, KeyError, TypeError) as exc:
        raise FirmwareUnavailable(
            f"Could not download stock v{version} from 8BitDo ({type(exc).__name__}: {exc}).\n"
            "Nothing was written to your device.\n"
            "  - Check your internet connection and try again later.\n"
            f"  - Or, if you have a copy of the stock v{version} .dat file, use --base <file>."
        ) from exc

    if version in listed:
        reason = f"8BitDo changed its v{version} file, so it is no longer the one this patch was made for."
    else:
        now = ", ".join(f"v{v}" for v in listed) or "nothing"
        reason = f"8BitDo no longer offers stock v{version} for download (available now: {now})."
    raise FirmwareUnavailable(
        f"{reason}\n"
        f"This patch only works with the original v{version}. Nothing was written to your device.\n"
        f"  - Check for a newer version of this tool: {REPO}\n"
        f"  - Or, if you have a copy of the stock v{version} .dat file, use --base <file>.\n"
        "  - Until the patch supports it, do not install newer firmware with 8BitDo's updater."
    )
