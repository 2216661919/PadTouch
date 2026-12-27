# Desktop preview · 触控桌面预览

Run inside **Termux** on an existing X11 desktop. The tested stack uses Xfce, a touch-capable X server in Direct touch mode, Qt 6 Quick with its XCB plugin, GTK 3, Clang, GNU Make, pkg-config, libX11, XComposite, XRender, XI and XTest. You need Qt's `moc`, matching QtGui development headers, the QtQuick and QtQuick.Window QML imports, and fonts covering Chinese. The UI is currently in Chinese.

在已有的 Termux/Xfce 图形会话里运行。需要能接收真实触摸事件的 X11、Qt 6 Quick 和 XCB、GTK 3、Clang、Make、pkg-config、X11 开发库及中文字体。先将 X11 输入模式设为 Direct touch。请在可信的测试会话中试用，避免同时运行两个桌面外壳。

From the repository root in Termux private storage, use a checkout path without spaces or colons. Set `DISPLAY` to the display already in use. Run these two commands in the same shell.

```sh
bash desktop/build.sh
bash desktop/preview.sh
```

- **应用** opens the launcher. **多任务** shows task cards. Swipe the dock horizontally to switch, or swipe up on its right side to open the overview. Tap a card to return to that app.
- **键盘** toggles the keyboard. Hold to switch between automatic hints and manual mode. Set `PAD_X11_CLIENT=io.padwork.x11` when starting this shell from a separate terminal on the custom X server. Stock Termux:X11 is the default.
- **切回 Xfce** exits the preview. Applications continue running. The preview uses `~/.local/share/padtouch-preview` for its local sockets and preferences. It leaves autostart, panel settings and the login shell alone.
- **安卓互传** appears only when `PADTOUCH_SHARE` names an existing absolute directory. It opens this folder in Thunar. The preview does not grant storage access, install a Git service or launch a cloud account.
- **应用** 打开程序列表。横滑底栏切换窗口，右下角上滑进入多任务。点卡片回到应用。长按键盘按钮切换自动和手动模式。点击「切回 Xfce」退出预览。可用环境变量 `PADTOUCH_SHARE` 指定已有的共享目录。
- The shell enumerates local desktop entries, captures window previews in memory and can raise, move or close windows. Only run it in a trusted X session. The GTK module runs in the host process. Compatible apps launched by this shell inherit `PADTOUCH_SOCKET`. See [the local protocol](../TESTING.md).
- 外壳读取本机应用入口，在内存中生成窗口预览，并能移动、激活或关闭窗口。它会为支持的桌面应用加载 GTK 触控模块。建议先用没有重要窗口的测试桌面。
- The Vulkan path reuses a Qt rendering device across the bar and overview. It requires a working driver. The repository includes no GPU driver. Use `QT_QUICK_BACKEND=software bash desktop/preview.sh` for diagnosis or `QSG_RHI_BACKEND=vulkan bash desktop/preview.sh` with a working Vulkan stack. Results vary by device.
- The public preview discovers installed apps and populates the dock from them. Narrow windows hide the clock and collapse shortcuts. The original tablet's proprietary applications, profiles, private launchers and files are outside the project.

The C++ launcher, input handling and QML views are built together using [build.sh](build.sh). [The motion helper](../pad-motion.h) is shared with the standalone C++ tests. The launcher loads the QML files from this folder at runtime. Keep the source tree available.
