# KernSigner 固件现状、待优化项与最终收尾清单

更新日期：2026-12-14 · 当前固件版本：`0.0.7` · 目标硬件：Waveshare ESP32-P4-WiFi6-Touch-LCD-4.3（`wave_43`）

> **当前定位**：`v0.0.7` 已完成软件层安全加固与文档对齐，**仅用于测试助记词与小额测试资金验收**。尚未开启硬件级锁机（Secure Boot v2 / Flash 加密 / NVS 加密 / eFuse HMAC），**不可用于存放真实大额主网资产**。

---

## 一、现在固件已经做了哪些

### 1. 核心钱包与签名能力
- **完全离线助记词管理**：支持 12/15/18/21/24 词 BIP39 助记词生成（硬件 RNG + 摄像头采熵 / 骰子熵）、校验、临时加载、Passphrase 以及打孔点阵备份（`首页 -> 助记词 -> 本机助记词 -> 备份 -> 数字点阵`）。
- **KEF 加密备份与恢复**：支持通过二维码和 SD 卡导出/导入加密助记词。
- **BTC 观察钱包与离线签名**：支持导出 `zpub / ypub / xpub`（含测试网 `vpub / upub / tpub`）至 BlueWallet、Sparrow、Electrum 等钱包，支持扫码解析与签发 PSBT。
- **Web3 / EVM 观察钱包与扫码签名**：支持 OKX、Bitget、MetaMask、Rabby、TokenPocket、imToken、Keystone 连接码导出，以及多钱包 EVM 扫码签名（基于 `libsecp256k1` RFC 6979 确定性签名）。
- **双通道智能卡支持**：以 **PN5180 NFC（SPI 4MHz）** 为主通道、**USB Host CCID（ACR39U-NF）** 为备用通道，支持 Satochip 观察钱包导出与 EVM 签名，以及 SeedKeeper 的助记词/密码/描述符测试维护与清空重来（`清空SeedKeeper`）。

### 2. 软件层安全加固（`v0.0.7` 已完成）
- **KEF 加密收紧**：`kef_encrypt()` 强制使用 AEAD AES-256-GCM，默认禁用旧版非 AEAD 解密（`CONFIG_KSIG_KEF_ALLOW_LEGACY_DECRYPT=n`），修复 `PAD_PKCS7` 恒定时间校验并限制信封长度。
- **EVM 防盲签校验**：`scan.c` 在签名前展示 Nonce、Gas limit、Gas price / Max fee / Priority fee、Calldata 方法摘要及 `ERC20 approve` 无限授权高风险告警；交易无效（`!tx.valid`）时隐藏签名按钮并拒签。
- **EIP-712 / TypedData 边界**：未完成完整结构化显示与测试向量验收前保持拒签，不做降级盲签。
- **Satochip 2FA 明确拒绝**：签名入口检测到 `needs_2fa` 卡片时直接返回 `ESP_ERR_NOT_SUPPORTED`。
- **PIN 与系统防护**：支持分屏反钓鱼 PIN 校验、连续 3 次错 PIN 擦除会话数据，并启用看门狗 Panic（`CONFIG_ESP_TASK_WDT_PANIC=y`）与静默 Panic 重启（`CONFIG_ESP_SYSTEM_PANIC_SILENT_REBOOT=y`）。
- **PN5180 与扫码稳定性**：探测前重置 RF 场、修正 ISO-DEP 分帧与公钥预检，修复连续扫码黑屏问题。

---

## 二、还有哪些需要优化

