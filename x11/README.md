# Pad X11 · ARM64 developer build

The GTK module works with a regular X11 server. This optional experiment pairs a custom Android application with a Termux-side X server built from the same source. It does not replace Android or require a custom ROM.

触控模块可单独使用。此目录提供安卓显示客户端与 Termux 端 X 服务的配套改动。两端必须配套构建，单独安装 APK 不足以使用。请保留原版 Termux:X11 作为回退，切换会话前先保存工作。无需刷机。

## Changes

- [Adaptive clock](native/patch.py) rearms Choreographer through the Android looper on damage, cursor work and pending Present events. The display clock remains active briefly after a change. Idle intervals advance the Present counter without replaying stale frames.
- [Cursor notification](native/cursor.py) extends the wire event enum. The server checks shared cursor geometry on redraw. A JNI notification reaches [the Android view](patch-java.py) when that geometry changes. The view also resynchronizes on focus, visibility and viewport updates. This replaces a continuous per-vsync cursor placement loop.
- [Native entry point](native/bridge.c) loads the system graphics libraries and handles disconnected clients. [The link adjustments](native/termux-link.py) target the tested Android ARM64 environment. These changes depend on upstream internals.
- The separate application ID is `io.padwork.x11`. Initial settings are scaled 190%, direct touch and a hidden extra key bar until the IME is shown. The Android keyboard stays on Android. This repo supplies no speech recognition service.

## 1 · Native pair on the tablet

Start in the repository root under Termux private storage. Install Git, a C/C++ toolchain with Clang, LLVM utilities, CMake, Ninja, Python 3, Bison, Flex, GNU Make, patch, pkg-config and standard shell utilities. The reference system used CMake 4.5.2 and Ninja 1.13.2. Xfce and dbus-launch are needed at runtime. GitHub and the upstream submodule hosts must be reachable.

```sh
cd x11/native
git -c core.autocrlf=false clone --branch v1.03.02 --recursive https://github.com/termux/termux-x11.git x11
bash build.sh
sha256sum demand/libXlorie.so demand/pad-x
```

Use a **fresh, disposable clone**. The native script checks the pinned revision and 15 submodules and patches that clone in place. Run with normal Python assertions enabled. Keep both output files together. The launcher uses its adjacent library. On failure inspect `config.log` and use a fresh build directory for a retry. Do not edit a checkout containing your own work.

在平板 Termux 私有目录里执行上面的命令。构建脚本会修改单独克隆的上游源码。生成的 `demand/pad-x` 和 `demand/libXlorie.so` 留在一起。将同一份 `libXlorie.so` 传到电脑上用于打包，核对传输前后的摘要。

## 2 · Android package on a development computer

Use another checkout of PadTouch with JDK 17, Gradle 8.10.2, Android SDK platform 35, Build Tools 35.0.0 and `ANDROID_HOME` set. Run the commands below in Bash, starting at the project root. The upstream Gradle wrapper uses a different version. Set `PAD_LIB` to the absolute path of the library copied from step 1.

```sh
git -c core.autocrlf=false clone --branch v1.03.02 https://github.com/termux/termux-x11.git ../termux-x11-pad-src
cd x11
python3 -X utf8 prepare.py ../../termux-x11-pad-src
python3 -X utf8 patch-java.py
mkdir -p app/src/main/jniLibs/arm64-v8a
cp "${PAD_LIB:?Set PAD_LIB first}" app/src/main/jniLibs/arm64-v8a/libXlorie.so
gradle --no-daemon :app:assembleDebug
apk=app/build/outputs/apk/debug/app-debug.apk
"$ANDROID_HOME/build-tools/35.0.0/apksigner" verify --verbose "$apk"
sha256sum "$apk"
```

The Android project is generated in `app/` and `stub/`. Start with a clean directory. This local build uses your own SDK debug signing key and disables the debuggable flag. Keep the key private. The files for one build must stay paired. Another person's APK will generally have a different signature. If an existing package with that ID is signed differently, stop and check its origin before changing anything.

电脑端使用 Gradle 8.10.2 和 JDK 17。构建前设置 `PAD_LIB` 指向刚才复制的原生库。使用自己本地生成的签名，保存 APK 的 SHA-256。发布包不附带签名密钥或预编译 APK。

## 3 · Run and return

Install the APK you built using Android's standard installer, then open **Pad X11**. From the tablet's `PadTouch/x11` directory, run `bash start.sh YOUR_APK_SHA256` with the lowercase digest printed above. The script checks the installed APK and starts Xfce on display `:1` with TCP disabled. Do not start a second server on that display. If Android does not expose the installed APK to Termux, the script stops. No global permission changes are made.

To exit, log out of the Linux session normally. Reopen the previous client and use its matching launcher. If you only want to try the desktop, keep the stock server and see [the preview guide](../desktop/). To diagnose server timing, `PADX_CONTINUOUS=1` selects the original continuous server clock for one launch.

在平板上正常安装自编译的 APK，打开 Pad X11，再在平板的 `PadTouch/x11` 下执行 `bash start.sh 你自己的APK摘要`。如果 `:1` 已占用，请勿删除锁文件。先正常注销原会话再启动。要回退，注销新会话后使用原版客户端和原来的启动方式。

## Upstream and limits

[Termux:X11 v1.03.02](https://github.com/termux/termux-x11/tree/b86f298551269c90e04e56810a448e4666fc670b) is the pinned source. See [notices](../NOTICE.md) and [test scope](../docs/measurements.md). A clean Android packaging run succeeded with the previously built ARM64 library. The public native build script uses installed build tools in place of the test machine's packaged tool cache. A complete fresh rebuild on a second tablet remains unverified.
