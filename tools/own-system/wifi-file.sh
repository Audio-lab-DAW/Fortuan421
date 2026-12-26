#!/bin/bash
# For the 2017 MacBook Pro's Wi-Fi: fetches the settings file of its card and puts it on your stick. The file belongs to
# Broadcom and may not be passed on, so it is not part of Fortuan; you fetch it for your own MacBook.
#   ./wifi-file.sh /Volumes/FORTUAN        (on a Mac, with the Fortuan stick plugged in)
set -euo pipefail
to=${1:?where is the stick? for example /Volumes/FORTUAN}
[ -d "$to/fortuan" ] || { echo "$to is not the start part of a Fortuan stick"; exit 1; }
. "$(cd "$(dirname "$0")" && pwd)/versions.env"
t=$(mktemp); trap 'rm -f "$t"' EXIT
curl -fsSL "$WIFI_URL" -o "$t"
sum=$( (shasum -a 256 "$t" 2>/dev/null || sha256sum "$t") | cut -d' ' -f1)
[ "$sum" = "$WIFI_SHA" ] || { echo "This is not the file we know. Nothing was changed."; exit 1; }
cp "$t" "$to/fortuan/brcmfmac43602-pcie.txt"
echo "Done. Wi-Fi is ready the next time the MacBook starts from this stick."
