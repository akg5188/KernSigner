# KernSigner 文档中心

更新日期：2026-12-14 · 当前版本：`0.0.7` · 目标硬件：Waveshare ESP32-P4-WiFi6-Touch-LCD-4.3（`wave_43`）

> **重要声明**：当前版本已完成软件层 KEF 加密加固、Satochip 2FA 拒绝门禁、EVM 交易可读字段展示与防盲签校验，但**未烧录 Secure Boot v2 / Flash 加密 eFuse，未通过商业生产门禁**。仅用于**测试助记词与测试资金**验证，请勿用于真实主网大额资产。

## 1. 快速导航（按需求选一篇）

| 你现在想做什么 | 看这篇 |
| --- | --- |
| 下载与刷机（`kernsigner.bin` / `kernsigner-full.bin` / Windows 分段刷机） | [WAVE43_FIRMWARE_FLASHING_GUIDE.zh-CN.md](WAVE43_FIRMWARE_FLASHING_GUIDE.zh-CN.md) |
| 零基础第一次开机、创建/加载测试助记词 | [零基础第一次上手教程.zh-CN.md](零基础第一次上手教程.zh-CN.md) |
| 新手一步步照抄全流程 | [小白照抄完整使用手册.zh-CN.md](小白照抄完整使用手册.zh-CN.md) |
| 设备异常按现象排查 | [故障排查照抄手册.zh-CN.md](故障排查照抄手册.zh-CN.md) |
| 连接 OKX / Bitget / MetaMask / imToken / Rabby / TokenPocket / BlueWallet / Electrum | [连接钱包教程.zh-CN.md](连接钱包教程.zh-CN.md) |
| PN5180 NFC 接线（5V/GND/GPIO）与排障 | [PN5180_NFC_WIRING_AND_USAGE.zh-CN.md](PN5180_NFC_WIRING_AND_USAGE.zh-CN.md) |
| NFC 智能卡状态、APDU 报错、Satochip / SeedKeeper 操作 | [NFC_SMARTCARD_OPERATION_AND_TROUBLESHOOTING.zh-CN.md](NFC_SMARTCARD_OPERATION_AND_TROUBLESHOOTING.zh-CN.md) |
| 扫码慢、对焦、高密度码 / 圆点码排障 | [QR_CAMERA_TROUBLESHOOTING.zh-CN.md](QR_CAMERA_TROUBLESHOOTING.zh-CN.md) |
| 查找菜单入口 | [功能菜单逐项索引.zh-CN.md](功能菜单逐项索引.zh-CN.md) |
| 查看当前固件已做功能、待优化项与最终收尾清单 | [FIRMWARE_STATUS_AND_TODO.zh-CN.md](FIRMWARE_STATUS_AND_TODO.zh-CN.md) |
| 自行编译 / 复现构建 / 判断能否商业发布 | [REPRODUCIBLE_BUILD.md](REPRODUCIBLE_BUILD.md) · [COMMERCIAL_RELEASE_GATE.md](COMMERCIAL_RELEASE_GATE.md) |

---

## 2. 使用与钱包连接手册

- [USER_QUICK_START.zh-CN.md](USER_QUICK_START.zh-CN.md) — 精简快速上手
- [全功能操作总手册.zh-CN.md](全功能操作总手册.zh-CN.md) — 用户可见功能全览
- [MNEMONIC_CREATION_BIP39_VERIFY.zh-CN.md](MNEMONIC_CREATION_BIP39_VERIFY.zh-CN.md) — 助记词生成、骰子熵与 BIP39 校验
- [BACKUP_AND_RECOVERY_GUIDE.zh-CN.md](BACKUP_AND_RECOVERY_GUIDE.zh-CN.md) — KEF 加密备份、打孔点阵、二维码与智能卡备份恢复
- [SECURITY_PIN_GUIDE.zh-CN.md](SECURITY_PIN_GUIDE.zh-CN.md) — 设备 PIN（3 次错误擦除）、智能卡 PIN/PUK 规则
- [WEB3_IMTOKEN_METAMASK_PROVEN_FLOW.zh-CN.md](WEB3_IMTOKEN_METAMASK_PROVEN_FLOW.zh-CN.md) — imToken / MetaMask 实测流程
- [WEB3_WALLET_QR_COMPATIBILITY_PITFALLS.zh-CN.md](WEB3_WALLET_QR_COMPATIBILITY_PITFALLS.zh-CN.md) — Web3 钱包二维码兼容注意事项

