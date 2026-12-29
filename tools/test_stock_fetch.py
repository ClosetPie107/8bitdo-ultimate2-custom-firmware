#!/usr/bin/env python3
"""Host tests for the stock firmware downloader (fake 8BitDo server, no network)."""

from __future__ import annotations

import hashlib
import json
import sys
import urllib.error
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import stock_fetch as uf  # noqa: E402

GOOD = b"stock 2.02"
SHA = hashlib.sha256(GOOD).hexdigest()


def fetch(files: dict[str, bytes], listed: dict[str, str], offline: bool = False) -> bytes | str:
    """Run fetch_stock against a fake server; return the file or the error message."""
    def fake_get(url: str, body: dict | None = None) -> bytes:
        if offline:
            raise urllib.error.URLError("no network")
        if url == uf.API:
            return json.dumps({"data": [{"file_version": v, "fileURL": u} for v, u in listed.items()]}).encode()
        if url not in files:
            raise urllib.error.HTTPError(url, 404, "Not Found", None, None)
        return files[url]

    uf._get = fake_get
    try:
        return uf.fetch_stock(97, "2.02", "pinned", SHA)
    except uf.FirmwareUnavailable as exc:
        return str(exc)


def main() -> None:
    # Pinned URL still works, even when the API only lists a newer version
    assert fetch({"pinned": GOOD}, {"2.03": "new"}) == GOOD
    # File moved: use the URL the API gives
    assert fetch({"moved": GOOD}, {"2.02": "moved"}) == GOOD
    assert fetch({"pinned": b"other", "moved": GOOD}, {"2.02": "moved"}) == GOOD

    # Replaced by a newer version
    msg = fetch({"new": b"stock 2.03"}, {"2.03": "new"})
    assert "no longer offers stock v2.02" in msg and "available now: v2.03" in msg
    assert uf.REPO in msg and "--base" in msg
    # Same version, different contents: never accepted
    msg = fetch({"pinned": b"other"}, {"2.02": "pinned"})
    assert "changed its v2.02 file" in msg
    # Nothing listed, file listed but missing, and no network
    assert "available now: nothing" in fetch({}, {})
    assert "Could not download stock v2.02" in fetch({}, {"2.02": "gone"})
    assert "Check your internet connection" in fetch({}, {}, offline=True)

    print("PASS: all stock firmware download tests passed.")


if __name__ == "__main__":
    main()
