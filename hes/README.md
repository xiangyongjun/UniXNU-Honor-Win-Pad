# HONOR WIN Pad · HES-W00

Experimental UniXNU board port for the HES-W00. The tablet has reached Finder. Rendering, touch and stability are still under investigation. Start with the offline tests below. The repository contains source code and fixtures only.

目标是 HES-W00（canoe，SM8850P，Adreno 840），macOS 27.3 开发版 26C5035r，4 KiB 内核页，竖屏 1440 × 2304。当前使用只读系统卷、临时 Data 和测试账户。面板和内存布局取自一台设备。更换设备时要重新核对面板、触控、内存保留区和存储几何。

## 实机记录与已知问题

2026-12-23 的实测版为 `8c78Tu`。首次启动和自动重启后是两个独立样本。下列 USB 时刻均从第二次启动的系统接口出现时算起。

| 项目 | 实机证据 | 尚需验证 |
| --- | --- | --- |
| 启动 | 约 9.5 秒出现 WindowServer 和 loginwindow，41.6 秒首次送显，70.4 秒见 Finder、Dock 进程 | 壁纸加载慢。只有左侧菜单可见，右侧菜单、桌面图标和 Dock 缺失 |
| 合成与显示 | 第 95～97 帧各抽样 1440 点，源帧非黑点为 1216、6、1216。第 111～113 帧中央均为 0/1024。源帧与送显副本在这些采样点一致 | 黑块和明暗交替在拷贝前已出现。尚无逐像素结果能区分合成器、GPU 命令和缓冲区复用的影响 |
| Goodix 触控 | 注册 IRQ 后出现无效帧头、解码失败和坏帧。HID 后续完成配对，仍无有效触点记录 | 需要检查真实中断边沿、版本响应、完整帧校验及抬起事件 |
| 重启 | 第一次启动的屏幕报告禁止抢占净时长 7.160 ms，超过 5 ms 限值。报告地址在超时处理函数内 | 未获得开启该临界区的完整调用栈。第二次启动的 USB 日志无法补齐第一次崩溃的调用链 |
| UFS | G5 双通道，10 个队列有完成记录，深度 64，观测峰值 34。前 200 秒物理读 37.09 MiB/s，需求读 33.75 MiB/s | 这是启动混合负载。ITS 目标使能未确认，ESI 未启用，BCM 确认值为 0。尚缺同负载原厂对照 |

## 当前源码的修正

候选版 `Fbmf6M` 通过了本机打包、镜像内核回放和命令流检查，**尚未刷入平板**。

- [Adreno 840](gpu/hes-a840-render.patch) 按芯片选择窗口裁剪、图层数组、LRZ 和 MRT 寄存器。旧版在模拟小图层切回全屏时保留了错误裁剪范围。新版覆盖内联状态与分组绘制状态、混合格式和多种目标尺寸。实际像素仍需实机确认。
- [触控](package/HesGoodix.cpp) 按原厂版本记录选择帧布局，区分中断注册、真实边沿、低电平、读头和整帧失败。回放使用模拟 SPI 输入，硬件响应仍待采集。
- [抢占诊断](patches/xnu/hes-preempt-trace.patch) 在启用 `hes-preempt-trace=1` 的开发内核中，24 MHz 时基且原限值为 5 ms 时，记录 5 至不足 10 ms 的事件并继续运行。达到 10 ms 仍走原超时处理。此设置改变了容错行为，临界区耗时仍需定位。
- [UFS](ufs) 实现异步 MCQ、S1 地址转换、DMA 和预读。当前实验不向持久化 Data 写入。并发工作线程的累计等待时间可以重叠。

## Offline tests

Use an Apple Silicon Mac with Xcode, the macOS SDK and Python 3.11 or later. Run from the repository root. The first command needs no extra checkout, proprietary input or connected device.

```sh
PYTHON=python3.14 bash hes/test-offline.sh
```

The base suite runs USB log parsing, DPU simulation, touch and HID pairing, asynchronous UFS, SMMU and storage tests. The UFS runner reports an optional external comparison separately. Assertions must be enabled.