---

## 3. 硬件、NFC 与排障

- [HARDWARE_OVERVIEW_AND_OTG.md](HARDWARE_OVERVIEW_AND_OTG.md) — `wave_43` 硬件参数、摄像头与 OTG 接口说明
- [PN5180_NFC_WIRING_AND_USAGE.zh-CN.md](PN5180_NFC_WIRING_AND_USAGE.zh-CN.md) — 当前主 NFC 方案（PN5180 SPI 接线与天线摆位）
- [SMARTCARD_SATOCHIP_SEEDKEEPER_OPERATION_GUIDE.zh-CN.md](SMARTCARD_SATOCHIP_SEEDKEEPER_OPERATION_GUIDE.zh-CN.md) — Satochip / SeedKeeper 完整操作与重置流程
- [TROUBLESHOOTING_SMARTCARD_POWER_OTG.md](TROUBLESHOOTING_SMARTCARD_POWER_OTG.md) — USB CCID 读卡器与外接供电 OTG 排障
- [SMARTCARD_ADAPTER_TEST_WORKFLOW.md](SMARTCARD_ADAPTER_TEST_WORKFLOW.md) — 读卡器与 APDU 基础测试流程
- [SMARTCARD_CAPABILITY_BOUNDARY.md](SMARTCARD_CAPABILITY_BOUNDARY.md) — 智能卡功能开放与禁止边界
- [SMARTCARD_REAL_DEVICE_ACCEPTANCE.md](SMARTCARD_REAL_DEVICE_ACCEPTANCE.md) — 智能卡真机验收项目
- [TROUBLESHOOTING_GENERAL.zh-CN.md](TROUBLESHOOTING_GENERAL.zh-CN.md) — 屏幕、触摸、摄像头与编译通用排障
- [../pn5180_bringup/README.zh-CN.md](../pn5180_bringup/README.zh-CN.md) — PN5180 独立底层硬件测试工程

---

## 4. 构建、刷机与安全门禁

- [WAVE43_FIRMWARE_FLASHING_GUIDE.zh-CN.md](WAVE43_FIRMWARE_FLASHING_GUIDE.zh-CN.md) — 固件下载、地址映射与刷机命令
- [FLASH_PRECHECK.md](FLASH_PRECHECK.md) — 刷机前防错检查清单
- [REPRODUCIBLE_BUILD.md](REPRODUCIBLE_BUILD.md) — ESP-IDF 构建、串口调试与模拟器命令
- [REPRODUCIBLE_BUILD.md](REPRODUCIBLE_BUILD.md) — 历史与固定版本复现构建记录
- [WIRELESS_RADIO_OFF_EXTREME_GUIDE.zh-CN.md](WIRELESS_RADIO_OFF_EXTREME_GUIDE.zh-CN.md) — `GPIO54 / C6_CHIP_PU` 拉低禁用 ESP32-C6 无线芯片说明
- [COMMERCIAL_RELEASE_GATE.md](COMMERCIAL_RELEASE_GATE.md) — 商业生产发布门禁与当前阻塞项
- [HIGH_VALUE_SECURITY_TARGET.zh-CN.md](HIGH_VALUE_SECURITY_TARGET.zh-CN.md) — 高价值安全目标与 `sdkconfig.defaults.high_value` 说明
- [security-plan.md](security-plan.md) · [secure-boot.md](secure-boot.md) — 安全架构与 Secure Boot / Flash 加密指南
- [UNOPENED_FEATURES.md](UNOPENED_FEATURES.md) — 明确未开放或禁止的功能清单
- [PROJECT_NOTICE.md](PROJECT_NOTICE.md) · [THIRD_PARTY.md](THIRD_PARTY.md) — 风险声明与第三方组件许可

---

## 5. 截图与历史归档

- [screens/README.md](screens/README.md) — 最新界面截图批次（`current_20260523_163539`）
- [archive/README.md](archive/README.md) — 历史专家评审、阶段交付记录、迁移矩阵与旧故障复盘归档

