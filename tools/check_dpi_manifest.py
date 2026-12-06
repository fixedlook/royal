#!/usr/bin/env python3
"""Fail if the built exe does not declare DPI awareness in its manifest.

Why this exists: the app set DPI awareness from code and looked correct, but the
exe carried no RT_MANIFEST at all, so the OS was free to treat the process as
DPI-unaware and stretch a 96-DPI surface to the real display -- the reported
"blurry, especially small text, thin borders and icons", and only above 100%.

Two traps this pins down:
  * a manifest must be resource type 24 and ID 1; under any other number the
    loader ignores it. Writing `RT_MANIFEST` in a .rc compiles to a NAMED type,
    which is also ignored -- it must be `1 24 "file"`.
  * version-specific entry points must not be static imports, or the loader
    aborts before main() on older Windows and no DPI code ever runs.
"""
import re
import struct
import sys


def resource_types(data):
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    opt = pe + 24
    magic = struct.unpack_from("<H", data, opt)[0]
    dd = opt + (112 if magic == 0x20B else 96)
    rsrc_rva, rsrc_sz = struct.unpack_from("<II", data, dd + 2 * 8)
    nsec = struct.unpack_from("<H", data, pe + 6)[0]
    sh = opt + struct.unpack_from("<H", data, pe + 20)[0]
    soff = None
    for i in range(nsec):
        o = sh + 40 * i
        name = data[o:o + 8].rstrip(b"\0").decode(errors="replace")
        _vs, va, _rs, rp = struct.unpack_from("<IIII", data, o + 8)
        if name == ".rsrc":
            soff = rp - va
    if soff is None or not rsrc_sz:
        return None, None, None
    base = rsrc_rva + soff
    nname, nid = struct.unpack_from("<HH", data, base + 12)
    types, named = [], []
    for i in range(nname + nid):
        o = base + 16 + 8 * i
        nm, off = struct.unpack_from("<II", data, o)
        if nm & 0x80000000:
            so = base + (nm & 0x7FFFFFFF)
            ln = struct.unpack_from("<H", data, so)[0]
            named.append(data[so + 2:so + 2 + ln * 2].decode("utf-16le"))
        else:
            types.append((nm, base + (off & 0x7FFFFFFF)))
    return types, named, soff


def manifest_xml(data, types, soff):
    for nm, sub in types:
        if nm != 24:
            continue
        _sn, si = struct.unpack_from("<HH", data, sub + 12)
        _n2, off2 = struct.unpack_from("<II", data, sub + 16)
        leaf = sub + (off2 & 0x7FFFFFFF)
        drva, dsz = struct.unpack_from("<II", data, leaf)
        return data[drva + soff:drva + soff + dsz]
    return None


def static_imports(data):
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    opt = pe + 24
    magic = struct.unpack_from("<H", data, opt)[0]
    dd = opt + (112 if magic == 0x20B else 96)
    imp_rva, _ = struct.unpack_from("<II", data, dd + 1 * 8)
    nsec = struct.unpack_from("<H", data, pe + 6)[0]
    sh = opt + struct.unpack_from("<H", data, pe + 20)[0]
    secs = []
    for i in range(nsec):
        o = sh + 40 * i
        nm = data[o:o + 8].rstrip(b"\0").decode(errors="replace")
        vs, va, rs, rp = struct.unpack_from("<IIII", data, o + 8)
        secs.append((va, max(vs, rs), rp))

    def r2o(rva):
        for va, vs, rp in secs:
            if va <= rva < va + vs:
                return rp + (rva - va)
        return None

    names, o = [], r2o(imp_rva)
    if o is None:
        return names
    while True:
        ent = data[o:o + 20]
        if len(ent) < 20 or ent == b"\0" * 20:
            break
        oft, _ts, _fc, nm, _ft = struct.unpack("<IIIII", ent)
        if r2o(nm) is None:
            break
        if oft:
            t = r2o(oft)
            while True:
                f = struct.unpack_from("<Q", data, t)[0]
                if f == 0:
                    break
                if not (f & (1 << 63)):
                    fo = r2o(f + 2)
                    names.append(data[fo:data.find(b"\0", fo)].decode())
                t += 8
        o += 20
    return names


def main() -> int:
    path = sys.argv[1] if len(sys.argv) > 1 else "build/Royal.exe"
    try:
        data = open(path, "rb").read()
    except OSError:
        print(f"{path} not built; run ./build.sh first", file=sys.stderr)
        return 2
    ok = True
    types, named, soff = resource_types(data)
    if types is None:
        print("exe has no .rsrc section                      FAIL")
        return 1

    xml = manifest_xml(data, types, soff)
    present = xml is not None
    print(f"{'exe carries a numeric RT_MANIFEST (type 24)':<52} "
          f"{'ok' if present else 'FAIL'}")
    ok &= present
    if named:
        print(f"{'no named resource types shadowing 24':<52} "
              f"{'ok' if 'RT_MANIFEST' not in named else 'FAIL'}")
        ok &= "RT_MANIFEST" not in named
    if present:
        # PARSE the manifest, do not grep it.
        #
        # A byte-presence check passed a manifest containing a double hyphen
        # inside an XML comment. XML forbids that, the SxS loader rejects the
        # whole manifest, and the exe then refuses to start with "side-by-side
        # configuration is incorrect" -- the guard certified an app that could
        # not launch at all. Only a real parse catches that class of error.
        import xml.etree.ElementTree as ET
        parsed = None
        try:
            parsed = ET.fromstring(xml.decode("utf-8"))
            print(f"{'manifest is well-formed XML (SxS parses it)':<52} ok")
        except Exception as exc:
            print(f"{'manifest is well-formed XML (SxS parses it)':<52} FAIL")
            print(f"    {exc}")
            ok = False
        declared = b"PerMonitorV2" in xml or b"true/pm" in xml
        print(f"{'manifest declares per-monitor DPI awareness':<52} "
              f"{'ok' if declared else 'FAIL'}")
        ok &= declared
        # Comments must not contain "--": ElementTree rejects it, but be explicit
        # so the failure message names the actual cause.
        import re as _re
        bad_comment = False
        for m in _re.finditer(r"<!--(.*?)-->", xml.decode("utf-8", "replace"), _re.S):
            if "--" in m.group(1):
                bad_comment = True
        print(f"{'no illegal double hyphen inside comments':<52} "
              f"{'ok' if not bad_comment else 'FAIL'}")
        ok &= not bad_comment

    risky = {
        "GetDpiForWindow": "Windows 10 1607",
        "SetProcessDpiAwarenessContext": "Windows 10 1703",
        "AdjustWindowRectExForDpi": "Windows 10 1703",
        "GetDpiForSystem": "Windows 10 1607",
        "DwmSetWindowAttribute": "Windows 10 1809",
    }
    imports = static_imports(data)
    bad = [f for f in risky if f in imports]
    print(f"{'no version-specific DPI calls in import table':<52} "
          f"{'ok' if not bad else 'FAIL ' + ','.join(bad)}")
    ok &= not bad

    print("\ndpi manifest ok" if ok else "\nDPI MANIFEST FAILURES")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
