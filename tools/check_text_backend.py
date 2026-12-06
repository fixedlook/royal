#!/usr/bin/env python3
"""Verify the Windows text backend is DirectWrite, not stb_truetype.

The failure mode this guards is silent: if DirectWrite fails to initialise at
runtime, every font keeps `dw == NULL` and draw.c falls back to stb_truetype --
which has no TrueType hinting, so the text quietly goes soft again with no error
anywhere. Checking that the binary imports DWrite AND unimports nothing it needs
is the only static signal available from here.
"""
import struct
import sys


def imports(data):
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    opt = pe + 24
    magic = struct.unpack_from("<H", data, opt)[0]
    dd = opt + (112 if magic == 0x20B else 96)
    imp_rva, _ = struct.unpack_from("<II", data, dd + 8)
    nsec = struct.unpack_from("<H", data, pe + 6)[0]
    sh = opt + struct.unpack_from("<H", data, pe + 20)[0]
    secs = []
    for i in range(nsec):
        o = sh + 40 * i
        vs, va, rs, rp = struct.unpack_from("<IIII", data, o + 8)
        secs.append((va, max(vs, rs), rp))

    def r2o(rva):
        for va, vs, rp in secs:
            if va <= rva < va + vs:
                return rp + (rva - va)
        return None

    out = {}
    o = r2o(imp_rva)
    if o is None:
        return out
    while True:
        ent = data[o:o + 20]
        if len(ent) < 20 or ent == b"\0" * 20:
            break
        oft, _ts, _fc, nm, _ft = struct.unpack("<IIIII", ent)
        if r2o(nm) is None:
            break
        dll = data[r2o(nm):data.find(b"\0", r2o(nm))].decode()
        names = []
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
        out.setdefault(dll, []).extend(names)
        o += 20
    return out


def main() -> int:
    path = sys.argv[1] if len(sys.argv) > 1 else "build/Royal.exe"
    try:
        data = open(path, "rb").read()
    except OSError:
        print(f"{path} not built", file=sys.stderr)
        return 2
    imp = imports(data)
    dw = [d for d in imp if d.lower() == "dwrite.dll"]
    ok = bool(dw) and "DWriteCreateFactory" in imp[dw[0]]
    print(f"{'binary links DWriteCreateFactory':<52} {'ok' if ok else 'FAIL'}")
    # The fallback must stay compiled in: if DirectWrite is unavailable at
    # runtime the app still has to draw text.
    src = open("src/draw.c", encoding="utf-8").read()
    fb = "if (f->dw) return draw_textn_dw" in src
    print(f"{'stb fallback retained for runtime failure':<52} "
          f"{'ok' if fb else 'FAIL'}")
    ok &= fb
    print("\ntext backend ok" if ok else "\nTEXT BACKEND FAILURES")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
