#!/bin/sh
set -eu
cd "$(dirname "$0")"
out=${OUT:-../PinShot.app}
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT
mkdir -p "$out/Contents/MacOS" "$out/Contents/Resources" "$temp/PinShot.iconset"
swift icon.swift "$temp/PinShot.iconset"
iconutil -c icns "$temp/PinShot.iconset" -o "$out/Contents/Resources/PinShot.icns"
cp Info.plist "$out/Contents/"
swiftc -swift-version 5 -target arm64-apple-macos14.0 -O -file-prefix-map "$PWD"=. main.swift Canvas.swift -o "$out/Contents/MacOS/PinShot"
if [ -n "${SIGN_IDENTITY:-}" ]; then
    codesign --force --options runtime --timestamp --sign "$SIGN_IDENTITY" "$out"
else
    codesign --force --sign - "$out"
fi
codesign --verify --strict "$out"
