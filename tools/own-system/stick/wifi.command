#!/bin/bash
# On a Mac: double-click. Fetches the settings file of the 2017 MacBook Pro's Wi-Fi card onto this stick, where Fortuan
# finds it at the next start. The file belongs to Broadcom and may not be passed on, so it is not part of Fortuan.
cd "$(dirname "$0")" || exit 1
[ -d fortuan ] || { echo "This is not the start part of a Fortuan stick."; exit 1; }
t=$(mktemp); trap 'rm -f "$t"' EXIT
curl -fsSL "@URL@" -o "$t" || { echo "No connection. Nothing was changed."; exit 1; }
[ "$(shasum -a 256 "$t" | cut -d' ' -f1)" = "@SHA@" ] || { echo "This is not the file we know. Nothing was changed."; exit 1; }
cp "$t" fortuan/brcmfmac43602-pcie.txt
echo "Done. Wi-Fi is ready the next time the MacBook starts from this stick. You can close this window."
