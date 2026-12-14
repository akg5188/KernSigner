# 智能卡能力边界

日期：2026-12-14

2026-05-22 补充：当前验证构建里已经能看到并测试 Satochip/SeedKeeper 维护菜单，包括设置 PIN、改 PIN、PUK 解锁、策略、写入助记词、查看/导入 SeedKeeper 条目、重置等入口。这些入口只按测试卡和测试资金维护能力处理，不等于商业生产版已完成安全审计。PIN/PUK 的新手操作说明以 `docs/SECURITY_PIN_GUIDE.zh-CN.md` 和 `docs/SMARTCARD_SATOCHIP_SEEDKEEPER_OPERATION_GUIDE.zh-CN.md` 为准。

这份文件用于统一口径：哪些功能已经开放，哪些功能必须隐藏，哪些功能只是后续计划。

## 已开放（仅限测试卡与测试资金验收）

- PN5180 NFC 主通道（SPI）与 USB Host CCID 备用通道检测。
- ATR 读取。
- Satochip/SeedKeeper AID 识别。
- Satochip 只读状态（`首页 -> 智能卡 -> Satochip -> 信息`）。
- Satochip Web3 观察钱包连接码（OKX / Bitget / MetaMask / Rabby / TokenPocket / imToken / Keystone）。
- Satochip Web3 常见 EVM 请求签名（含交易字段校验；2FA 卡片明确拒绝 `ESP_ERR_NOT_SUPPORTED`）。
- Satochip 按路径查看 EVM / BTC 地址（`首页 -> 智能卡 -> Satochip -> 派生地址`）。
- BTC 观察公钥：`xpub`、`ypub`、`zpub`、`tpub`、`upub`、`vpub`（`首页 -> 智能卡 -> Satochip -> 公钥`）。
- 测试维护入口：`首页 -> 智能卡 -> Satochip -> 维护`（设置 PIN、改 PIN、解锁、改标签、NFC策略、功能策略、重置、出厂、真伪）和 `首页 -> 智能卡 -> SeedKeeper`（设置 PIN、改 PIN、清空SeedKeeper、写入SeedKeeper、查看、导入、存密码/描述符、克隆、高级）。它们必须按高风险维护操作处理，不能当作小白默认功能或生产安全承诺。
- 写入助记词到 Satochip 或 SeedKeeper（`首页 -> 助记词 -> 写卡` 或各卡菜单）。
- SeedKeeper 查看卡内条目、导入本机、`高级 -> 删除条目`、保存密码、保存描述符。
- SeedKeeper 清空重来：不使用旧 `B0 FF`，而是在 `清空SeedKeeper` 中使用 `错PIN一步` / `错PUK一步` 到 `FF00`。

## 明确拒绝或隐藏（不可用于生产宣传）

- TypedData/EIP-712（未完成结构化显示与完整向量验收前保持拒签边界）。
- 2FA 卡签名（代码已强制拒绝 `needs_2fa`）。
- Satochip BTC PSBT 签名。
- Satochip BTC 消息签名。
- 将 Satochip 或 SeedKeeper PIN 管理宣称为普通用户生产功能。
- 将重置/出厂/清空宣称为无风险操作。
- 将 `维护 -> 真伪` 或证书导出/导入当作已完成供应链审计认证宣传。
- Satocash / Satodime 整组功能。

## 为什么不能先放入口

- 写卡、改 PIN、重置会造成不可逆损失。
- SeedKeeper 涉及秘密材料导入导出，必须先做 PIN、擦除、显示确认和测试向量。
- BTC PSBT 卡签名和 Web3 签名不是一套协议，不能用 Web3 成功替代。
- TypedData 如果不结构化显示，用户无法判断授权内容，必须拒签。
- 卡片真伪检查没做完前，不能承诺供应链安全。

## 后续开放顺序

1. 稳定现有 Web3/Satochip 主线。
2. 完成真机异常路径回归。
3. 加 EVM 交易可读解析，不可解析拒签。
4. 审计 Secure Channel 和 authentikey 绑定。
5. 加卡片真伪检查。
6. 加 Satochip BTC PSBT 签名。
7. 加 Satochip BTC 消息签名。
8. 继续回归 SeedKeeper 列表、写入、导入、删除、密码和描述符。
9. 最后评估这些维护能力是否能进入生产资金版。
