#!/bin/sh
set -eu
cd "$(dirname "$0")"
python icon_resource.py
trap 'rm -f icon.res' EXIT
python -m ziglang cc -target x86_64-windows-gnu -Os -Wall -Wextra -Wl,--subsystem,windows PinShot.c icon.res -o PinShot.exe -lgdiplus -ladvapi32 -lshell32 -lcomctl32 -luser32 -lgdi32 -lmsimg32 -lcomdlg32 -lapi-ms-win-core-winrt-l1-1-0 -lapi-ms-win-core-winrt-string-l1-1-0 -s
