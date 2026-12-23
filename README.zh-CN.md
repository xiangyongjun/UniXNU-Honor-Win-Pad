<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/logo-dark.svg">
    <source media="(prefers-color-scheme: light)" srcset="assets/logo-light.svg">
    <img alt="UniXNU" src="assets/logo-light.svg" width="200">
  </picture>
</p>

<p align="center">
  <a href="https://unixnu.com"><img alt="文档" src="https://img.shields.io/badge/docs-unixnu.com-2A5BD7?logo=readthedocs&logoColor=white"></a>
  <a href="https://t.me/unixnu"><img alt="Telegram" src="https://img.shields.io/badge/Telegram-@unixnu-26A5E4?logo=telegram&logoColor=white"></a>
  <a href="https://qun.qq.com/universal-share/share?ac=1&authKey=Pubz23DOCY76nxjlGuSms2zesk4jRvas4zrXJRYk7omf7CprXbGQigLEI%2BCoYR8D&busi_data=eyJncm91cENvZGUiOiIxMTI2MTE2NzU5IiwidG9rZW4iOiJwSHJsUDN1UnN2Vi8yM210TjJRbzBIcERmcUpyOS9lb0hHVVpadWdvVFdScVpSYUFLT1YzTk5TWC9mN2xWYmtIIiwidWluIjoiMzE1MTEwOTc0MSJ9&data=_cJgr-jX9yJ2-GXwVjRN5FOhDyk5B-HAfIk5LSunbW_XkkmKqNXbpH33wzP93J0p9DI1fbjgBUrUfTVhwDcxjg&svctype=4&tempid=h5_group_info"><img alt="QQ 群" src="https://img.shields.io/badge/QQ%20Group-join-12B7F5?logo=qq&logoColor=white"></a>
  <a href="https://x.com/UniXNU_new"><img alt="X" src="https://img.shields.io/badge/X-@UniXNU__new-000000?logo=x&logoColor=white"></a>
</p>

