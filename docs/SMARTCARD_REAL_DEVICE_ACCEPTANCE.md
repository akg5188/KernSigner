# 智能卡真机验收清单

日期：2026-12-14

目标：每次准备出固件前，用真机确认 Satochip 和 SeedKeeper 主线没有退化。本清单只验证当前测试资金验收构建已经开放的功能，不代表生产审计通过。

## 接线

- 主路线（PN5180 NFC）：按 [PN5180 NFC 接线和使用说明](PN5180_NFC_WIRING_AND_USAGE.zh-CN.md) 接好 `5V/GND` 与 SPI 引脚，把 Satochip 或 SeedKeeper 贴稳在天线区。
- 备用路线（USB CCID）：开发板下载口接电脑；USB OTG 口接带供电转接线或带电 Hub；ACR39U-NF 插在 OTG 下游并插入智能卡。
- 如果读卡器灯只闪一下，优先查外接供电，不先改软件。

## 基础检测

- 不插读卡器且未贴卡进入 `首页 -> 自检 -> 智能卡`，应显示无卡或超时提示，不蓝屏。
- 插读卡器但不插卡，应识别 CCID，卡片上电应失败或提示无 ATR。
- 贴卡/插卡后应拿到 ATR（PN5180 模式下显示 `Active: NFC PN5180`）。
- 应能识别 Satochip 或 SeedKeeper AID。
- `首页 -> 智能卡 -> Satochip -> 信息` 应能返回状态，不应蓝屏或重启。

## 连接钱包

- 进入 `首页 -> 连接钱包 -> OKX -> 智能卡`，输入 Satochip PIN，生成连接码。
- 手机 OKX 扫描连接码，能添加观察账户。
- 进入 `首页 -> 连接钱包 -> Bitget -> 智能卡`，输入 Satochip PIN，生成连接码。
- 手机 Bitget 扫描连接码，能添加观察账户。
- MetaMask、Rabby、TokenPocket、imToken、Keystone 至少要能显示连接码；如果目标 App 不支持，文案不能误导。

## Web3 签名

- 进入 `首页 -> 扫码签名`。
- 扫 OKX 测试资金转账请求，选择 `智能卡`。
- 设备显示钱包、类型、链、路径、地址、Nonce、Gas、Method 与无限授权告警。
- 输入 Satochip PIN 后生成签名结果二维码。
- 手机钱包扫描签名结果并能完成测试交易。
- 同一轮重进扫码，再签一次，确认相机不黑屏。
- Bitget、imToken、MetaMask 等重复同样流程。
- 开启 2FA 的 Satochip 卡片签名必须明确拒绝（`ESP_ERR_NOT_SUPPORTED`）。
- 无效交易（`!tx.valid`）与未开放的 TypedData 必须拒签，不允许降级盲签。

## 路径和观察公钥

- `首页 -> 智能卡 -> Satochip -> 派生地址` 输入 `m/44'/60'/0'/0/0`，应显示 EVM 地址和二维码。
- BTC 地址路径必须输入完整地址路径，例如 `m/84'/0'/0'/0/0`。
- `首页 -> 智能卡 -> Satochip -> 公钥` 中主网 `zpub/ypub/xpub` 必须能显示和扫码。
- 测试网 `vpub/upub/tpub` 必须能显示和扫码。

## SeedKeeper 管理

- 空白或重置后的 SeedKeeper 进入 `首页 -> 智能卡 -> SeedKeeper -> 设置PIN`，新 PIN 需要二次确认。
- 已设置 PIN 的 SeedKeeper 进入 `改PIN`，旧 PIN 和新 PIN 正确时应成功，新 PIN 需要二次确认。
- 从本机助记词写入 SeedKeeper（`助记词 -> 写卡 -> SeedKeeper` 或 `SeedKeeper -> 写入SeedKeeper`）后，`查看` / `列表` 应能列出卡内条目或钱包指纹。
- 从 SeedKeeper `查看` / `导入` 选择某个条目后，应能导入本机，并核对钱包指纹和首个地址。
- 保存密码后，列表里应能看到密码条目，并能查看或通过 `高级 -> 删除条目` 删除。
- 保存描述符后，列表里应能看到描述符条目，并能读取、保存或删除。
- SeedKeeper 清空必须进入 `清空SeedKeeper` 使用 `错PIN一步` 和 `错PUK一步`，直到返回 `FF00` 或提示空白卡。
- SeedKeeper 旧 `B0 FF` 流程返回 `9C20` 时，不能判定为读卡器坏，应提示使用新版错 PIN/错 PUK 流程。

## Satochip 维护

- 空白或出厂后的 Satochip 应能在 `首页 -> 智能卡 -> Satochip -> 维护 -> 设置PIN` 完成初始化。
- 已设置 PIN 的 Satochip 应能在 `维护 -> 改PIN` 改 PIN，新 PIN 需要二次确认。
- 从本机助记词 `写入Satochip` 后，应能读取 EVM 地址或生成连接码。
- `维护 -> 重置` 或 `维护 -> 出厂` 前必须有确认提示，并按 `出厂` 提示每步移开/拔插卡片直到 `FF00`。
- 重置后应回到需要重新 `设置PIN` 和写入助记词的状态。

## 异常路径

- 错 PIN：显示中文错误，不蓝屏。
- 拔卡后签名：显示读卡或 APDU 错误，不蓝屏。
- 断 Hub 电源：显示超时或读卡失败，不蓝屏。
- 签名中返回：不能留下 PIN 或卡响应缓存。
- 二维码解析失败：提示格式不支持，不重启。
- SeedKeeper 重置过程中输入正确 PIN 或正确 PUK 时，应提示重置中止，不能误清卡。

## 验收结果

只有以上主线全部通过，才允许说“智能卡测试资金主线可测”。即使全部通过，也不代表商业生产版完成。
