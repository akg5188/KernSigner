# Untested Firmware Notice

All prebuilt Wave43 firmware binaries in this repository and on GitHub Releases are **test-funds validation snapshots**, not audited production wallet releases.

Do not use these builds with real funds.

Firmware locations and status:

- **Latest GitHub Release (`2026-12-12`, commit `d78def7`)**: built with `zxing_qr`, updated OV5647 `1280x960` binning / `RAW8 800x800` camera defaults, ISP pipeline controller, and PMIC-less power-off guard. See GitHub Releases for `kernsigner.bin`, `kernsigner-full.bin`, and `SHA256SUMS.txt`.
- **Previous verified snapshot (`2026-10-03`, commit `1b4bd14f`)**: stored in `firmware/wave_43_20261003/` (`kernsigner-full.bin`, `kernsigner.bin`, `SHA256SUMS.txt`). Full erase/flash and boot log verified on Wave43 hardware.
- **Historical archive (`2026-05-23` / `2026-05-24`)**: stored in `firmware/wave_43/` (`kernsigner-wave43-0.0.7-rc1-untested-full.bin`, `kernsigner-wave43-0.0.7-rc1-untested-app.bin`). Kept for reference only; does not match the current source tree.
- UI and firmware build completed locally.
- Simulator delivery acceptance passed with 151 pages, 299 screenshots, zero missing glyphs, and zero button-interaction failures.
- App-only real-device flashing for this exact snapshot passed on `/dev/ttyACM0`.
- Boot-log capture passed: display, GT911 touch, LVGL task, and LCD backlight initialization were observed.
- Full image is provided for first-time flashing, but full-image flashing still requires user-side verification if used on a blank or unknown board.
- Full commercial wallet/security audit is not complete.
- Smart-card and Web3 flows require continued real-device regression.

Use this repository as source code and test firmware for development only.