For the extended suite, use a fresh checkout. The setup command downloads pinned public dependencies into ignored directories and refuses to overwrite existing trees. Tests run locally after setup.

```sh
bash hes/prepare-test-sources.sh
PYTHON=python3.14 bash hes/test-offline.sh --sources
```

This adds Goodix GPI and SPI tests, HID publication, framebuffer queries, Gen8 clear, shader policy and ring submission. The host fixture exercises both the Iceland and HES packet builders. It also tests firmware submission failures and fence retirement with a mock GMU.

## Source layout and private build inputs

The repository root retains the UniXNU fork. The HES build scripts resolve a separately pinned `upstream/` next to `hes/`. The test setup checks out only the modules used by host tests. A full development workspace also needs the other pinned submodules, the SoC feed, matching OS files, UEFI trees, host tools and board-specific staging files.

| Path | Source | Revision or patch |
| --- | --- | --- |
| `upstream/` | [UniXNU](https://github.com/UniXNU/UniXNU/tree/484b8a6c688ff05271750ee98a81ebfb4a422453) | `484b8a6c` with [build changes](patches/deps/unixnu.patch) |
| `upstream/drivers/ArmCpu` | [ArmCpu](https://github.com/UniXNU/ArmCpu/tree/13a27d44b1693cfe9073af6ab6264f8a307eccf7) | `13a27d44` with [interrupt routing](patches/deps/armcpu.patch) |
| `NativeMetal/` | [NativeMetal](https://github.com/UniXNU/NativeMetal/tree/bb5a94e9436866d5ed7327c5229421c84f547f07) | `bb5a94e9` with [Gen8 changes](patches/deps/native-metal-gen8.patch) |
| `iceland/` | [UniXNU-iceland](https://github.com/zhangxucheng018/UniXNU-iceland/tree/ed9dc17c91cfc994d755c8bc76c2de70aed3c20d) | `ed9dc17c`, A840 reference |
| `sheng/` | [UniXNU-sheng](https://github.com/UniXNU/UniXNU-sheng/tree/2b4662bca3615c412d73f565cc78d0d57639986e) | `2b4662bc`, HID helpers |
| `ShengHidInput/` | [ShengHidInput](https://github.com/UniXNU/ShengHidInput/tree/57ad33add7ec79c129c0c657307e009c2f09ff3a) | `57ad33ad` |
| `UniXNU-sm8850-common/` | [SM8850 platform](https://github.com/Sunshineix/UniXNU-sm8850-common/tree/01dc053d5bc4a8590b4f66a65761bbb998de8066) | [feeds.toml](feeds.toml) and [unixnu.lock](unixnu.lock) |
| `private/mu/` | [myron-uefi](https://github.com/Typeun/myron-uefi/tree/ce8e5e58a522d3d7fbba472ab0d70da735fbe8df) | `ce8e5e58`, source template |
| `private/silicium/` | [Mu-Silicium](https://github.com/Project-Silicium/Mu-Silicium/tree/08427148f2f344615b0106922aefdfaea6f1269c) | `08427148`, [HES generation](scripts/prepare-uefi.py) |

Keep the bundled `upstream/drivers/NativeMetal` submodule at its recorded revision. [hes_metal.py](scripts/hes_metal.py) applies the separate HES render patch automatically to a temporary copy of the top-level NativeMetal tree. Applying it twice will fail.

The experimental desktop entry point is [build-quiet-desktop.sh](build-quiet-desktop.sh). It requires an existing private staging workspace. See [proprietary-files.txt](proprietary-files.txt) and [GPU firmware digests](gpu-firmware.sha256). A public checkout alone cannot produce a bootable image. The diagnostic profile uses temporary Data, automatic login and relaxed timeout handling. Do not use it for daily work or assume its memory and storage layout applies to another unit.

When a local release and the required tools are available, [test-canoe-stack.sh](ufs/test-canoe-stack.sh) checks the UFS and touch paths. [test-hes-irq.py](scripts/test-hes-irq.py) replays timeout handling from the packed image. [test-air-tiles.py](scripts/test-air-tiles.py) checks GPU commands with local OS libraries. These tests do not flash the tablet.
