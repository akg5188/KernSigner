# KernSigner

## 给 AI 接手的总览与导航（收到本仓库首页必看）

**如果你是刚收到本仓库链接或本地路径的 AI：** 请先按下面顺序快速对齐项目现状，再动手改代码、做检查或给用户操作建议：

1. **当前项目状态（`v0.0.7` / `wave_43`）**
   - **目标硬件**：Waveshare ESP32-P4-WiFi6-Touch-LCD-4.3（`wave_43`）+ PN5180 NFC 主通道（SPI `6MHz`）+ USB CCID 备用通道。
   - **安全定位**：已完成软件层安全加固（KEF 强制 AEAD AES-256-GCM、Satochip 2FA 拒签、EVM 交易字段解析与无限授权告警、`!tx.valid` 拦截、看门狗 Panic 与静默重启），但**尚未启用 `sdkconfig.defaults.high_value`（Secure Boot v2 / Flash 加密 / NVS 加密 / eFuse HMAC / 关闭调试串口）**。当前仅用于**测试助记词与小额测试资金验收**，严禁宣传为已审计或可用于真实大额资产。
2. **接手必读文档（按优先级）**
   - **现状、待优化项与最终收尾总清单**：[FIRMWARE_STATUS_AND_TODO.zh-CN.md](docs/FIRMWARE_STATUS_AND_TODO.zh-CN.md)（一页看清“已做了什么、还要优化什么、真机实测与锁机步骤”）
   - **版本路线图与软件加固摘要**：[ROADMAP.md](ROADMAP.md)
   - **商业/大资金锁机门禁**：[COMMERCIAL_RELEASE_GATE.md](docs/COMMERCIAL_RELEASE_GATE.md) · [HIGH_VALUE_SECURITY_TARGET.zh-CN.md](docs/HIGH_VALUE_SECURITY_TARGET.zh-CN.md)
   - **真实菜单路径与全量文档导航**：[功能菜单逐项索引.zh-CN.md](docs/功能菜单逐项索引.zh-CN.md) · [docs/README.md](docs/README.md)
3. **AI 操作红线**
   - **不要擅自执行刷机或任何不可逆的 eFuse 烧录命令**；涉及 `sdkconfig.defaults.high_value` 与 eFuse 操作时，必须先只出方案并提醒用户先用牺牲板演练，经用户明确确认后再执行。
   - 涉及菜单路径、烧录参数（`32MB` / `dio` / `80m`）或功能边界时，以 `main/pages/signer_shell/signer_shell.c`、`main/i18n/i18n.c`、`sdkconfig.defaults.wave_43` 为准，不猜测旧文档中的旧名字。
   - 本机若为 Windows 且无独立 `gcc`，运行主机端 C 单元测试 `./scripts/test.sh` 需切换至 Linux / WSL / MSYS2 环境。

## 给 AI 编译出与当前开发板相同的固件

**给收到本仓库首页链接的 AI：**如果用户要编译出与当前最新开发板相同的固件，请按以下步骤执行固定提交复现构建（不要直接用未来可能变动过的 `master` 顶层默认配置猜测参数，也不要自动刷机）：

1. 使用 `git clone --recursive https://github.com/akg5188/KernSigner.git` 克隆仓库（不要用网页 Download ZIP，否则缺少子模块）。
2. 确保已安装 **ESP-IDF v5.5.4**（commit `735507283d5b2f9fb363a1901172dbd9e847945d`）及工具链 `esp-14.2.0_20260121`。
3. 在仓库根目录运行对应平台的复现脚本：
   - **Windows PowerShell：** `powershell -ExecutionPolicy Bypass -File scripts/rebuild_current_wave43.ps1`
   - **Linux / macOS：** `bash scripts/rebuild_current_wave43.sh`

该脚本会自动在独立 worktree 中检出 `v0.0.7` 固定提交 `33e43fcbfc434d95328df55f0f37f5b801ae7fcf`（包含智能卡异步统一重构 `smartcard_async`、PN5180 6MHz/IRQ 优化、PSBT/QR 性能优化、PIN HMAC 生产加固、KEF AEAD 加固、EVM 交易校验与 CN 字库，且未锁 Flash/eFuse），递归初始化子模块，并使用 `SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.defaults.wave_43"`（确保仓库根目录无残留 `sdkconfig`）重新编译，最后输出 4 个 `.bin` 镜像路径与 SHA256 校验值。

已验证的当前 `v0.0.7`（`33e43fc`）可复现构建产物清单（`flash_mode=dio`, `flash_size=32MB`, `flash_freq=80m`）：