**本项目始终免费、自由、开源，且不分发 Apple 和任何厂商的私有二进制以合规。请不要通过盈利性质的网盘分发或销售预编译镜像。若您执意如此，请[参见](https://baidu.ma/?q=5a2k5YS/5oCO5LmI5Yqe55CG5oi35Y+j5pys)。**

<p align="center">
  <a href="README.md">English</a> | 简体中文
</p>

# UniXNU — 荣耀 WIN 平板适配

本仓库是 [UniXNU](https://github.com/UniXNU/UniXNU) 的工作分支，用于适配 **荣耀 WIN 平板**。设备专属改动保留在本仓库，通用改动请提交到上游。

> **已在 HES-W00 真机上进入 Finder。** 桌面仍有黑块和闪烁，Dock、图标和右侧菜单缺失，触控无响应，并出现过内核超时重启。仓库提供[适配源码、实测记录和离线测试](hes/README.md)，不包含可刷写镜像。

> **迁移通知：** 请按[迁移指南](https://unixnu.com/zh/porting/migration)更新设备仓库，接入共享 SoC 支持并统一组件名称。

一个独立项目，通过 UEFI 在非 Apple ARM64 硬件上运行 iOS 与 macOS。UniXNU 类似 OpenCore，是通用的 UEFI 环境和驱动加载系统：通过统一的 UEFI 层加载设备所需的驱动并启动系统。

UniXNU 为不同 SoC 和设备的移植提供共享构建工具、ARM64 支持、OS 配置和可复用组件。SoC 仓库提供公共平台支持，设备仓库提供板级配置和硬件集成。

**🎉 News:** Adreno740 和 AdrenoMetal 实现 A740/SM8550 GPU 加速。详见 [Adreno 740 驱动文档](https://unixnu.com/zh/drivers/adreno740)。

文档：[unixnu.com](https://unixnu.com/zh/)。从[移植设备](https://unixnu.com/zh/porting/)或[构建与启动](https://unixnu.com/zh/building)开始。

## 荣耀 WIN 平板适配

### 设备信息

| 项目 | 值 |
| --- | --- |
| 设备 | 荣耀 WIN 平板（Honor Win Pad / Honor Win Tab） |
| 认证型号 | HES-W00（荣耀官网支持页与认证信息） |
| SoC | 高通 SM8850P，第五代骁龙 8 至尊版（Snapdragon 8 Elite Gen 5） |
| GPU | Adreno 840 |
| 屏幕 | 8.4 英寸 OLED，2304 × 1440，最高 240Hz，480Hz 触控采样 |
| 内存 / 存储 | LPDDR5X Ultra、UFS 4.1；12/16 GB + 256/512 GB |
| 系统 | MagicOS 11（基于 Android 17），2026 年 10 月发布 |
| 设备标识 | fastboot 产品名 `canoe`，板级配置 `HES_W00_VA` |

来源：[荣耀官方参数](https://www.honor.com/cn/tablets/honor-win/spec/)、[荣耀支持页](https://www.honor.com/cn/support/products/tablets/honor-win/)、[GSMChoice](https://www.gsmchoice.com/en/catalogue/honor/win-pad/)。爆料中的 “Barrett” 代号指荣耀 WIN 2 手机系列，不是这款平板。

### 适配进度

[HES 设备目录](hes/)包含板级配置、设备树、UEFI 生成脚本、XNU 补丁、驱动和测试。SM8850 共享支持和组件版本见 [feeds.toml](hes/feeds.toml) 与 [unixnu.lock](hes/unixnu.lock)。

- [x] 确认 HES-W00 硬件、屏幕模式、保留内存和只读存储路径
- [x] 验证 UEFI、DarwinBoot、4 KiB XNU 和临时 Data 桌面启动链路
- [x] 实机记录 UFS 多队列读取、DPU 送显及 Finder、Dock 进程启动
- [ ] 实机验证 A840 合成修正，恢复完整菜单、图标和 Dock，消除闪烁
- [ ] 验证 Goodix 真实触点、拖动和抬起，定位长时间禁止抢占的调用点
- [ ] 完成启动性能、稳定性、Wi-Fi、音频及电源管理验证

在装有 Xcode 的 Apple Silicon Mac 上运行 `PYTHON=python3.14 bash hes/test-offline.sh` 可复验基础测试。外部依赖和私有输入见[开发指南](hes/README.md)。

## 仓库

| 仓库 | 内容 |
| --- | --- |
| [UniXNU-Honor-Win-Pad](https://github.com/xiangyongjun/UniXNU-Honor-Win-Pad) | 本分支：荣耀 WIN 平板适配工作 |
| [UniXNU](https://github.com/UniXNU/UniXNU) | 构建工具、组件目录、ARM64 支持、OS 配置、UEFI package、文档 |
| [UniXNU-sm8850-common](https://github.com/Sunshineix/UniXNU-sm8850-common) | HES 采用的 SM8850 共享支持 |
| [UniXNU-iceland](https://github.com/zhangxucheng018/UniXNU-iceland) | Adreno 840 适配参考 |
| [UniXNU-sm8550-common](https://github.com/UniXNU/UniXNU-sm8550-common) | SM8550 共享支持 |
| [UniXNU-sheng](https://github.com/UniXNU/UniXNU-sheng) | 小米平板 6S Pro |
| [uefi-sheng](https://github.com/UniXNU/uefi-sheng) | 小米平板 6S Pro 的 UEFI 固件 |

根目录保留了上游框架。HES 使用独立固定版本的依赖，准备方式见 [HES 开发指南](hes/README.md)。

## 参与贡献

见 [CONTRIBUTING.md](CONTRIBUTING.md)。

macOS 27 配置的内核补丁（union 根卷、4K 内核上的代码签名页、24 MHz 时基、实时与 mmap 修正、禁止执行）和 Data 种子里的账户设置参考了由 UniXNU 引导的 [macOS-DroidVM](https://github.com/Droid-VM/macOS-DroidVM)。

## 许可证

BSD-2-Clause-Patent，见 [LICENSE](LICENSE)。
