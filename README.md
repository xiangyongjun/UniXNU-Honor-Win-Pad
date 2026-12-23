<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/logo-dark.svg">
    <source media="(prefers-color-scheme: light)" srcset="assets/logo-light.svg">
    <img alt="UniXNU" src="assets/logo-light.svg" width="200">
  </picture>
</p>

<p align="center">
  <a href="https://unixnu.com"><img alt="Documentation" src="https://img.shields.io/badge/docs-unixnu.com-2A5BD7?logo=readthedocs&logoColor=white"></a>
  <a href="https://t.me/unixnu"><img alt="Telegram" src="https://img.shields.io/badge/Telegram-@unixnu-26A5E4?logo=telegram&logoColor=white"></a>
  <a href="https://qun.qq.com/universal-share/share?ac=1&authKey=Pubz23DOCY76nxjlGuSms2zesk4jRvas4zrXJRYk7omf7CprXbGQigLEI%2BCoYR8D&busi_data=eyJncm91cENvZGUiOiIxMTI2MTE2NzU5IiwidG9rZW4iOiJwSHJsUDN1UnN2Vi8yM210TjJRbzBIcERmcUpyOS9lb0hHVVpadWdvVFdScVpSYUFLT1YzTk5TWC9mN2xWYmtIIiwidWluIjoiMzE1MTEwOTc0MSJ9&data=_cJgr-jX9yJ2-GXwVjRN5FOhDyk5B-HAfIk5LSunbW_XkkmKqNXbpH33wzP93J0p9DI1fbjgBUrUfTVhwDcxjg&svctype=4&tempid=h5_group_info"><img alt="QQ Group" src="https://img.shields.io/badge/QQ%20Group-join-12B7F5?logo=qq&logoColor=white"></a>
  <a href="https://x.com/UniXNU_new"><img alt="X" src="https://img.shields.io/badge/X-@UniXNU__new-000000?logo=x&logoColor=white"></a>
</p>

<p align="center">
  English | <a href="README.zh-CN.md">简体中文</a>
</p>

# UniXNU — Honor Win Pad

This is a working fork of [UniXNU](https://github.com/UniXNU/UniXNU) for adapting Honor Win Pad (荣耀 WIN 平板) to UniXNU. Device-specific work lives here; general fixes should go upstream.

> **The HES-W00 has reached Finder on hardware.** Display corruption, missing desktop elements, unresponsive touch and a kernel timeout remain open. This repository publishes [the board source, results and offline tests](hes/README.md). Boot images and private inputs are excluded.

> **Migration notice:** Update your device repository for shared SoC support and canonical component names. Follow the [migration guide](https://unixnu.com/porting/migration).

An independent project to run iOS and macOS on non-Apple ARM64 hardware through UEFI. Like OpenCore, UniXNU is a general UEFI environment and driver loading system: it loads the drivers a device needs and boots the OS through a common UEFI layer.

UniXNU provides shared build tools, ARM64 support, OS profiles and reusable components for ports across SoCs and devices. SoC repositories supply common platform support, and device repositories supply board configuration and hardware integration.

**🎉 News:** Adreno740 and AdrenoMetal implement GPU acceleration for A740/SM8550. See the [Adreno 740 driver documentation](https://unixnu.com/drivers/adreno740).

Documentation: [unixnu.com](https://unixnu.com). Start with [Port a device](https://unixnu.com/porting/) or [Build and boot](https://unixnu.com/building).

## Honor Win Pad port

### Device

| Field | Value |
| --- | --- |
| Device | Honor Win Pad (荣耀 WIN 平板, Honor Win Tab) |
| Regulatory model | HES-W00 (Honor support and certification listings) |
| SoC | Qualcomm SM8850P, Snapdragon 8 Elite Gen 5 |
| GPU | Adreno 840 |
| Display | 8.4 in OLED, 2304 × 1440, up to 240 Hz, 480 Hz touch sampling |
| Memory / storage | LPDDR5X Ultra, UFS 4.1; 12/16 GB + 256/512 GB |
| Software | MagicOS 11 (Android 17), released October 2026 |
| Board identifiers | Fastboot product `canoe`, board configuration `HES_W00_VA` |

Sources: [Honor specifications](https://www.honor.com/cn/tablets/honor-win/spec/), [Honor support](https://www.honor.com/cn/support/products/tablets/honor-win/), [GSMChoice](https://www.gsmchoice.com/en/catalogue/honor/win-pad/). The "Barrett" codename found in leaks refers to the Honor Win 2 phone series, not this tablet.

### Port status

The [HES board directory](hes/) contains board configuration, device trees, UEFI generation scripts, XNU patches, drivers and tests. See [feeds.toml](hes/feeds.toml) and [unixnu.lock](hes/unixnu.lock) for the SM8850 source and pinned revisions.

- [x] Identify the board, display mode, reserved memory and read-only storage path
- [x] Boot through UEFI and DarwinBoot to a 4 KiB XNU desktop with temporary Data
- [x] Observe multi-queue UFS reads, DPU presentation and Finder and Dock processes on hardware
- [ ] Verify A840 composition on hardware, including menus, desktop icons, Dock and flicker
- [ ] Confirm real Goodix input and locate the long preemption-disabled section
- [ ] Validate boot performance, stability, Wi-Fi, audio and power management

Run `PYTHON=python3.14 bash hes/test-offline.sh` on an Apple Silicon Mac with Xcode for the base suite. See the [board guide](hes/README.md) for the extended suite and private build inputs.

## Repositories

| Repository | Contents |
| --- | --- |
| [UniXNU-Honor-Win-Pad](https://github.com/xiangyongjun/UniXNU-Honor-Win-Pad) | This fork: Honor Win Pad adaptation work |
| [UniXNU](https://github.com/UniXNU/UniXNU) | Build tools, component catalog, ARM64 support, OS profiles, UEFI package, documentation |
| [UniXNU-sm8850-common](https://github.com/Sunshineix/UniXNU-sm8850-common) | HES shared SM8850 support |
| [UniXNU-iceland](https://github.com/zhangxucheng018/UniXNU-iceland) | Adreno 840 reference |
| [UniXNU-sm8550-common](https://github.com/UniXNU/UniXNU-sm8550-common) | Shared SM8550 support |
| [UniXNU-sheng](https://github.com/UniXNU/UniXNU-sheng) | Xiaomi Pad 6S Pro |
| [uefi-sheng](https://github.com/UniXNU/uefi-sheng) | UEFI firmware for the Xiaomi Pad 6S Pro |

The repository root retains the upstream framework. See the [HES board guide](hes/README.md) for the separate pinned sources used by HES.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md).

The macOS 27 profile follows [macOS-DroidVM](https://github.com/Droid-VM/macOS-DroidVM), the DroidVM port booted with UniXNU, for its kernel patches (the union root volume, code signature pages on a 4K kernel, the 24 MHz timebase, the realtime and mmap fixes, exec denial) and for the account setup in the Data seed.

## License

BSD-2-Clause-Patent. See [LICENSE](LICENSE).
