# Roadmap

KernSigner is currently a test-funds validation build (`0.0.7`) for the Waveshare ESP32-P4-WiFi6-Touch-LCD-4.3 (`wave_43`).

## Completed in 0.0.7 (Software Hardening, Unlocked Hardware)

- **KEF hardening**: `kef_encrypt()` restricted to AEAD AES-256-GCM; legacy non-AEAD decrypt disabled by default (`CONFIG_KSIG_KEF_ALLOW_LEGACY_DECRYPT=n`); constant-time PKCS7 padding verification before unpadding; envelope length bound enforced.
- **Satochip 2FA rejection**: `smartcard_satochip_sign_evm_digest()` and `smartcard_satochip_sign_digest_batch()` reject `needs_2fa` cards with `ESP_ERR_NOT_SUPPORTED`.
- **Web3/EVM tx validation**: `main/pages/scan/scan.c` renders Nonce, Gas limit, Gas price / Max fee / Priority fee, calldata method summary, unlimited `ERC20 approve` warnings, and blocks signing when `!tx.valid`.
- **PN5180 & Satochip batch fixes**: RF field reset on probe entry, accurate ISO-DEP chaining, pubkey pre-checks, session/PIN error preservation, and silent panic reboot (`CONFIG_ESP_SYSTEM_PANIC_SILENT_REBOOT=y`).
- **Documentation cleanup**: Archived historical reviews/handovers under `docs/archive/` and consolidated `docs/README.md` around active guides.

## Production Gates (Deferred Until Hardware Lock)

- Overlay `sdkconfig.defaults.high_value` (Secure Boot v2, Flash Encryption, NVS Encryption, `CONFIG_KSIG_PRODUCTION_REQUIRE_PIN_HMAC`, `CONFIG_ESP_CONSOLE_NONE`, `CONFIG_ESP_CONSOLE_SECONDARY_NONE`).
- Pass `tools/signer_production_check.sh` and `tools/signer_delivery.sh prodship` from a clean Git tree.
- Re-run host unit tests (`scripts/test.sh`) in a `gcc`-equipped environment (Linux/WSL/MSYS2) and complete full real-device security regression on `wave_43`.
- Keep TypedData/EIP-712, 2FA card flows, and SeedKeeper maintenance out of production custody claims until independently audited.