### 1. 功能与协议边界
- **EIP-712 / TypedData 结构化签名**：目前保持拒签；后续若要支持，需补齐完整域分隔符/结构体逐字段可视化展示及回归测试向量。
- **Taproot（BIP340 Schnorr）消息签名**：`message_sign.c` 当前仅支持 Legacy / Native SegWit ECDSA 可恢复签名，Taproot 消息签名待后续补齐。
- **复杂合约 `calldata` 解码覆盖**：目前可识别常见方法与无限授权告警，但对未知或复杂 DeFi 合约调用的参数语义仍有盲区。
- **Satochip BTC PSBT / 消息卡签名**：当前 BTC PSBT 与消息签名默认走本机助记词路径，智能卡端尚未作为生产能力开放。
- **生产版高风险菜单裁剪**：`Satochip -> 维护`（改 PIN / 重置 / 出厂）与 `SeedKeeper` 写卡/清空入口当前为测试卡验收开放，进入高价值生产构建时需按 `HIGH_VALUE_SECURITY_TARGET.zh-CN.md` 收紧或隐藏。

### 2. 工程与验证短板
- **主机端 C 单元测试待重跑**：受限于当前 Windows 环境无独立 `gcc`，`./scripts/test.sh` 需在 Linux / WSL / MSYS2 环境下完整重跑并留存记录。
- **独立密码学与安全审计**：RNG 采熵、PSBT 找零/脚本分类、KEF、APDU Secure Channel 及 QR/UR/BBQR 解析器均尚未经过第三方独立安全审计。
- **物理形态**：当前仍为开放式开发板 + 飞线/杜邦线连接 PN5180，尚不具备商业成品的物理防拆与封胶防护。

---

## 三、最终还要做哪些收尾工作

### 阶段 A：当前测试资金真机实测（可立即执行）
> 仅使用**测试助记词**与**小额测试币**按以下顺序验收：
- [ ] **基础自检**：运行 `首页 -> 自检 -> 智能卡`，分别验证 PN5180 NFC 贴卡与 USB CCID 备用通道 ATR/AID 识别。
- [ ] **智能卡操作**：验证 Satochip 信息读取、派生地址、观察公钥、2FA 卡片拒签、`维护 -> 出厂` 流程；验证 SeedKeeper 写入、列表查看、导入本机及 `清空SeedKeeper`（错 PIN/PUK 至 `FF00`）。
- [ ] **Web3 联调与防盲签**：连接 OKX、Bitget、imToken、MetaMask 等钱包，验证正常转账、无限授权告警、无效交易拦截，以及连续多轮扫码不黑屏。
- [ ] **BTC 联调**：导出 `zpub / xpub` 到 BlueWallet / Sparrow / Electrum，验证观察地址一致及小额 PSBT 签名广播。
- [ ] **异常与擦除**：验证 3 次错误 PIN 触发擦除，以及中途取消/断电重启后的敏感缓存清理。

### 阶段 B：升级为“个人/商业高价值生产版”的锁机收尾（上大资金前必须完成）
- [ ] **Linux/WSL 跑通全量测试**：运行 `./scripts/ci-checks.sh` 与 `./scripts/test.sh` 确认全部通过。
- [ ] **切换高价值构建配置**：叠加 `sdkconfig.defaults.high_value`，开启 Secure Boot v2、Flash 加密、NVS 加密、`CONFIG_KSIG_PRODUCTION_REQUIRE_PIN_HMAC=y`，并关闭 UART/USB Serial JTAG 调试串口与无线网络栈。
- [ ] **离线签名密钥仪式**：重新生成独立的生产签名私钥（禁止复用测试用 `secure_boot_signing_key.pem`）并记录公钥摘要。
- [ ] **牺牲板 eFuse 演练**：在备用开发板上完整演练不可逆 eFuse 熔断与 `HMAC_KEY5` 烧录后再对正式设备执行。
- [ ] **生产门禁与锁机后回归**：从干净 Git 工作区执行 `tools/signer_production_check.sh` 与 `tools/signer_delivery.sh prodship`，并在锁定硬件上重跑阶段 A 全项回归，详见 [COMMERCIAL_RELEASE_GATE.md](COMMERCIAL_RELEASE_GATE.md) 与 [HIGH_VALUE_SECURITY_TARGET.zh-CN.md](HIGH_VALUE_SECURITY_TARGET.zh-CN.md)。
