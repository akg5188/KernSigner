# 智能卡隐藏功能与生产红线清单

日期：2026-12-14

本文件用于对齐商业生产口径与测试卡验收边界。当前 `v0.0.7` 测试固件中已开放 Satochip / SeedKeeper 测试维护菜单供开发者与测试卡验收使用，但以下能力仍不得进入商业生产宣传，或必须在最终商业锁机构建中保持拒绝/隐藏。

## 必须保持拒绝或不得宣传为生产能力

| 功能 | `v0.0.7` 当前处理 | 原因 |
|---|---|---|
| Satochip BTC PSBT 卡签名 | 非生产能力 | 和 Web3 摘要签名不是一套流程，仍需独立 PSBT 输入与签名回归。 |
| Satochip BTC 消息卡签名 | 非生产能力 | 当前 BTC message 默认走本机助记词路径，不作为卡签名生产能力宣传。 |
| 2FA 卡签名 | 明确拒绝（`ESP_ERR_NOT_SUPPORTED`） | 检测到 `needs_2fa` 时在签名入口直接拒绝，不做半成品。 |
| TypedData/EIP-712 签名 | 非生产边界 | 没有完整结构化显示和测试向量前不能盲签。 |
| Satochip/SeedKeeper 写卡、改 PIN、重置、出厂 | 仅限测试卡维护入口 | 高风险不可逆操作，在高价值生产构建中应按边界收紧并保持二次确认。 |
| 卡片真伪证书通过宣传 | 不得宣传为已认证 | 证书/真伪菜单仅作诊断测试，未完成供应链审计认证。 |

## 当前菜单对应路径（`v0.0.7` 测试构建）

日常可测路径：

- `首页 -> 自检 -> 智能卡`
- `首页 -> 连接钱包 -> OKX / Bitget / MetaMask / Rabby / TokenPocket / imToken / Keystone -> 智能卡`
- `首页 -> 连接钱包 -> BTC -> 智能卡 -> zpub / xpub`
- `首页 -> 扫码签名 -> OKX / Bitget / MetaMask / Rabby / TokenPocket / imToken -> 智能卡`
- `首页 -> 智能卡 -> Satochip -> 信息 / 派生地址 / 公钥 / 维护`
- `首页 -> 智能卡 -> SeedKeeper -> 状态 / 列表 / 查看 / 导入 / 写入SeedKeeper / 清空SeedKeeper`

商业生产红线（不得作为普通生产功能开放或宣传）：

- `BTC PSBT 卡签名`
- `BTC 消息卡签名`
- `2FA 卡签名`（代码已拒绝 `needs_2fa`）
- `真伪已通过` 或供应链安全认证宣传

## 代码检查建议

每次出固件前运行：

```bash
rg -n "SeedKeeper|写卡|改 PIN|修改卡 PIN|重置卡|factory|unblock|2FA|PSBT 卡|BTC 卡签名|TypedData|EIP-712" main docs -S
```

检查结果必须只出现在文档边界、拒签路径、隐藏清单或开发注释中，不能出现在普通用户可点击菜单里。
