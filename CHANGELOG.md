# Changelog

## [Unreleased]

## [0.0.7] - 2026-12-14

### Changed
- Promoted firmware version from `0.0.7-rc1` to `0.0.7` (unlocked development/field-test release without irreversible eFuse/flash-lock provisioning).
- Restricted `kef_encrypt()` in `main/core/kef.c` to AEAD AES-256-GCM (`KEF_V20_GCM_E4` / `KEF_V21_GCM_Z_E4`), added `CONFIG_KSIG_KEF_ALLOW_LEGACY_DECRYPT` (default `n`), enforced `dec_len <= KEF_MAX_ENVELOPE_LEN`, and fixed `PAD_PKCS7` verification order with constant-time padding checks before unpadding.
- Rejected 2FA-enabled Satochip cards (`session.status.needs_2fa`) with `ESP_ERR_NOT_SUPPORTED` in `smartcard_satochip_sign_evm_digest()` and `smartcard_satochip_sign_digest_batch()`.
- Enhanced Web3/EVM transaction validation in `main/pages/scan/scan.c` to display Nonce, Gas limit, Gas price / Max fee / Priority fee, calldata method summary, unlimited `ERC20 approve` (`>= 2^128`) warnings, and block/hide signing when `!tx.valid`.
- Removed unused `EMBED_TXTFILES` certificate blobs (including `test-ca.cert` and `test-subca-satochip.cert`) from `main/CMakeLists.txt` and gated test-CA diagnostic recognition behind `CONFIG_KSIG_SATOCHIP_ALLOW_TEST_CA_DIAGNOSTIC` (disabled by default).
- Enabled software-only release hardening in `sdkconfig.defaults` (`CONFIG_ESP_SYSTEM_PANIC_SILENT_REBOOT=y`, `CONFIG_ESP_TASK_WDT_PANIC=y`, `CONFIG_BOOTLOADER_LOG_LEVEL_WARN=y`, `CONFIG_LOG_DEFAULT_LEVEL_WARN=y`) while keeping USB/UART flashing unlocked.

### Fixed
- Improved `psbt_sign_with_satochip()` and `smartcard_satochip_sign_digest_batch()` to pre-check expected compressed pubkeys before issuing card signing APDUs, invalidate cached key slots on card error, and preserve session/PIN-level errors instead of overwriting them per input.
- Hardened `smartcard_pn5180.c` with RF field reset on every probe entry (preventing Layer-4 card lockouts across back-to-back NFC sessions), accurate ISO-DEP chained response block-number tracking, `DMA_ATTR` zeroed SPI transfer buffers, `BUSY` rising-edge timing guard, WDT-friendly busy waits, frame-mode state resets, and a 30 ms ISO14443A polling timeout.
- Guarded `back_button_cb()` in `main/pages/scan/scan.c` while a BTC smartcard signing task is running.

## [0.0.7-rc1-20261212] - 2026-12-12

### Added
- Added `components/zxing_qr` (ZXing-C++ QR decoder component) alongside `zbar_qr` and `k_quirc`, plus multi-engine benchmark strategies in `tools/qr_bench`.
- Added boot reset reason logging and PMIC-less inactivity power-off guard in `main/main.c` (`bsp_pmic_is_available()` check so boards without a PMIC fall back cleanly to the PIN gate).
- Added cross-platform pinned Wave43 reproducible build scripts (`scripts/rebuild_current_wave43.ps1` and `scripts/rebuild_current_wave43.sh`).

### Changed
- Updated `main/qr/scanner.c`, `components/video/video.c`, `components/zbar_qr`, and `sdkconfig.defaults` to enable OV5647 `1280x960` binning (`45fps`) / `RAW8 800x800` (`50fps`) and `CONFIG_ESP_VIDEO_ENABLE_ISP_PIPELINE_CONTROLLER=y`, with active pixel format buffer-size tracking.
- Consolidated and standardized project documentation (`README.md`, `docs/`, `CHANGELOG.md`, release notes) to remove stale local paths and align firmware download/flashing instructions with GitHub Releases.

## [0.0.7-rc1-20261003] - 2026-10-03

### Added
- Added `firmware/wave_43_20261003/` verified test images (`kernsigner.bin`, `kernsigner-full.bin`, `bootloader.bin`, `partition-table.bin`, `ota_data_initial.bin`) and `scripts/rebuild_verified_wave43.sh` for byte-for-byte verification.

### Changed
- Switched primary smart-card NFC transport to PN5180 over SPI with USB CCID as fallback, and disabled PN532 from the active firmware path.
- Added early bootloader and app-level ESP32-C6 wireless companion hold-disabled control on `GPIO54`.

