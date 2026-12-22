#!/usr/bin/env python3
"""The app icon's files are usable: icon.icns has every size, no 'icp4'/'icp5' (PNG pictures of 16 and 32 px show as noise inside
a Mac .app) and icon.ico has the Windows sizes. With an .app folder: the bundle carries the same icon and names it in Info.plist.
Usage: check_icon.py [path/to/Fortuan Native.app]"""
import pathlib, plistlib, struct, sys

HERE = pathlib.Path(__file__).resolve().parents[2] / "native/app/res/icon"
PNG = b"\x89PNG\r\n\x1a\n"
WANT = {"is32": 0, "s8mk": 0, "il32": 0, "l8mk": 0, "ic11": 32, "ic12": 64, "ic07": 128, "ic13": 256, "ic08": 256, "ic14": 512, "ic09": 512, "ic10": 1024}

def icns(d):
    assert d[:4] == b"icns" and struct.unpack(">I", d[4:8])[0] == len(d), "not a whole .icns"
    seen, p = set(), 8
    while p < len(d):
        t, n = d[p:p + 4].decode(), struct.unpack(">I", d[p + 4:p + 8])[0]
        assert t not in ("icp4", "icp5"), t + " shows as noise in an .app; use is32 / il32"
        if WANT.get(t):
            b = d[p + 8:p + n]
            assert b[:8] == PNG and struct.unpack(">II", b[16:24]) == (WANT[t],) * 2, t + " has the wrong picture"
        seen.add(t)
        p += n
    assert set(WANT) <= seen, "missing " + ", ".join(sorted(set(WANT) - seen))

def ico(d):
    n = struct.unpack("<HHH", d[:6])[2]
    sizes = {d[6 + 16 * i] or 256 for i in range(n)}
    assert {16, 32, 48, 256} <= sizes, "icon.ico sizes: %s" % sorted(sizes)

icns((HERE / "icon.icns").read_bytes())
ico((HERE / "icon.ico").read_bytes())
if len(sys.argv) > 1:
    c = pathlib.Path(sys.argv[1]) / "Contents"
    name = plistlib.loads((c / "Info.plist").read_bytes())["CFBundleIconFile"]
    assert (c / "Resources" / name).read_bytes() == (HERE / "icon.icns").read_bytes(), "the bundle carries another icon"
print("app icon: ok")