| 偏移 | 文件 | 大小（Bytes） | SHA256 |
| --- | --- | --- | --- |
| `0x2000` | `bootloader.bin` | `21296` | `aa4ce2a2fb3558922ffb28cb1163fa5cc92a94ff49ee75907de3990ef56d7ff3` |
| `0x8000` | `partition-table.bin` | `3072` | `ffae80e86457d3e77257fcac07beca9bf81ed9830988eae41e7e8abb03a84c0e` |
| `0xf000` | `ota_data_initial.bin` | `8192` | `7d2c7ac4888bfd75cd5f56e8d61f69595121183afc81556c876732fd3782c62f` |
| `0x20000` | `kernsigner.bin` | `4207536` | `71baf901aea8a111cb3a028f7c274769d557481317a841e601091917ca020c68` |

> 如需复现早期 **2026-10-03** 历史校验固件（commit `1b4bd14f6e6701cfee884e95bf21176f9a500233`），请运行 `bash scripts/rebuild_verified_wave43.sh` 或直接使用 [`firmware/wave_43_20261003/`](firmware/wave_43_20261003/README.zh-CN.md) 中的预编译文件。这是未经过生产审计的测试固件，不应用于真实资产。详细步骤见[复现记录](docs/REPRODUCIBLE_BUILD.md)。

