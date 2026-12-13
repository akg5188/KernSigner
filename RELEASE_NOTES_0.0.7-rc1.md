# KernSigner 0.0.7-rc1 Release Notes

Date: 2026-12-12 (latest Wave43 update; initial 0.0.7-rc1 notes from 2026-06-02 below)
Status: development/testing release candidate (not production-audited)

## 2026-12-12 Wave43 Update (Commit `d78def75f20408db97c97a72b17e7d959ffd5e8b`)

### Code & Firmware Changes

- **ZXing-C++ QR Decoder (`components/zxing_qr`)**: Integrated ZXing-C++ alongside `zbar_qr` and `k_quirc` to improve recognition on dense, dot-matrix, and inverted Web3 QR codes; added multi-engine benchmark strategies in `tools/qr_bench`.
- **Camera & Scanner Pipeline (`main/qr/scanner.c`, `components/video/video.c`, `components/zbar_qr`, `sdkconfig.defaults`)**: Enabled OV5647 `1280x960` binning (45fps) / `RAW8 800x800` (50fps) and `CONFIG_ESP_VIDEO_ENABLE_ISP_PIPELINE_CONTROLLER=y`, and added active pixel format buffer-size tracking (`app_video_get_format()`).
- **PMIC-less Power-Off Guard & Reset Logging (`main/main.c`)**: Added boot reset reason logging (`reset_reason_name()`) and `bsp_pmic_is_available()` guards so boards without a PMIC fall back cleanly to the PIN gate instead of triggering an unexpected inactivity power-off/reboot loop.
- **Reproducible Build & Documentation**: Added pinned Wave43 rebuild scripts (`scripts/rebuild_current_wave43.ps1`, `scripts/rebuild_current_wave43.sh`) and cleaned up project-wide documentation.

### Release Binaries (ESP-IDF v5.5.4, `esp-14.2.0_20260121`)

```text
d69b8d1ec096e9d9e1c90f15d3d249e59a58c77c19c38dac19f17ff54610675a  bootloader.bin
7d60ed552a76db89fdb12118a0b3bb296991208f70002ab221cf5a8c381a4398  partition-table.bin
7d2c7ac4888bfd75cd5f56e8d61f69595121183afc81556c876732fd3782c62f  ota_data_initial.bin
914699b6865f62f89af8b67830952cd24d330b92c0028132ce38577b27115eb5  kernsigner.bin
1ca7f1f102079d6ee904dac20e7a3024c35749d072898679b21acdcf6bbf0d74  kernsigner-full.bin
```

---

## 2026-06-02 Initial 0.0.7-rc1 Notes

## Summary

This release candidate focuses on mnemonic fingerprint consistency,
SeedKeeper usability, smartcard transport work, and release-readiness checks.

Do not present this build as a production real-funds wallet release. The
production security gate is intentionally separate and currently fails until
Secure Boot, Flash Encryption, NVS encryption, debug lockdown, and clean release
provenance are completed.

## Validation

- ESP32-P4 firmware build: PASS
- App flash to `/dev/ttyACM0`: PASS
- Flash verification: PASS
- Boot log check: PASS
- Core unit tests: PASS
- Simulator UI acceptance: PASS
- Whitespace check: PASS
- Refined secret scan: no private key/API key findings

Final tested app image:

```text
build_wave_43_fresh/kernsigner.bin
SHA256: 4d023540566e76b33158ca8533083672e3bd683ffc74e805153414f1f09536a8
Size: 0x3bc300
Smallest app partition: 0x400000
Free: 0x43d00
```

Evidence files:

- Boot log: `docs/logs/boot_20260602_213912.log`
- Simulator acceptance report: `docs/screens/delivery_20260602_213305/ACCEPTANCE_REPORT.txt`

## SeedKeeper Changes

- Merged the visible SeedKeeper text/password save flow into one `Save` entry.
- Kept legacy card password entries viewable/exportable.
- Added QR export for card-stored text/password Data entries.
- Kept old internal `smartcard_seedkeeper_save_password` route as a compatibility alias to `smartcard_seedkeeper_save_secret`.
- SeedKeeper mnemonic headers now use the same mnemonic fingerprint path as the rest of the firmware.

## 2026-06-11 Wave43 Update

- Added the loaded-mnemonic backup entry back to the loaded mnemonic menu and
  routed newly created/loaded mnemonics there after confirmation.
- Added a high-contrast black/yellow punch-grid backup view.
- Added a separate `Punch Numbers` / `打孔数字` backup view. Each row shows the
  mnemonic position and only the punch weights to mark, such as `01 0`,
  `04 1 2`, or `12 1 2 4 8 16 32 64 128 256 512`. It does not show mnemonic
  words and does not show the 0-2047 word index.
- The punch-number view uses larger rows and automatically wraps long punch
  weight lists instead of squeezing them into one small line.
- Verified by simulator menu acceptance and flashed on `/dev/ttyACM0`.

## Mnemonic Fingerprint Policy

Mnemonic fingerprint display is based on:

```text
BIP39 mnemonic -> seed with empty passphrase -> BIP32 master fingerprint
```

This is intended to keep the same mnemonic fingerprint stable across KernSigner
views and compatible wallet checks that use the same BIP39/BIP32 convention.

## WiFi 和蓝牙关闭处理

本固件用于 Wave43 的极端无线关闭方案：

- ESP32-C6 wireless companion 在 bootloader 启动早期即通过 GPIO54 保持 disabled。
- bootloader hook 和主固件 App 都包含无线关闭处理。
- 主固件不启用 WiFi / 蓝牙连接功能。
- PN532 已禁用，NFC 默认使用 PN5180。
- 这是“不改硬件、不启用 Secure Boot + Flash Encryption”前提下的固件级极端关闭方案。

注意：如果只刷 `kernsigner.bin`，只会更新主固件 App；如需确保
bootloader 级无线关闭也写入设备，请使用完整刷机包刷入 `bootloader.bin`、
`partition-table.bin`、`ota_data_initial.bin` 和 `kernsigner.bin`。

## Production Gate

`tools/signer_delivery.sh prodcheck` currently fails because the development
build is not configured as a locked production wallet. Known blockers include:

- `CONFIG_SECURE_BOOT` is not enabled.
- `CONFIG_FLASH_ENCRYPTION_ENABLED` is not enabled.
- `CONFIG_NVS_ENCRYPTION` is not enabled.
- `CONFIG_KSIG_PRODUCTION_REQUIRE_PIN_HMAC` is not enabled.
- Debug/console paths are not fully disabled.
- Watchdog panic policy is not fully production-locked.
- Git worktree is not clean and committed.

Only a package built with the production flow and a passing production gate
should be described as a commercial real-funds wallet release.
