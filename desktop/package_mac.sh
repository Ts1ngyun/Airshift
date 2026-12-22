#!/bin/bash
# Apple Silicon local build. Supply the official Electron 45.7.0 archive.
set -eu
archive="$1"
out="$2"
test "$(shasum -a 256 "$archive" | cut -d' ' -f1)" = 6ccded869a1211225ae94258a0988429fe02aedbdafd979e09fb91c9445a01b3
test ! -e "$out"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
ditto -x -k "$archive" "$tmp"
base="$tmp/Electron.app/Contents"
res="$base/Resources"
rm "$res/default_app.asar"
mkdir -p "$res/app" "$res/licenses/assets/audio"
cp "$tmp/LICENSE" "$res/licenses/Electron.txt"
cp "$tmp/LICENSES.chromium.html" "$res/licenses/"
cp LICENSE NOTICE.md DISCLAIMER.md 数据与靶标.md 2.1.0-数据对照.md 2.1.2-资料合并.md 2.1.3-双端更新.md "$res/licenses/"
cp -R LICENSES "$res/licenses/"
cp assets/THREE-LICENSE.txt "$res/licenses/assets/"
cp assets/audio/README.md "$res/licenses/assets/audio/"
cp Airshift.html desktop/main.cjs desktop/mark.png "$res/app/"
version=$(node -p 'require("./package.json").version')
printf '{"name":"airshift","productName":"Airshift","version":"%s","main":"main.cjs","private":true}' "$version" > "$res/app/package.json"
plist="$base/Info.plist"
plutil -remove ElectronAsarIntegrity "$plist"
for field in CFBundleName CFBundleDisplayName; do plutil -replace "$field" -string Airshift "$plist"; done
for field in CFBundleVersion CFBundleShortVersionString; do plutil -replace "$field" -string "$version" "$plist"; done
plutil -replace CFBundleIdentifier -string app.airshift.desktop "$plist"
plutil -replace LSApplicationCategoryType -string public.app-category.games "$plist"
mkdir "$tmp/mark.iconset"
for size in 16 32 128 256 512; do
 sips -z "$size" "$size" desktop/mark.png --out "$tmp/mark.iconset/icon_${size}x$size.png" >/dev/null
 sips -z $((size*2)) $((size*2)) desktop/mark.png --out "$tmp/mark.iconset/icon_${size}x$size@2x.png" >/dev/null
done
iconutil -c icns "$tmp/mark.iconset" -o "$res/electron.icns"
codesign --force --deep --sign - "$tmp/Electron.app"
codesign --verify --deep --strict "$tmp/Electron.app"
mv "$tmp/Electron.app" "$out"
