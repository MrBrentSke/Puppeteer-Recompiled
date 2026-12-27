#!/bin/bash
# make_release.sh <version> <kit> <out dir>: the zip that players download
set -e
V=$1; KIT=$2; OUT=$3; R=$(cd "$(dirname "$0")/.." && pwd); T=$(mktemp -d); D=$T/Puppeteer-Recompiled; mkdir -p "$D"
"$R/launcher/bouw.sh" "$D/Puppeteer Launcher.exe"; cp -r "$KIT" "$D/kit"; cp "${SDL2:-/home/claude/wt/Puppeteer-PC/SDL2.dll}" "$D/"; cp "$R/windows/Puppeteer.ini" "$D/Puppeteer.default.ini"; cp "$R/recomplauncher.json" "$D/"
mkdir "$D/effects"; cp "$R"/effects/{make_effects.py,places.txt,pipelines.txt,version.txt} "$D/effects/"
sed 's/$/\r/' "$R/builder/README-player.txt" > "$D/README.txt"; sed 's/$/\r/' "$R/LICENSE" > "$D/LICENSE.txt"; cp "$R/THIRD_PARTY.md" "$D/"
python3 -I "$R/builder/check_names.py" "$D"
Z="$OUT/Puppeteer-Recompiled-$V-Windows-x64.zip"; rm -f "$Z"; (cd "$T" && zip -qr -9 "$Z" Puppeteer-Recompiled); ls -la "$Z"; sha256sum "$Z"; rm -rf "$T"
