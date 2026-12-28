<p align="center"><img src="docs/icon.png" width="88" alt="PinShot"></p>
<h1 align="center">PinShot</h1>
<p align="center">Keep a screenshot above your work. Double-click to dismiss it.</p>
<p align="center"><a href="README.md">中文</a> · <a href="https://github.com/yingzi4755/PinShot/releases/latest">Latest release</a> · <a href="LICENSE">MIT</a></p>

Pin a few spreadsheet rows over your editor, mark up an image, or copy text out of a screenshot. PinShot uses native Windows and macOS APIs for capture and on-device OCR.

![Selecting a sample inventory table, marking a value and pinning the result](docs/demo.gif)

## Get started

| Platform | Download | Default shortcut |
| --- | --- | --- |
| Windows 10 or 11, x64 | [Windows ZIP](https://github.com/yingzi4755/PinShot/releases/latest/download/PinShot-Windows-x64.zip) | Ctrl + Alt + S |
| macOS 14 or later, Apple silicon | [Mac ZIP](https://github.com/yingzi4755/PinShot/releases/latest/download/PinShot-macOS-arm64.zip) | Control + Option + S |

- **Windows** — Extract and open `PinShot.exe`. Look in the system tray, including hidden icons. Install the Windows OCR language components for Chinese or English as needed.
- **Mac** — Extract and move `PinShot.app` to Applications. Look for the viewfinder in the top menu bar. There is no Dock icon. Allow screen recording when prompted and reopen the app if required.

Both apps currently use Chinese labels. Click the icon to capture. Right-click for a three-second delay, shortcut settings, launch at login (off by default), or quit.

The Windows build is unsigned. The Mac build is ad hoc signed and has not been notarized. Your OS may block these binaries. Follow your device policy or [build from source](BUILD.md). Each release includes SHA-256 checksums.

## Mac keeps asking for screen recording access

**First install** — Move PinShot to Applications before opening it. Allow screen recording when macOS prompts you, then quit and reopen PinShot. If capture works, leave the permission alone.

**After an upgrade or rebuild** — v2.4.0 uses an ad hoc signature. A new build can have a different signing identity, so macOS may show an enabled switch for an older build. If quitting and reopening the app does not help:

1. Right-click the PinShot menu bar icon and choose 退出 PinShot (Quit).
2. Open System Settings → Privacy & Security → Screen & System Audio Recording (Screen Recording on some versions).
3. Select only PinShot, click **−**, then **+**. Choose the exact `PinShot.app` you use and enable its switch.
4. Relaunch that copy and try the capture shortcut. Contact your administrator if the setting is managed.

A developer verification warning at launch is a separate issue. Changing screen recording access will not resolve it. See [Apple’s screen recording guide](https://support.apple.com/guide/mac-help/control-access-screen-system-audio-recording-mchld6aa7d23/mac).

## After selecting a region

Drag a blue handle to adjust the crop. Add rectangles, ellipses, arrows, mosaic, text or freehand strokes. Press Return to finish a text label and drag it to reposition.

| Action | Windows | Mac |
| --- | --- | --- |
| Check mark — copy image | Enter or Ctrl+C | Return or ⌘C |
| Pin — drag to move, double-click to close | P | P |
| 识字 — extract editable text | O | O |
| Save as PNG (default) or JPG | Ctrl+S | ⌘S |
| Undo | Ctrl+Z | ⌘Z |
| Cancel | Esc or right-click | Esc or right-click |

Windows can select across displays. Mac captures the display under the pointer. In the OCR window, select text or press 复制全部 to copy all. Windows also offers raw output and an English retry. Mac uses Apple Vision in a single editor. Check underscores, whitespace, punctuation and numbers before using recognized code.

## Privacy and feedback

PinShot captures the desktop in memory before you select a region. Close restricted content first. Cancelling discards the selection and cannot undo external audit events. PinShot does not upload captures or keep a screenshot history. System clipboard history or sync may retain copied content.

[Report a bug](https://github.com/yingzi4755/PinShot/issues) with your OS version, steps and synthetic examples. Keep personal or work data out of reports. The GIF uses the Mac rendering code and fictional data.
