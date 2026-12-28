# Build and test / 构建与测试

Run from the repository root. The desktop apps do not require Python at runtime.

## macOS · Apple silicon

Install the Xcode Command Line Tools with a macOS 14 or later SDK. The build uses Swift 5 language mode, AppKit, ScreenCaptureKit and Vision. The app is signed locally.

```sh
sh Mac/test.sh
sh Mac/build.sh
open PinShot.app
```

The tests create a synthetic image, run local OCR and check Retina crops, encoders, annotations and pointer interactions. They do not request screen access. To regenerate the demo using FFmpeg, run `sh Mac/demo.sh`.

### Signing across upgrades

The default build uses an ad hoc signature. To avoid replacing a working copy during testing, set `OUT` to an absolute path ending in `.app`. For distribution, use a consistent Developer ID Application identity and keep the bundle identifier stable. The build script accepts `SIGN_IDENTITY` and fails if signing fails. Notarization remains a separate release step.

```sh
SIGN_IDENTITY="Developer ID Application: Your Name (TEAMID)" sh Mac/build.sh
```

The first transition from an ad hoc build may require granting screen recording access again. See [Apple’s explanation of signing identity and permissions](https://developer.apple.com/forums/thread/739988).

## Windows · x64

The following commands cross-compile on macOS with Python 3.13 and Zig 0.13.0. The icon packer uses the Python standard library. The C test exercises layout and contrast using synthetic pixels.

```sh
python3 -m venv .venv
. .venv/bin/activate
python -m pip install ziglang==0.13.0
cc -std=c11 -Wall -Wextra PinShot/test_layout.c -lm -o .venv/test_layout
.venv/test_layout
sh PinShot/build.sh
```

Copy `PinShot/PinShot.exe` to an authorized Windows machine to run it. The executable uses Win32, GDI+ and Windows Runtime OCR.

## Manual checks / 手动验证

1. Start with a blank editor and type `中文测试 #2026 A_B_123` followed by `SELECT item_id FROM demo_table WHERE id >= 10;`.
2. Capture via the icon and shortcut. Resize, annotate, undo and copy. Paste into an image-capable editor and verify that no toolbar is visible.
3. Pin two selections. Move each and double-click to dismiss it. Check that a normal single click leaves it open.
4. Check OCR with light and dark backgrounds. Compare punctuation and spacing before copying.
5. Export a PNG and a JPG. Test cancellation and overwrite prompts. Quit from the icon menu and check that the shortcut is released.
