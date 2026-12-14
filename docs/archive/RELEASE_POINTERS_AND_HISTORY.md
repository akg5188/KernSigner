# 发布包指针与历史版本说明

日期：2026-12-12

本文件用于防止刷错旧包。源码、文档、GitHub Releases 与仓库内历史快照必须分开确认，刷机前请核对对应版本的 `SHA256SUMS.txt`。

## 版本指针总览

1. **最新 GitHub Release（`v0.0.7-rc1-20261212-wave43-test`，2026-12-12）**：
   - 对应提交：`d78def75f20408db97c97a72b17e7d959ffd5e8b`（Wave43，含 `zxing_qr`、OV5647 `1280x960` binning / `RAW8 800x800`、ISP pipeline controller、无 PMIC 关机保护与复位原因日志）。
   - 复现脚本：`scripts/rebuild_current_wave43.ps1` / `scripts/rebuild_current_wave43.sh`。
   - 获取方式：GitHub Releases 页面（提供 `kernsigner-full.bin`、`kernsigner.bin`、`bootloader.bin`、`partition-table.bin`、`ota_data_initial.bin`、`SHA256SUMS.txt`）。
2. **上一版仓库内已验证快照（`firmware/wave_43_20261003/`，2026-10-03）**：
   - 对应提交：`1b4bd14f6e6701cfee884e95bf21176f9a500233`（PN5180 NFC 主线 + ESP32-C6 `GPIO54` 无线关闭）。
   - 复现脚本：`scripts/rebuild_verified_wave43.sh`。
   - `kernsigner.bin` SHA256：`7c08b627af48a46f0e13cdc00759d0b539e2e5edca287c5ce71f192094659dc0`。
3. **历史开发归档（`firmware/wave_43/`，2026-05-24）**：
   - 包含早期 `kernsigner-wave43-0.0.7-rc1-untested-full.bin` 与 `kernsigner-wave43-0.0.7-rc1-untested-app.bin`，仅作历史记录保留，不对应当前源码。

## 当前规则

- 只改源码或文档不会自动更新 GitHub Releases 或仓库内预置镜像。
- 普通 `ship/shipflash` 只能生成开发测试验收包。
- 商业真钱包候选必须使用 `prodship/prodshipflash`，并且 `PRODUCTION_CHECK.txt` 与 `MANUFACTURING_READINESS.txt` 必须通过。

2026-05-24 本地复核：

- 构建：`JOBS=2 tools/signer_delivery.sh build` 通过。
- 模拟器验收：`docs/screens/delivery_20260523_175620/ACCEPTANCE_REPORT.txt`，`FINAL: PASS`。
- 单测：`./scripts/test.sh` 通过。
- 固件校验：`firmware/wave_43/SHA256SUMS.txt` 全部通过。
- OKX 桌面样本：静态图 + 1 fps 视频抽帧 `12/12 decoded`。
- 真机刷写：`/dev/ttyACM0` app-only 刷写通过，esptool 显示 `Hash of data verified`。
- 启动日志：本地 app-only 刷写后通过，屏幕、GT911 触摸、LVGL task 和背光初始化正常。

## 2026-05-20 状态

本轮对外部 `satochip-signer` 参考项目与 KernSigner 做了智能卡迁移复查、菜单收敛、安全边界文档和低风险稳定性修复。

本轮没有：

- 编译固件。
- 复制 bin 到下载目录。
- 更新 `_release/LATEST_RELEASE.txt`。
- 刷写真机。

因此，如果此时查看 `_release/LATEST_RELEASE.txt`，它可能仍指向旧交付包。旧包不包含本轮所有源码和文档改动。

## 出固件前必须记录

每次真正出包时，必须在交付包内记录：

- git commit 或工作区状态。
- 固件版本号。
- `kernsigner.bin` SHA256。
- 是否 app-only 包。
- 是否生产候选包。
- `prodcheck` 结果。
- 真机启动日志。
- 智能卡真机验收日志和截图。

没有这些记录，不要把包发给别人刷，也不要说它是正式版。
