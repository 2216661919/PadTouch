# PadTouch

[简体中文](README.zh-CN.md) · [Real-device demo](https://github.com/2216661919/PadTouch/releases/tag/v0.1.0) · [Measurements](docs/measurements.md) · [GPLv3](LICENSE)

**Read code, switch apps and type on a Linux desktop with just a touchscreen.** PadTouch started on a Xiaomi Pad 7 Ultra running Termux:X11. You can try the editor gestures on a regular GTK 3 desktop without changing your X server.

| Start here | What you get |
| --- | --- |
| [GTK 3 module](src/) | Pixel scrolling in compatible Scintilla views, inertia, tap to stop and soft keyboard hints. Start with `make demo`. |
| [Desktop preview](desktop/) | A Qt Quick launcher, task cards, split windows and a swipe area for Xfce in Termux. The current UI is in Chinese. |
| [Pad X11](x11/) | Matched server and Android client changes for Termux:X11 v1.03.02. Cursor changes wake the Android view on demand. Advanced source build for ARM64. |

On the test tablet, combined X11 CPU use on a still desktop fell from 10.86% to 1.12% of one core. Four-window upward swipes averaged 114.5 frames/s at **1680 × 1068**. The [test notes](docs/measurements.md) include the native-resolution tradeoff, frame-time distribution and limits of these measurements.

## Touch gestures

Scroll through code on a touchscreen without moving the caret. Flick to coast, tap to stop, then hold a word and drag to select. PadTouch adds these gestures to compatible GTK 3 apps on X11.

| Surface | What you can do |
| --- | --- |
| Geany and compatible Scintilla editors | Scroll vertically, pan across long unwrapped lines and hold for about 425 ms to select a word. The editor keeps control of the margin. |
| VTE terminals | Flick through scrollback. Tapping a terminal with input disabled does not request the keyboard. |
| GTK entries and text views | Ask the desktop to show a keyboard on tap. Move between editable fields without a hide request. Move to a button to request dismissal. |
| Standard GTK lists | Keep the built-in GTK scrolling behavior. |

## Try the demo

Use a running X11 desktop, GNU Make, pkg-config, a C compiler and GTK 3 development files with GDK X11 support. Use a directory without spaces or colons.

```sh
make demo
```

Tap the first field, the second field, the read-only field, the first field again and the **Leave the input fields** button. The counter should reach 5 with the sequence **show, show, hide, show, hide**. Try scrolling the list below. The demo displays requests through a temporary local socket and cleans it up on normal exit. A desktop integration is needed to operate an actual keyboard.

## Try a long file

With Geany installed you can open a separate read-only window at line 350 of a 1,300-line sample. The demo creates its own temporary configuration. Review the code first, as a GTK module runs inside the target process.

```sh
make demo-editor
```

Flick vertically and tap once to brake. Check the caret and selection. Hold a word and drag to extend the selection. Turn off line wrapping to pan horizontally. The gestures require touch events reaching GTK. A mouse click cannot verify touchscreen behavior.

Close the window normally to discard the sample and its temporary profile. Other launches keep their regular settings. `make clean` removes the build products.

## Development and scope

- `make test-core` runs the gesture algorithms with a C++17 compiler and the C toolchain. It needs no GTK or display. `make test` also builds the module and demo and checks local messages.
- `make check` runs all suites in sequence. It requires a live X11 desktop and the Geany and VTE development files. Test windows briefly take focus.
- [The GTK module](src/) separates event handling, scrolling, widget adapters and keyboard hints. [pad-motion.h](pad-motion.h) is a separate task-switching decision helper. See [usage examples](tests/motion.cpp). The host provides the desktop, animation and system gesture handling.
- Tested on one Android tablet running Termux:X11. Compatible GTK 3 Scintilla views move in pixels during vertical drags and coasting, then settle on a line. The module uses whole lines near the last page and on unknown widget layouts. Set `PADTOUCH_ROWS=1` before starting an editor to force whole-line scrolling. GTK 4, native Wayland, Electron and other devices remain unverified with this package.

## License

[GPL-3.0-only](LICENSE) · [Upstream and credits](NOTICE.md) · [Integration tests](TESTING.md)
