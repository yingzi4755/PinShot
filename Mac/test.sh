#!/bin/sh
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
swiftc -swift-version 5 -target arm64-apple-macos14.0 -D TESTING main.swift Canvas.swift Tests.swift -o "$tmp/test"
"$tmp/test"
