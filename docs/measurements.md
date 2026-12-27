# Device notes · 实机记录

Xiaomi Pad 7 Ultra, Android 16, Termux:X11, Xfce, GTK 3.24.52, Geany 2.1, VTE 0.84.3 and a Qt Quick shell. The GPU measurements used a working Vulkan stack. This is one device in landscape orientation.

## Idle desktop

| Combined test on the same home screen | Previous build | Tuned build |
| --- | ---: | ---: |
| Android X11 process, % of one CPU core | 9.26 | 1.12 |
| Termux-side X server, % of one CPU core | 1.60 | 0.00 |
| Qt desktop shell, % of one CPU core | 0.06 | 0.06 |

Each run sampled process CPU time over eight intervals of about two seconds. The previous build already used the adaptive server and paired it with the stock Android client. The last server value rounded to zero. A separate thread-level sample measured 0.02%. Heartbeats remain enabled. Battery life was not measured.

空桌面前台各采 8 个约 2 秒的区间，按单核计算。前一版已有自适应服务端，安卓端仍是原版。最后一组服务端读数受采样精度限制。没有实测整机续航。

## Resolution sweep

| Scale | Linux pixels | Average upward-swipe presentation rate |
| --- | --- | ---: |
| 100% | 3200 × 2030 | 51.7 Hz |
| 170% | 1880 × 1194 | 91.0 Hz |
| 190% | 1680 × 1068 | 114.3 Hz |

The panel is 3200 × 2136. Android reserved 106 pixels for system bars. This sweep used one earlier shell revision, four windows and four, four and eight recorded gestures respectively after two warmups per run. The published default is a fixed 190% scale.

平板物理分辨率为 3200 × 2136，扣除系统栏后可用区域为 3200 × 2030。上表是同一版外壳的三档对照。日常保留固定 190% 缩放，未启用动态切换。

## Swipe latency

| Median time from a press reaching the shell | Previous daily build | Tuned daily build |
| --- | ---: | ---: |
| Start of lift handling | 13.95 ms | 8.51 ms |
| First Qt overview frame swap callback | 22.50 ms | 16.77 ms |
| First X11 layer presentation | 47.09 ms | 42.80 ms |
| Average presentation rate during motion | 115.2 Hz | 114.5 Hz |
| Frame interval P95 | 8.35 ms | 16.49 ms |
| Intervals above 10 ms | 11 / 250 | 48 / 947 |

Four windows, scripted Android swipes, two warmups discarded per run. The baseline had four measured lifts. The tuned build had fourteen across two runs. We matched Qt monotonic timestamps against SurfaceFlinger actual presentation times. Only intervals inside the gesture and settling animation count towards the rate. The first frame can contain just the dock highlight. The slowest first feedback took 61.8 ms. The share above 10 ms moved from 4.4% to 5.1%, crossing the P95 threshold. Hardware touch sampling and panel response are outside this measurement.

上滑时首次画面变化可能只是底栏亮起。多任务窗口的交换回调也不能直接证明卡片已经出现在屏幕上。两组样本量不同，平均帧率接近，但较长帧间隔的占比有所上升。不能保证在其他设备或应用中也能获得相同表现。

## Release verification

Performance numbers describe the daily prototype. Public sources isolate preview state, discover installed apps, share the tested motion header, adapt narrow windows and omit personal launchers. The public build was checked separately.

- `make check` passed 491 checks on the tablet. Motion 193, pan 104, local datagrams 40, GTK focus 29, Scintilla 103, VTE 22.
- The public Qt shell compiled and opened on an isolated display. A nine-position touch check on the daily desktop received nine press and release pairs. A GTK field showed and dismissed the Android keyboard.
- Both native patch scripts applied to the pinned source. The Android app assembled in a fresh project using the tablet-built library and passed signature verification. The full native dependency bootstrap, alternative tablets, physical stylus input and long sessions in arbitrary apps remain unverified.

性能数据来自日常原型。公开版另行通过 491 项测试，Qt 外壳已在独立显示窗口启动。安卓打包验证复用了平板已编译的原生库。没有在第二台设备上从零验证完整流程。
