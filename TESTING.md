# Integration and verification · 接入与验证

[English overview](README.md) · [中文说明](README.zh-CN.md)

## Build and test

Use GNU Make, a GNU C11 compiler and pkg-config. The standalone task-switching helper uses C++17. The module uses the GTK 3 and GDK X11 development packages. Geany and VTE development packages are needed only for their respective widget tests. The editor demo uses the Geany executable, a POSIX shell, awk and mktemp.

| Command | Scope | Needs a live X11 session |
| --- | --- | --- |
| `make test-core` | Task switching, drag state, velocity, braking and coasting | No |
| `make test` | Core, module build, demo build and local datagrams | No |
| `make test-ui` | GTK entries, text views, keyboard and focus transitions | Yes |
| `make test-editor` | Scintilla selection, panning, coasting, caret and read-only state | Yes, with `geany` from pkg-config |
| `make test-terminal` | VTE scrollback, input and nested scroll settings | Yes, with `vte-2.91` from pkg-config |
| `make check` | All of the above, with the three windows in sequence | Yes |

Run graphical tests on a desktop that gives the test windows focus. Wait until they close before using another window. Tests deliver events [inside the test process](https://docs.gtk.org/gtk3/func.main_do_event.html). The VTE fixture receives sample output without starting a shell. The checks stay active under `-DNDEBUG`. A fresh strict build can be run with the following commands.

```sh
make clean
G_DEBUG=fatal-warnings make -j2 check WARN='-Wall -Wextra -Werror'
```

For a touch check through the actual display server, try `make demo` and `make demo-editor`. See the [walkthrough](README.md). GTK must receive [touch events](https://docs.gtk.org/gtk3/method.GestureSingle.set_touch_only.html). [GTK kinetic scrolling](https://docs.gtk.org/gtk3/method.ScrolledWindow.set_kinetic_scrolling.html) still handles ordinary lists. Scintilla stores its native position in [whole lines](https://www.scintilla.org/ScintillaDoc.html#SCI_LINESCROLL) vertically and [pixels](https://www.scintilla.org/ScintillaDoc.html#SCI_SETXOFFSET) horizontally when unwrapped.

[The viewport adapter](src/viewport.c) checks for the known GTK 3 Scintilla child layout. During vertical scrolling it requests an extra line from the renderer and translates the drawing area by the remaining pixels. At rest the native layout handles clicks. `make test-editor` compares actual pixels including the bottom edge at two zoom levels, then checks cancellation, remapping and document bounds. Run `PADTOUCH_ROWS=1 make test-editor` separately to exercise the fallback without pixel assertions. The surface needs to remain unobscured during pixel checks.

像素滚动只在识别出的 GTK 3 Scintilla 视图上启用。测试会实际读取样例窗口，比较两种字号下的画面和底边，验证取消手势、窗口重新显示、文首与文末的行为。测试期间请保持样例可见。用 `PADTOUCH_ROWS=1 make test-editor` 单独测试按行滚动的退路。

## Embed the module

Set `GDK_BACKEND=x11` and set `GTK_MODULES` to the absolute path of `libpadtouch.so` for **one new process**. Do not stack module versions. A widget already handled by a previous copy stays with that copy. For Scintilla the process must export `scintilla_object_send_message` or `scintilla_send_message`. An unavailable API leaves the editor alone. The module has no hard link to Geany or VTE.

[GTK lifecycle](src/module.c), [pan physics](src/pan.c), [widget adapters](src/widgets.c) and [keyboard hints](src/hints.c) have separate ownership. The independent [task-switching helper](pad-motion.h) takes monotonic milliseconds and signed displacement in viewport units. Call `reset` on press, `sample` on each move and `velocity` at release. Pass that speed to `target`. The result is −1, 0 or 1. The host maps that to a destination and draws the animation. See [tests/motion.cpp](tests/motion.cpp) for reversal, cancellation and interrupted transitions.

### Optional keyboard hints

The default build sends no messages until `PADTOUCH_SOCKET` is set. Use the absolute path of an existing Unix datagram socket in a private directory (0700). The module checks the final path component, owner UID and mode. Use a socket with mode 0600. Set the variable before launching the process. Setting it to an empty string disables hints, including any `PADTOUCH_DEFAULT_SOCKET` supplied by a host at compile time. Scrolling and selection work without a receiver.

| Datagram, no trailing newline | Suggested host behavior |
| --- | --- |
| `ime` | Require a recent touch and the active app. Show only if hidden. |
| `blur` followed by a decimal X11 window ID | Verify that this is the active window for which the keyboard was shown automatically. Hide only if still appropriate. |

No input text or key codes are in the payload. Treat the messages as hints. They do not authenticate the sender. Reject malformed messages and stale window IDs. Ignore them in manual mode or when the desktop is inactive. Recheck the final focus after a change. Never toggle on every message.

## 中文速查

- 只测手势运行 `make test-core`。无图形界面的构建机可以用 `make test`。装好 Geany 和 VTE 开发文件后，在 X11 桌面运行 `make check`。测试只给自己的窗口发送事件，运行期间需让它们保持焦点。
- 普通应用按进程设置 `GDK_BACKEND=x11` 和 `GTK_MODULES`，后者指向模块的绝对路径。不要同时加载两版。代码编辑器需要向进程导出上面列出的 Scintilla 接口之一。任务切换判断独立于 GTK，动画由宿主绘制。
- 软键盘提示默认关闭。宿主在权限为 0700 的私有目录中建立本用户所有、权限为 0600 的 Unix 数据报套接字，启动应用前把绝对路径写入 `PADTOUCH_SOCKET`。显式设置为空可禁用。
- 只发送 `ime` 或 `blur` 加十进制窗口编号，不含文字、按键和换行符。消息本身不能证明发送者身份。宿主应核对前台窗口、最近触摸、键盘状态和手动模式。只收起由当前窗口自动唤起的键盘。

## Device check · 实机记录

A Xiaomi Pad 7 Ultra running Android 16 and Termux:X11 passed the six suites with Clang 21.1.8, GTK 3.24.52, Geany 2.1 and VTE 0.84.3. Separate Android-driven swipes in a read-only Geany sample preserved the caret and selection. This is a single-device check. Other systems and real finger feel need independent testing.

单台小米 Pad 7 Ultra 实测。另用安卓模拟触摸检查了只读 Geany 样例的连续滑动，光标和选区保持不变。自动测试无法代替真人手感评价，也不能保证其他设备的显示帧率。
