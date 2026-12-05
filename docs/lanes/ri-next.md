# Task RI (round icon): cheat sheet
Done (5 Dec 2026, one run):
- tools/icon-lab/ri/ri.py writes dock-icon.png (disc 868/1024), icon.ico (disc edge to edge, 16-256), picker fortuan round, previews; check.py checks.
- No Assets.car by default (build-mac-icon.sh; FORTUAN_GLASS_ICON=1 opt-in); package.json without CFBundleIconName/Assets.car; afterPack checks icns + no car.
- icon.icns and doc.* unchanged (RN). main.js unchanged: it sets dock-icon.png at run time when there is no Assets.car.
Open notes:
- Closed-app Dock and Finder stay a squircle (macOS 27 rule). A round closed icon would need setIcon:forFile on the .app (native code in main.js's lane).
- Workflow desktop.yml's mac-icon-proof job still expects CFBundleIconName=AppIcon (report-only, after release); update it if it matters.
- Disc size: DISC in ri.py, one number.
