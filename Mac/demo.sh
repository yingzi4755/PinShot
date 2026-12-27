#!/bin/sh
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
swiftc -swift-version 5 -target arm64-apple-macos14.0 -D DEMO main.swift Canvas.swift Demo.swift -o "$tmp/render"
"$tmp/render" "$tmp"
ffmpeg -loglevel error -y -framerate 10 -i "$tmp/%03d.png" -filter_complex 'split[a][b];[a]palettegen[p];[b][p]paletteuse=dither=bayer:bayer_scale=4' -loop 0 ../docs/demo.gif
