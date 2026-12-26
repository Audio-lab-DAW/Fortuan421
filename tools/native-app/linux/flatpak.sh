#!/usr/bin/env bash
# Fortuan's .flatpak, one file that people download from the Releases page and open:
#   flatpak.sh <tree made by package.sh> <out file>
# Needs flatpak with Flathub added. This is not a Flathub entry: Flathub takes no packaging made with AI
# (docs.flathub.org, Requirements), so a person has to write and hand in that one.
set -euo pipefail
T=$(realpath "$1"); OUT=$(realpath -m "$2")
ID=com.fortuan.Fortuan; R=25.08
flatpak install --user -y --noninteractive flathub "org.freedesktop.Platform//$R" "org.freedesktop.Sdk//$R" > /dev/null
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
flatpak build-init "$W/app" $ID org.freedesktop.Sdk org.freedesktop.Platform $R
cp -a "$T"/usr/. "$W/app/files/"
mkdir -p "$W/app/files/extensions/Plugins"
# the sound card, MIDI and the graphics card are devices; songs, samples and ~/.vst3 are files of the user
flatpak build-finish "$W/app" --command=fortuan --share=ipc --share=network --socket=x11 --socket=pulseaudio --device=all \
  --filesystem=home --filesystem=/media --filesystem=/run/media --filesystem=/mnt --system-talk-name=org.freedesktop.RealtimeKit1 \
  --extension=org.freedesktop.LinuxAudio.Plugins=directory=extensions/Plugins --extension=org.freedesktop.LinuxAudio.Plugins=version=$R \
  --extension=org.freedesktop.LinuxAudio.Plugins=merge-dirs='vst3;clap' --extension=org.freedesktop.LinuxAudio.Plugins=subdirectories=true \
  --extension=org.freedesktop.LinuxAudio.Plugins=no-autodownload=true
flatpak build-export "$W/repo" "$W/app" stable
flatpak build-bundle --runtime-repo=https://dl.flathub.org/repo/flathub.flatpakrepo "$W/repo" "$OUT" $ID stable
ls -la "$OUT"
