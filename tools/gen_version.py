#!/usr/bin/env python3
"""Generate src/version.h and the Windows resource version block from VERSION.

Keeping one number in VERSION and deriving everything else means the About
screen, the exe metadata, the zip name and the release notes can never disagree.
"""
from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "src"


def read_version() -> str:
    raw = (ROOT / "VERSION").read_text(encoding="utf-8").strip()
    if not re.fullmatch(r"\d+\.\d+\.\d+", raw):
        sys.exit(f"VERSION must look like 1.2.3, got {raw!r}")
    return raw


def main() -> int:
    version = read_version()
    major, minor, patch = (int(p) for p in version.split("."))

    tmpl = (SRC / "version.h.tmpl").read_text(encoding="utf-8")
    header = (
        tmpl.replace("@VERSION@", version)
        .replace("@MAJOR@", str(major))
        .replace("@MINOR@", str(minor))
        .replace("@PATCH@", str(patch))
    )
    (SRC / "version.h").write_text(header, encoding="utf-8")

    # Windows VERSIONINFO resource. Rewrite only the numeric/dotted fields.
    rc = (SRC / "royal.rc").read_text(encoding="utf-8")
    rc = re.sub(r"FILEVERSION\s+\d+,\d+,\d+,\d+",
                f"FILEVERSION     {major},{minor},{patch},0", rc)
    rc = re.sub(r"PRODUCTVERSION\s+\d+,\d+,\d+,\d+",
                f"PRODUCTVERSION  {major},{minor},{patch},0", rc)
    rc = re.sub(r'VALUE "FileVersion",\s*"[^"]*"',
                f'VALUE "FileVersion",      "{version}.0"', rc)
    rc = re.sub(r'VALUE "ProductVersion",\s*"[^"]*"',
                f'VALUE "ProductVersion",   "{version}"', rc)
    (SRC / "royal.rc").write_text(rc, encoding="utf-8")

    print(f"version {version} -> src/version.h, src/royal.rc")
    return 0


if __name__ == "__main__":
    sys.exit(main())