## [0.0.7-rc1] - 2026-05-22

### Added
- Included untested `wave_43` full and app-only firmware images under `firmware/wave_43/`.
- Added KernSigner Chinese user guides, troubleshooting guides, firmware flashing guide, and documentation coverage map.
- Added Satochip/SeedKeeper test-card operation guides, powered-OTG notes, and smart-card release boundaries.

### Changed
- Renamed delivery tooling and documentation around `tools/signer_delivery.sh` and `tools/signer_production_check.sh`.
- Clarified that this repository is a test-funds validation build, not an audited production custody wallet.

### Known Boundaries
- Secure Boot, Flash Encryption, NVS encryption, debug-port closure, release provenance, and full real-device regression remain production gates.
- TypedData/EIP-712, Satochip BTC PSBT/card message signing, 2FA, and card authenticity flows must not be marketed as production-ready.

## [0.0.6] - 2026-04-25

### Changed
- Address scan: progress dialog during sweep; per-round batch raised from 50 to 100
- Compact keypad layout on wave_35
- `just`: isolated per-board build dirs (`build_<board>/`); new `submodules` command
- CI runs on every commit of a PR
- Updated cUR submodule

### Fixed
- Camera luminance pulsing (disable ESP32-P4 ISP AE loop; widen OV5647 stable band)
- Scanner settings overlay caused white flashes on wave_5
- Focus-motor V4L2 probe spammed logs on boards without DW9714
- Splash screen artifact on warm reset (stale framebuffer)
- Wallet settings: Apply button cropped; pending edits preserved across descriptor manager trip
- PIN error modal disappearing on mismatch / wrong PIN
- PIN anti-phishing reveal hidden behind keyboard on wave_35; now requires explicit Continue
- Derivation path parser rejects `H` as hardened marker

## [0.0.5] - 2026-04-16

### Added
- Support for Waveshare ESP32-P4-WiFi6-Touch-LCD-5 (wave_5, 720x1280 MIPI DSI)

### Changed
- Updated k_quirc submodule
- Mnemonic storage: show name/ID after saving; larger delete button

### Fixed
- Entropy capture camera preview too zoomed in on small displays; uses PPA downscale instead of center crop
- KEF encrypt strength label overlapping keypad on wave_35

## [0.0.4] - 2026-04-13

### Fixed
- Scanner PPA Q4.4 quantization
- Screen rotation, not working with lvgl_adapter, was removed
- Dice rolls label overflowing the keypad on wave_35; truncates with "..." indicator when full

## [0.0.3] - 2026-04-13

### Added
- Multi-device support: Waveshare ESP32-P4-WiFi6-Touch-LCD-3.5 (wave_35, 320x480 SPI)
- Linux simulator with V4L2 webcam support for QR scanning and entropy capture
- PMIC support (AXP2101) with battery level indicator and power-off
- Camera settings overlay with adjustable exposure, focus, and autofocus controls
- Persistent camera AE target and focus position (NVS)
- CI jobs for automated builds
- BIP32 derivation path parser tests

### Changed
- Upgraded camera resolution to 1280x960
- Improved QR decoder performance; max QR version raised to 25
- Migrated wave_4b BSP to esp_lv_adapter and trimmed display API
- Bumped ESP-IDF to early 6.1 with relevant bugfixes
- Gated dev tools behind build configuration
- Addresses page: replaced Receive/Change toggle with dropdown
- Added processing dialog during PSBT signing
- Larger button surfaces on UI

### Fixed
- QR alignment pattern detection: use centroid instead of region seed
- BIP32 derivation path parsing
- Dialog titles better fit within bounds
- Watchdog timeout increased to accommodate PIN PBKDF2 processing
- Simulator PIN behavior aligned with device
- Correct BTN_COUNT macro calculation in keyboard

## [0.0.2]

### Added
- OTA-ready partition table (factory + dual OTA slots, 16MB flash)
- Message signing (prove address ownership)
- Smart Scanner: unified scan on home page handles PSBTs, messages, addresses, descriptors, and mnemonics
- Display rotation setting (0/90/180/270) with PPA hardware counter-rotation for camera
- PPA-accelerated bilinear downscaling for QR decoding
- Blue Wallet multisig descriptor parsing

### Changed
- Migrated to ESP-IDF v6.0
- Replaced local ST7703 fork with upstream Espressif component v2.0.2
- Larger button surfaces for improved UX
- Code quality improvements (cppcheck, clang-tidy)
