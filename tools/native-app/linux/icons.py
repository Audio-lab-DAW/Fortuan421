#!/usr/bin/env python3
"""The app icon's pictures for Linux, taken out of native/app/res/icon/icon.ico (made by ../make_icon.py):
  icons.py <share folder>   writes icons/hicolor/<n>x<n>/apps/com.fortuan.Fortuan.png"""
import pathlib, struct, sys

ico = (pathlib.Path(__file__).resolve().parents[3] / "native/app/res/icon/icon.ico").read_bytes()
for i in range(struct.unpack_from("<H", ico, 4)[0]):
    side, _, _, _, _, _, size, at = struct.unpack_from("<BBBBHHII", ico, 6 + 16 * i)
    side = side or 256
    if side not in (16, 24, 32, 48, 64, 128, 256):  # the sizes the hicolor theme has
        continue
    png = ico[at:at + size]
    if png[:4] != b"\x89PNG":
        sys.exit(f"icon.ico: the {side} px picture is not a PNG")
    out = pathlib.Path(sys.argv[1]) / f"icons/hicolor/{side}x{side}/apps/com.fortuan.Fortuan.png"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(png)
