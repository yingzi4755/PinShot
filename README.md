<p align="center"><img src="docs/icon.png" width="88" alt="PinShot"></p>
<h1 align="center">PinShot</h1>
<p align="center">截图贴在窗口上方，随时对照。双击即可关闭。</p>
<p align="center"><a href="README.en.md">English</a> · <a href="https://github.com/yingzi4755/PinShot/releases/latest">下载最新版</a> · <a href="LICENSE">MIT</a></p>

把表格里要核对的几行钉在编辑器旁边，或从图片里提取一段文字。PinShot 使用 Windows 和 macOS 各自的系统接口，截图和识字都在本机完成。

![在示例库存表上框选、圈出数字，并将截图置顶](docs/demo.gif)

## 开始使用

| 平台 | 下载 | 默认截图快捷键 |
| --- | --- | --- |
| Windows 10 / 11，x64 | [Windows 压缩包](https://github.com/yingzi4755/PinShot/releases/latest/download/PinShot-Windows-x64.zip) | Ctrl + Alt + S |
| macOS 14 或更新版本，Apple 芯片 | [Mac 压缩包](https://github.com/yingzi4755/PinShot/releases/latest/download/PinShot-macOS-arm64.zip) | Control + Option + S |

- **Windows** 解压后打开 `PinShot.exe`。图标在任务栏右侧的系统托盘里，也可能在折叠菜单里。识字需要系统安装相应的中英文 OCR 组件。
- **Mac** 将解压后的 `PinShot.app` 放入「应用程序」再打开。图标在屏幕顶部菜单栏，Dock 里没有图标。首次截图需要允许屏幕录制，按系统提示重新打开应用。

两端都是中文界面。左键单击图标开始截图，右键可延时 3 秒、修改快捷键、设置登录时启动或退出。自动启动默认关闭。

Windows 程序未签名，Mac 程序使用本地临时签名，未经 Apple 公证。系统可能阻止运行。请遵守设备管理规定，也可按[构建说明](BUILD.md)从源码编译。发布页提供 SHA-256 校验值。

## Mac 已开启录屏权限，为什么还会提示？

**首次安装**请先把 PinShot 放到「应用程序」。第一次截图时，按 macOS 提示允许屏幕录制，然后退出并重新打开 PinShot。若已能截图，无需删除授权。

**升级或自行编译后**，即使开关仍亮着，系统也可能无法将旧授权与当前应用匹配。v2.4.0 使用临时签名，重新构建可能改变签名标识。如果重启应用后仍反复提示：

1. 右键点屏幕顶部的 PinShot 图标，选择「退出 PinShot」。
2. 打开「系统设置 → 隐私与安全性 → 屏幕与系统音频录制」（部分版本叫「屏幕录制」）。
3. 只选中 PinShot，点「−」移除旧条目，再点「＋」添加实际使用的 `PinShot.app`，打开开关。
4. 重新启动这份应用，按截图快捷键测试。若设备由组织管理且选项不可改，请联系管理员。

如果提示的是「无法验证开发者」，那属于应用启动检查，重新添加录屏权限无法解决。参阅 [Apple 的录屏权限说明](https://support.apple.com/guide/mac-help/control-access-screen-system-audio-recording-mchld6aa7d23/mac)。

## 框选后做什么？

松开鼠标，拖蓝色圆点微调边缘。可添加矩形、椭圆、箭头、马赛克、文字和手绘标记。文字按回车确认，再拖动调整位置。

| 操作 | Windows | Mac |
| --- | --- | --- |
| ✓ 复制图片，随后可粘贴 | Enter 或 Ctrl+C | Return 或 ⌘C |
| 图钉置顶，可拖动、双击关闭 | P | P |
| 识字，校对后复制全部或选中文字 | O | O |
| 保存，默认 PNG，可选 JPG | Ctrl+S | ⌘S |
| 撤销标注 | Ctrl+Z | ⌘Z |
| 取消 | Esc 或右键 | Esc 或右键 |

Windows 支持跨屏框选，Mac 截取鼠标所在屏幕。Windows 识字窗口可切换原始 OCR 结果或用英文模式重试。Mac 使用 Vision，直接显示可编辑文本。代码中的下划线、空格、全角标点及数字仍可能识别错误。

## 隐私和反馈

进入框选时，PinShot 会先在内存中捕获桌面画面。请在触发快捷键前关闭不允许截取的内容。取消会丢弃选区，无法撤销外部系统可能产生的审计记录。应用不会上传图片或维护截图历史。复制后，系统剪贴板历史或同步设置可能保留内容。

[报告问题](https://github.com/yingzi4755/PinShot/issues)时请提供系统版本、操作步骤和模拟数据。请勿上传真实工作截图或个人信息。上方 GIF 由 Mac 版绘图代码和虚构数据生成。