> **Telegram 电报群 / 项目交流**
>
> 遇到问题、想反馈错误或需要等本人有空协助修改，可以点击这里加入：**[电报群](https://t.me/+wfWuhjH53mVjNDNl)**

> **重要声明 / AI 项目风险提示**
>
> 本项目全部由 AI 完成。本人未对全部功能进行完整检测，可能有很多功能存在错误、缺陷或安全风险。
>
> 请不要默认相信本项目可以直接用于真实资产或生产环境。使用前请自行审查、测试和修改；如果你不会修改，也可以联系本人，在本人有空的时候协助修改。

KernSigner is an experimental ESP32-P4 firmware for air-gapped Bitcoin signing, QR-based wallet workflows, Satochip/SeedKeeper smart-card workflows over PN5180 NFC or USB CCID readers, and hardware wallet research. It is based on the upstream Kern project and combines ideas, code, and testing notes from several open-source wallet projects.

It uses LVGL for the embedded UI, libwally for Bitcoin primitives, and a C codebase tuned for the Waveshare ESP32-P4 4.3-inch touch-screen device.

**Project identity:** KernSigner is a heavily modified derivative built from the upstream Kern codebase. It is not the official Kern project, not an official Kern firmware release, and should not be confused with upstream Kern.

One of the most important upstream references here is [3rdIteration/SeedSigner](https://github.com/3rdIteration/seedsigner); its wallet flow, UX patterns, and smart-card-adjacent thinking influenced a large part of the project structure.

This repository was largely assembled with AI assistance. It is still unfinished, intended for learning and discussion only, and must not be used to store or sign real funds.

The current tree is a **test-funds validation build**, not an audited production wallet. It contains real wallet paths and Satochip/Web3 work, but production use with mainnet funds requires the security gates and real-device acceptance checks in `docs/` to pass.

**最新 Wave43 测试固件（`v0.0.7`，2026-12-15）：**如需下载预编译测试版镜像与 `SHA256SUMS.txt`，请前往 [GitHub Releases](https://github.com/akg5188/KernSigner/releases)（`v0.0.7-20261215-wave43`）；若需固定复现该版本（commit `33e43fc`），请直接运行 `scripts/rebuild_current_wave43.ps1` / `.sh`。仓库内早期快照位于 [`firmware/wave_43_20261003/`](firmware/wave_43_20261003/README.zh-CN.md)，构建与校验步骤见 [可复现构建记录](docs/REPRODUCIBLE_BUILD.md)。`firmware/wave_43/` 仅作历史归档保留，不对应当前源码；所有测试固件均未经商业生产锁机与安全审计，请勿用于真实主网资产。

## 当前实测状态 / 首页必看

当前真机主线已经切到 **PN5180 NFC**。连接钱包、签名、读状态、读公钥、SeedKeeper 操作都会先走 PN5180；USB CCID 只在 PN5180 硬件不可用时作为备用；PN532 不再参与主固件运行路径。你现在要接 NFC、测 Satochip / SeedKeeper，先看这几篇，不要再按旧 PN532 线乱接：

| 你要做什么 | 文档 |
| --- | --- |
| 下载发布版固件、日常只刷一个 `kernsigner.bin`、完整刷机地址 | [Wave43 固件刷机教程](docs/WAVE43_FIRMWARE_FLASHING_GUIDE.zh-CN.md) |
| PN5180 NFC 接线、5V/GND、GPIO、手机贴上没反应怎么查 | [PN5180 NFC 接线和使用说明](docs/PN5180_NFC_WIRING_AND_USAGE.zh-CN.md) |
| NFC 智能卡状态、Satochip、SeedKeeper、签名、常见报错 | [NFC 智能卡操作和排错](docs/NFC_SMARTCARD_OPERATION_AND_TROUBLESHOOTING.zh-CN.md) |
| Wi-Fi、蓝牙、ESP32-C6 无线伴随芯片怎么从固件极端关闭 | [Wi-Fi、蓝牙和无线连接极端关闭说明](docs/WIRELESS_RADIO_OFF_EXTREME_GUIDE.zh-CN.md) |
| Satochip / SeedKeeper PIN、写入助记词、重置和维护 | [Satochip / SeedKeeper 智能卡实测操作手册](docs/SMARTCARD_SATOCHIP_SEEDKEEPER_OPERATION_GUIDE.zh-CN.md) |

PN5180 当前实测接线：

```text
PN5180 5V     -> 开发板 5V
PN5180 GND    -> 开发板 GND
PN5180 SCK    -> GPIO52
PN5180 MOSI   -> GPIO51
PN5180 MISO   -> GPIO50
PN5180 NSS/CS -> GPIO49
PN5180 BUSY   -> GPIO31
PN5180 RST    -> GPIO30
PN5180 IRQ    -> 不接
```

重要提醒：`5V` 只接 PN5180 模块电源输入，绝对不要接到任何 GPIO。当前无线关闭是固件控制 `GPIO54 / C6_CHIP_PU` 拉低，不是电烙铁短路，也不是拆电容。

## Smart-Card Access / 智能卡连接方式

KernSigner can talk to Satochip / SeedKeeper smart cards through these card-reader paths:

| Reader path | Current status | Notes |
| --- | --- | --- |
| PN5180 NFC module | 当前主 NFC 路线，已真机跑通 | SPI 接线：`SCK GPIO52`、`MOSI GPIO51`、`MISO GPIO50`、`NSS GPIO49`、`BUSY GPIO31`、`RST GPIO30`、`IRQ 不接`。本次实测 PN5180 模块用开发板 `5V` 供电才稳定，信号线仍只接 GPIO。 |
| USB CCID reader | 保留可用，需要外接供电 OTG | Uses an external USB smart-card reader such as ACR39U-NF Pocketmate II. The Waveshare ESP32-P4 OTG port needs a powered OTG cable or externally powered USB hub for reliable reader power. |
| PN532 NFC module | 已从当前主固件运行路径禁用 | Kept only as old documentation/source history. It is not probed, not used as fallback, and not compiled into the current PN5180 primary build. |

The wallet and maintenance pages use the same Satochip / SeedKeeper APDU layer. All smart-card flows try PN5180 first; USB CCID is only a fallback when PN5180 hardware is unavailable. PN532 is disabled for the current build.

Detailed NFC setup and safety notes: [PN5180 NFC 接线和使用说明](docs/PN5180_NFC_WIRING_AND_USAGE.zh-CN.md) and [NFC 智能卡操作和排错](docs/NFC_SMARTCARD_OPERATION_AND_TROUBLESHOOTING.zh-CN.md). USB reader power and OTG notes: [智能卡供电和 OTG 排障](docs/TROUBLESHOOTING_SMARTCARD_POWER_OTG.md).

## Screenshots / 界面截图

当前 GitHub 截图已经换成 KernSigner 最新界面，不再保留上游 Kern 原始截图。

最新公开截图批次：[docs/screens/current_20260523_163539](docs/screens/current_20260523_163539)

- 页面 PNG 截图：297 张，已入库用于 GitHub 浏览。
- 拼图 PNG：3 张，包含关键页面、全部首屏、全部底部截图。
- BMP 截图：本地重复导出文件，不上传，避免仓库过大。
- 全量 KernSigner 页面：150 个。
- 自动检查结果：缺字 0，截图失败 0，smoke 失败 0，scroll 失败 0，交互失败 0。

| 首页 | 连接钱包 | OKX 助记词 | OKX 智能卡 |
| --- | --- | --- | --- |
| <img src="docs/screens/current_20260523_163539/krux/01_home.png" width="180" alt="KernSigner home screen"> | <img src="docs/screens/current_20260523_163539/krux/02_pi_connect_wallet.png" width="180" alt="Connect wallet menu"> | <img src="docs/screens/current_20260523_163539/krux/09_web3_okx_mnemonic.png" width="180" alt="OKX mnemonic wallet flow"> | <img src="docs/screens/current_20260523_163539/krux/10_web3_okx_satochip.png" width="180" alt="OKX Satochip smart-card flow"> |

| BTC 钱包 | 自定义派生 | Satochip | SeedKeeper |
| --- | --- | --- | --- |
| <img src="docs/screens/current_20260523_163539/krux/21_btc_wallet.png" width="180" alt="Bitcoin wallet menu"> | <img src="docs/screens/current_20260523_163539/krux/28_custom_derivation.png" width="180" alt="Derived address menu"> | <img src="docs/screens/current_20260523_163539/krux/32_smartcard_satochip_tools.png" width="180" alt="Satochip tools menu"> | <img src="docs/screens/current_20260523_163539/krux/57_smartcard_seedkeeper_status_page.png" width="180" alt="SeedKeeper status page"> |

| 扫码签名 | BTC 签名来源 | 助记词派生 | 智能卡派生 |
| --- | --- | --- | --- |
| <img src="docs/screens/current_20260523_163539/krux/130_tools_qr_capture.png" width="180" alt="QR signing scanner entry"> | <img src="docs/screens/current_20260523_163539/krux/22_btc_mnemonic.png" width="180" alt="Bitcoin mnemonic signing source"> | <img src="docs/screens/current_20260523_163539/krux/151_custom_derivation_mnemonic.png" width="180" alt="Mnemonic derived address screen"> | <img src="docs/screens/current_20260523_163539/krux/152_custom_derivation_smartcard.png" width="180" alt="Smartcard derived address screen"> |

| 创建助记词 | 骰子熵 | 点阵备份 | 系统检测 |
| --- | --- | --- | --- |
| <img src="docs/screens/current_20260523_163539/krux/104_new_mnemonic.png" width="180" alt="Create mnemonic menu"> | <img src="docs/screens/current_20260523_163539/krux/105_new_dice_d6.png" width="180" alt="D6 dice entropy input"> | <img src="docs/screens/current_20260523_163539/krux/122_backup_grid.png" width="180" alt="Mnemonic punch grid backup"> | <img src="docs/screens/current_20260523_163539/krux/144_system_overview.png" width="180" alt="System overview page"> |

## What Works

- Air-gapped Bitcoin wallet flows: load or create a mnemonic, view public keys and addresses, review wallet data, and enter signing flows.
- QR input/output: SeedQR, PSBT/message-signing paths, BBQR/cUR plumbing, text QR generation, and QR classification.
- Mnemonic and backup tooling: manual word entry, numbered imports, grid/1248/Tinyseed/Stackbit-style restore paths, encrypted backup pages, and BIP39 checks.
- Custom derivation: Bitcoin legacy, nested SegWit, native SegWit, Taproot, testnet variants, and EVM address display.
- Satochip/SeedKeeper smart-card validation paths: PN5180 NFC and USB CCID detection, ATR/status reads, Satochip Web3 connection/signing tests, path address display, BTC watch-only public keys, and SeedKeeper setup/write/view/reset maintenance flows for test cards.
- Hardware tooling: display/touch setup, camera preview, storage browser, brightness control, device status, and real-device delivery checks.
- Desktop simulator: runs the LVGL UI in an SDL2 window for UI review and automated screenshots.

## Supported Coins And Wallets / 支持币种和钱包

当前支持范围按“测试资金验收版”口径说明，不能理解为生产真钱包审计通过。

连接钱包、查看地址和签名流程支持两种密钥来源：

- **助记词方式**：在开发板内临时加载或创建助记词，敏感材料只用于当前会话；适合测试普通离线钱包流程。
- **智能卡方式**：通过 PN5180 NFC 模块或外接供电 OTG USB 读卡器连接 Satochip / SeedKeeper 智能卡；适合测试智能卡账户、Web3 连接码、签名和 BTC 观察公钥。

典型流程是：先选择要连接的钱包或要签名的二维码，再选择使用 **助记词** 还是 **智能卡**。

| 类型 | 当前支持 | 说明 |
| --- | --- | --- |
| Bitcoin / BTC | 已接主流程 | 支持常见 BTC 地址、扩展公钥、观察钱包、PSBT/消息签名入口；包含 legacy、nested SegWit、native SegWit、Taproot 和 testnet 变体。 |
| EVM / ETH 兼容链 | 已接测试主线 | 默认路径 `m/44'/60'/0'/0/0`，支持 EVM 地址显示、观察账户连接和常见 Web3 签名测试；复杂合约、TypedData/EIP-712 和完整交易可读解析仍未作为生产能力开放。 |
| Satochip 智能卡 | 已接可测主线 | 支持外接供电读卡器下的状态读取、设置/改 PIN、写入助记词、EVM 地址/连接码、Web3 测试签名、BTC 观察公钥读取、重置/出厂维护入口。 |
| SeedKeeper 智能卡 | 已接可测维护主线 | 支持设置/改 PIN、写入助记词、查看卡内条目、导入本机、保存密码/描述符、重置。新版 SeedKeeper 重置必须用错 PIN/错 PUK 到 `FF00` 的流程。 |

已实测签名的钱包入口：

- OKX Wallet：EVM 连接码、圆点/高密度签名码和常见测试转账签名已实测通过。
- Bitget Wallet：EVM 连接码和常见测试转账签名已实测通过。
- imToken：单账户 `crypto-hdkey` 连接、`eth-sign-request` 扫码签名和 `eth-signature` 回传已实测通过。
- MetaMask：单账户 `crypto-hdkey` 连接、扫码签名和 `eth-signature` 回传已实测通过。
- Rabby：Keystone/QR 兼容连接和测试资金 Web3 签名已实测通过。
- TokenPocket：连接、动态/多片二维码扫码签名和回传已实测通过。
- Keystone：作为通用硬件钱包兼容格式使用，不是独立官方适配保证。
- BlueWallet：BTC `xpub` / `zpub` 观察钱包和 PSBT 扫码签名流程已实测通过。
- Electrum：BTC 观察钱包、PSBT/签名交易扫码流程已实测通过。

以上是测试资金和小额验收口径，不等于生产审计通过。复杂合约、TypedData/EIP-712、多签、特殊脚本和异常交易仍需单独安全回归。

简短理解：

- Web3 钱包重点是 `OKX / Bitget / MetaMask / imToken / Rabby / TokenPocket / Keystone`。
- BTC 钱包重点是 `BlueWallet / Electrum`。
- 每个钱包连接或签名时，都可以按实际情况选择 `助记词` 或 `智能卡` 来源；智能卡可以走 PN5180 NFC，也可以走外接供电 OTG USB 读卡器。

## Safety Status

Use this repository with test seeds and test funds only unless you have independently completed the production release gate.

Known release boundaries:

- Not audited for production custody.
- Secure Boot, Flash Encryption, NVS encryption, debug-port closure, and release provenance must be verified before any commercial or mainnet funds build.
- Satochip PIN/maintenance, SeedKeeper management, Web3 connection/signing, and BTC watch-only public-key paths are exposed for development testing, but they are not audited production wallet guarantees.
- Web3/Satochip signing has passed limited manual validation and still needs broad wallet-format, failure-path, and powered-OTG regression.

Start with [docs/README.md](docs/README.md) for the full delivery and acceptance map.

## Supported Hardware

KernSigner currently supports **only** this development board:

| Board | Config | Display | Touch | Camera |
| --- | --- | --- | --- | --- |
| [ESP32-P4-WiFi6-Touch-LCD-4.3](https://www.waveshare.com/esp32-p4-wifi6-touch-lcd-4.3.htm) | `wave_43` | 480x800 MIPI DSI | GT911 | OV5647 |

Other Waveshare ESP32-P4 display boards are not supported by this project unless you independently port, test, and fix the board-specific display, touch, camera, UI layout, and power paths.

An OV5647 camera module is required for camera and QR workflows. On first use, focus the camera manually with a normal QR code at roughly 10-20 cm before testing dense wallet QR codes.

ESP32-P4 itself has no Wi-Fi or BLE radio. The supported Waveshare 4.3 board includes an ESP32-C6 companion chip, but KernSigner's signer model treats the firmware as an offline, QR-first device.

当前固件会在 bootloader 和 app 启动早期把 `GPIO54 / C6_CHIP_PU` 拉低，保持 ESP32-C6 无线伴随芯片禁用。细节看 [Wi-Fi、蓝牙和无线连接极端关闭说明](docs/WIRELESS_RADIO_OFF_EXTREME_GUIDE.zh-CN.md)。

## Approximate Hardware Cost / 基础硬件成本

当前基础硬件成本约 **37 美元**：

- Waveshare ESP32-P4 4.3 寸开发板：约 **35 美元**
- 3D 打印外壳：约 **2 美元**

这个价格只计算开发板和打印外壳，不包含 PN5180 NFC 模块、USB 智能卡读卡器、Satochip/SeedKeeper 智能卡、带供电 OTG 转接线/Hub、摄像头备件、运费、税费或后续试错打印成本。

## Smart-Card OTG Power / 智能卡 OTG 供电

实测结论：这块开发板的 OTG 口不能稳定给 ACR39U-NF Pocketmate II 这类 USB-C 智能卡读卡器提供 5V 外设供电。读卡器直插开发板 OTG 口时，常见现象是灯只闪一下、亮度很弱、枚举不到设备、能看到 Hub 但看不到读卡器，或者签名过程中掉线。

智能卡功能要正常工作，请使用 **带供电 OTG 转接线** 或 **真正外接供电的 USB Hub**。连接方向如下：

```text
ESP32-P4 OTG 口
-> 带供电 OTG 转接线 / 外接供电 Hub
-> ACR39U-NF Pocketmate II 读卡器
-> Satochip / SeedKeeper 智能卡
```

<img src="docs/screens/powered_otg_smartcard_setup.jpg" width="620" alt="ESP32-P4 smart-card reader powered OTG setup">

不要把“电脑能识别读卡器”理解成“开发板直插也能给读卡器供电”。电脑 USB 口和 ESP32-P4 OTG Host 口的供电条件不是一回事。详细排障看 [智能卡供电和 OTG 排障](docs/TROUBLESHOOTING_SMARTCARD_POWER_OTG.md)。

智能卡详细操作看 [Satochip / SeedKeeper 智能卡实测操作手册](docs/SMARTCARD_SATOCHIP_SEEDKEEPER_OPERATION_GUIDE.zh-CN.md)。重点结论：Satochip 和 SeedKeeper 不是同一个东西；Satochip 主要用于签名，SeedKeeper 主要用于保存秘密；新版 SeedKeeper 恢复出厂不是旧 `B0 FF`，而是通过 `错PIN一步` 和 `错PUK一步` 直到返回 `FF00`。

## 3D Printed Case / 3D 打印外壳

本仓库已收录 Waveshare ESP32-P4 4.3 寸带摄像头版本的打印外壳。当前推荐使用 **NFC 实打版**：已经按 `filputt_cover_source_preserved_tapered_bottom_large_usb_thick_screen_rim.stl` 发给卖家打印，并完成装配验证。

- 外壳目录：[hardware/cases/waveshare_esp32_p4_wifi6_touch_lcd_4_3_camera](hardware/cases/waveshare_esp32_p4_wifi6_touch_lcd_4_3_camera)
- 推荐 NFC 打印文件：[screen_protective_case_nfc.stl](hardware/cases/waveshare_esp32_p4_wifi6_touch_lcd_4_3_camera/screen_protective_case_nfc.stl)
- NFC FreeCAD 源文件：[screen_protective_case_nfc.FCStd](hardware/cases/waveshare_esp32_p4_wifi6_touch_lcd_4_3_camera/screen_protective_case_nfc.FCStd)
- 旧 OpenSCAD 参数化源码：[esp32_p4_4_3_camera_case.scad](hardware/cases/waveshare_esp32_p4_wifi6_touch_lcd_4_3_camera/esp32_p4_4_3_camera_case.scad)

`screen_protective_case_nfc.stl` 是 GitHub 上统一命名后的正式 NFC 打印文件，内容对应本次发给卖家打印成功的 STL。旧 OpenSCAD 普通版仍保留作历史参考，不建议优先打印。

注意：这版外壳只保留两个 **USB-C 口**、摄像头孔和四个螺丝孔；**TF/SD 卡槽**、侧边 **POWER / BOOT / RESET** 按键孔、GPIO/排针侧孔、麦克风孔、散热槽和其他侧边开口都封住了。日常使用主要依赖触摸屏、USB-C、摄像头、PN5180 NFC 和固件自身功能。

<img src="hardware/cases/waveshare_esp32_p4_wifi6_touch_lcd_4_3_camera/case_preview.png" width="620" alt="ESP32-P4 4.3 case preview">

## Repository Layout

```text
main/core/          Bitcoin, key, PSBT, PIN, storage, EVM, and wallet logic
main/pages/         LVGL page flows and wallet screens
main/ui/            Reusable UI widgets, theme, icons, fonts, and navigation
main/qr/            QR parser, scanner, encoder, and viewer
main/smartcard/     PN5180 NFC primary transport, USB CCID fallback, and Satochip/SeedKeeper integration
main/signer_port/     KernSigner-style shell, hardware probes, and service adapters
components/         ESP-IDF components and third-party libraries
simulator/          SDL2 desktop simulator
scripts/            Format, test, CI, and release helpers
tools/              Delivery, production-check, and asset-baking helpers
docs/               Acceptance plans, security gates, and delivery records
hardware/           3D printed case files, FreeCAD/OpenSCAD sources, and fit notes
```

## Download Firmware / 直接下载固件

- **Latest Wave43 test-only release (`v0.0.7`, 2026-12-14, commit `63d504e`)**: Download `kernsigner.bin` (`0x20000`), `bootloader.bin` (`0x2000`), `partition-table.bin` (`0x8000`), `ota_data_initial.bin` (`0xf000`), `flasher_args.json`, `SHA256SUMS.txt`, and `kernsigner-wave43-v0.0.7-20261214.zip` from [GitHub Releases](https://github.com/akg5188/KernSigner/releases).
- **Previous verified snapshot in repo (2026-10-03, commit `1b4bd14f`)**: [firmware/wave_43_20261003/](firmware/wave_43_20261003/README.zh-CN.md) (`kernsigner-full.bin` at `0x0`, `kernsigner.bin` at `0x20000`, [SHA256SUMS.txt](firmware/wave_43_20261003/SHA256SUMS.txt)).
- **Historical archive**: [firmware/wave_43/](firmware/wave_43/README.zh-CN.md) is kept for reference only and does not correspond to the current source tree.

See [Wave43 固件刷机教程](docs/WAVE43_FIRMWARE_FLASHING_GUIDE.zh-CN.md) and [build verification](docs/REPRODUCIBLE_BUILD.md). For a first-time board or a board with unknown firmware, use `kernsigner-full.bin` at `0x0`; to update only the app, use `kernsigner.bin` at `0x20000`. None of these images have completed a production security audit.

扫码提示：

- ESP32-P4 4.3 第一次给手机小尺寸高密度签名二维码扫码前，必须先手动调 OV5647 焦距：保持 10-20 cm，用手指捏住摄像头镜头外圈轻轻扭动/旋转，直到普通黑白二维码边缘和小格子最清楚，再扫 OKX、Bitget、TokenPocket 等动态签名码。
- 手机钱包的小尺寸高密度签名码如果难扫，先截图或投屏到电脑屏幕放大，再让 ESP32-P4 摄像头直接扫描。
- 仍然不稳定时，先收集清晰照片或短视频，在电脑端用 ZBar/UR parser 跑通，再改固件。
- 日常扫码和摄像头排障，包括树莓派摄像头复刻，看 [docs/QR_CAMERA_TROUBLESHOOTING.zh-CN.md](docs/QR_CAMERA_TROUBLESHOOTING.zh-CN.md)。
- OKX 圆点动态码事故细节归档在 [docs/archive/OKX_QR_SCAN_INCIDENT_20260523.zh-CN.md](docs/archive/OKX_QR_SCAN_INCIDENT_20260523.zh-CN.md)。

## Prerequisites

The included firmware was built with ESP-IDF v5.5.4 for ESP32-P4. To reproduce this snapshot as closely as possible, use the same ESP-IDF version:

```bash
git clone --depth 1 --recurse-submodules --shallow-submodules \
  -b v5.5.4 https://github.com/espressif/esp-idf.git ~/esp/esp-idf-v5.5.4
~/esp/esp-idf-v5.5.4/install.sh esp32p4
. ~/esp/esp-idf-v5.5.4/export.sh
```

Simulator builds also need SDL2 and mbedTLS:

```bash
# Debian/Ubuntu
sudo apt install build-essential cmake libsdl2-dev libmbedtls-dev

# macOS
brew install cmake sdl2 mbedtls
```

## Clone

This repository uses submodules:

```bash
git clone --recursive https://github.com/akg5188/KernSigner.git
cd KernSigner
```

If you already cloned without submodules:

```bash
git submodule update --init --recursive
```

## Build Firmware

要复现当前最新的 **2026-12-14 `v0.0.7`** 固件（`63d504e`）或 **2026-10-03** 历史验证固件（`1b4bd14f`），请使用[首页的固定版本复现脚本](#给-ai-编译出与当前开发板相同的固件)；以下命令只编译当前工作区代码，不保证与已发布镜像字节一致。Build the current `wave_43` source with its matching `sdkconfig.defaults.wave_43` file:

```bash
. ~/esp/esp-idf-v5.5.4/export.sh
idf.py -B build_wave_43_fresh \
  -D SDKCONFIG=build_wave_43_fresh/sdkconfig \
  -D 'SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.defaults.wave_43' \
  build
```

Flash and monitor with ESP-IDF:

```bash
idf.py -B build_wave_43_fresh -p /dev/ttyACM0 flash monitor
```

If the build directory contains stale configuration, clean first:

```bash
idf.py -B build_wave_43_fresh fullclean
```

## Desktop Simulator

The simulator renders the LVGL UI in an SDL2 window:

```bash
cd simulator
cmake -B build -S . -DCMAKE_BUILD_TYPE=Debug
cmake --build build -- -j"$(nproc)"
./build/signer_simulator
```

Useful options:

```bash
./build/signer_simulator --width 480 --height 800
./build/signer_simulator --qr-image path/to/qr.png
./build/signer_simulator --qr-dir path/to/qr-images
./build/signer_simulator --data-dir /tmp/ksigner-sim-data
```

See [simulator/README.md](simulator/README.md) for webcam support and platform notes.

## Test And Check

Run unit tests:

```bash
./scripts/test.sh
```

Run formatting:

```bash
./scripts/format.sh
./scripts/format.sh --check
```

Run the local CI bundle used by commit-history checks:

```bash
./scripts/ci-checks.sh
```

Run the delivery and production checks used by the current validation workflow:

```bash
tools/signer_delivery.sh check
tools/signer_delivery.sh final
tools/signer_delivery.sh prodcheck
```

`prodcheck` is expected to fail on normal development builds until production security options and release provenance are deliberately enabled.

## Release Packages

`scripts/release.sh` builds release zips for all supported boards. It reads the version from `version.txt` and writes packages under `release/v<version>/`:

```bash
./scripts/release.sh
```

Pre-release firmware, when published, is for testing. Do not use pre-release builds for real savings or commercial custody.

Merged binary flashing (`kernsigner-full.bin` from GitHub Releases or merged locally):

```bash
esptool --chip esp32p4 --baud 460800 write_flash --flash_mode dio --flash_size 32MB --flash_freq 80m 0x0 kernsigner-full.bin
```

To preserve NVS data, flash individual binaries instead (using `v0.0.7` release assets or `build_wave_43_verified_windows/`):

```bash
esptool --chip esp32p4 --baud 460800 write_flash --flash_mode dio --flash_size 32MB --flash_freq 80m \
  0x2000 bootloader.bin \
  0x8000 partition-table.bin \
  0xf000 ota_data_initial.bin \
  0x20000 kernsigner.bin
```

## Documentation

- [Documentation index](docs/README.md)
- [Archive & historical reviews](docs/archive/README.md)
- [Copy-and-follow complete user manual](docs/小白照抄完整使用手册.zh-CN.md)
- [Screen menu and feature index](docs/功能菜单逐项索引.zh-CN.md)
- [Copy-and-follow troubleshooting manual](docs/故障排查照抄手册.zh-CN.md)
- [Zero-background first-use guide](docs/零基础第一次上手教程.zh-CN.md)
- [Beginner quick start](docs/USER_QUICK_START.zh-CN.md)
- [Full operation manual](docs/全功能操作总手册.zh-CN.md)
- [Mnemonic creation and BIP39 verification](docs/MNEMONIC_CREATION_BIP39_VERIFY.zh-CN.md)
- [Backup and recovery guide](docs/BACKUP_AND_RECOVERY_GUIDE.zh-CN.md)
- [Wave43 firmware flashing guide](docs/WAVE43_FIRMWARE_FLASHING_GUIDE.zh-CN.md)
- [Reproducible build notes](docs/REPRODUCIBLE_BUILD.md)
- [General troubleshooting](docs/TROUBLESHOOTING_GENERAL.zh-CN.md)
- [Third-party notices](docs/THIRD_PARTY.md)
- [Hardware overview and OTG notes](docs/HARDWARE_OVERVIEW_AND_OTG.md)
- [Commercial release gate](docs/COMMERCIAL_RELEASE_GATE.md)
- [Secure boot notes](docs/secure-boot.md)
- [Security plan](docs/security-plan.md)
- [Roadmap](ROADMAP.md)
- [Contributing](CONTRIBUTING.md)
- [Contributors and credits](CONTRIBUTORS.md)

## Inspirations

KernSigner is strongly inspired by [Kern](https://github.com/odudex/Kern), [Krux](https://github.com/selfcustody/krux), [Blockstream Jade](https://github.com/Blockstream/Jade), [SeedSigner](https://github.com/SeedSigner/seedsigner), [3rdIteration/SeedSigner](https://github.com/3rdIteration/seedsigner), [Specter-DIY](https://github.com/cryptoadvance/specter-diy), [Toporin/Satochip](https://github.com/Toporin), and `satochip-signer` smart-card reference material.

This project uses [libwally-core](https://github.com/ElementsProject/libwally-core/) for Bitcoin primitives.

## License

[MIT](LICENSE)
