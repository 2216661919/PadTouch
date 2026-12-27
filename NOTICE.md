# Attribution and release scope

PadTouch v0.1.0 is distributed under the [GNU General Public License, version 3](LICENSE) (SPDX identifier `GPL-3.0-only`).

- PadTouch's GTK adapter, motion helper, examples, tests, desktop and integration scripts are published by [2216661919](https://github.com/2216661919).
- The optional Android and native adaptations target [Termux:X11 v1.03.02](https://github.com/termux/termux-x11/tree/b86f298551269c90e04e56810a448e4666fc670b), by the Termux:X11 contributors. [Upstream license](https://github.com/termux/termux-x11/blob/b86f298551269c90e04e56810a448e4666fc670b/LICENSE). Changes made on 2026-12-27 include event-driven cursor positioning, adaptive frame scheduling, ARM64 integration, an alternate app ID and touch defaults. See [the patch guide](x11/).
- Upstream source, submodules, platform SDKs, Qt, GTK, X11, Geany, VTE and GPU drivers are obtained separately and retain their own copyright notices and licenses. Preserve the applicable notices and corresponding source when redistributing builds.
- The launcher can show icons from locally installed applications. Third-party apps, account data, personal desktop entries, keys and device images are outside this release. This is an independent project.

本项目采用 GNU GPL 第 3 版。Termux:X11 的上游作者、版本和补丁范围见上文。所需外部工具和依赖各自保留原有许可。
