# 商业钱包发布门禁

更新日期：2026-12-14 · 当前固件版本：`0.0.7`

本文件用于判断 KernSigner 是否可以从“测试资金验收版”升级为“商业真钱包生产版”。未全部通过前，不得用于真实主网大额资产。

## 当前结论

**当前版本（`0.0.7`）已完成软件层安全加固，但尚未满足商业生产发布门禁。**

- **已完成的软件层加固（无硬件锁定）：**
  - `kef_encrypt()` 限制为 AEAD AES-256-GCM，默认禁用旧版非 AEAD 解密（`CONFIG_KSIG_KEF_ALLOW_LEGACY_DECRYPT=n`），并修复 `PAD_PKCS7` 恒定时间校验顺序。
  - Satochip 签名入口在检测到 `needs_2fa` 时明确拒绝（`ESP_ERR_NOT_SUPPORTED`）。
  - Web3/EVM 交易签名前展示 Nonce、Gas limit、Gas price / Max fee / Priority fee、Calldata 方法摘要、无限授权告警，并在 `!tx.valid` 时隐藏签名按钮并拒绝签名。
  - 启用 `CONFIG_ESP_SYSTEM_PANIC_SILENT_REBOOT=y`、`CONFIG_ESP_TASK_WDT_PANIC=y`，关闭测试 CA 诊断开关。
- **未开启项（按计划延后至最终锁机阶段）：**
  - `sdkconfig.defaults.high_value` 中的 Secure Boot v2、Flash 加密、NVS 加密、`CONFIG_KSIG_PRODUCTION_REQUIRE_PIN_HMAC`、关闭调试串口（`CONFIG_ESP_CONSOLE_NONE` / `CONFIG_ESP_CONSOLE_SECONDARY_NONE`）及 eFuse 熔断尚未启用。
  - 当前设备固件未做最终全项回归签名测试，仅限测试资金验收。

## 必须全部通过才可标记为商业版

- `tools/signer_production_check.sh` / `tools/signer_delivery.sh prodcheck` 全部通过。
- 商业候选包必须使用 `tools/signer_delivery.sh prodship` 或 `prodshipflash` 生成，且包含 `PRODUCTION_CHECK.txt` 与 `MANUFACTURING_READINESS.txt`。
- 启用 Secure Boot v2、Flash Encryption、NVS Encryption，并记录 eFuse 烧录状态与所有镜像 SHA256。
- 关闭 UART / USB Serial JTAG 调试输出与 GDB Stub，禁止向串口输出隐私或签名载荷日志。
- Git 工作区必须干净，版本、提交哈希、依赖锁版本写入交付清单。
- 在锁定硬件上完成全项真机回归：
  - 3 次错误 PIN 触发完整擦除（RAM / NVS / SPIFFS）。
  - PSBT 缺失 UTXO / 高手续费拦截；EVM 无效交易拦截、盲签告警、无限授权告警、EIP-712 拒签或结构化校验。
  - 连续多轮扫码稳定性与 Satochip 错 PIN / 2FA 拒绝 / 热拔插异常处理。
