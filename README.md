# Mu-Silicium — POCO M8 5G (`kunzite`) [Unofficial]

Unofficial [Project Silicium / Mu-Silicium](https://github.com/Project-Silicium/Mu-Silicium) UEFI port for the **Xiaomi POCO M8 5G** (`kunzite`, Qualcomm SM6475 / Snapdragon 6 Gen 3).

> [!WARNING]
> This is an **unofficial** experimental RAM-boot port and is not affiliated with Project Silicium. Use at your own risk. Nothing in the provided RAM-boot scripts flashes partitions, but improper flashing can brick your device.

## Status & Reports

- Full feature table: [Status.md](Status.md)
- Linux hardware check script, mainline 7.3.11 report & `.config`: [Linux/](Linux/README.md) ([kunzite-report.md](Linux/kunzite-report.md))
- Prebuilt RAM logo test image: [Releases](https://github.com/unix-qv/Mu-Silicium-Poco-M8-5G/releases)

## Sources (Overlay)

This repository is a source **overlay** for [Project-Silicium/Mu-Silicium](https://github.com/Project-Silicium/Mu-Silicium) (pinned revision `08427148f2f344615b0106922aefdfaea6f1269c`).

- Build & reproduce instructions: [KUNZITE.md](KUNZITE.md)
- Device tree (`kunzite.dtb`) reference: [hakios-sm6475](https://github.com/unix-qv/hakios-sm6475)

## Booting (100% in RAM)

- **Full Mu-Silicium UEFI (RAM boot):** Boots to the Project Silicium logo and UEFI Boot Manager (**Volume Up** to enter, **Power** to select) with working display, 512 GB UFS (`UFSDxe`), and USB Mass Storage (`Qualcomm MMC Storage`). Extract & auto-patch vendor drivers locally from stock `uefi.elf` via `kunzite_fw.py` (see [KUNZITE.md](KUNZITE.md)).
- **Windows PE ARM64:** scripts, `kunzite-gic-access.img` receiver (`KZEFIRAM01`), and USB screenshot tool are in [WinPE/](WinPE/README.md). Touch works and internal 512 GB storage partitions are detected (read-only tested; `mu.efi` is not distributed in git).
- **Linux (postmarketOS v25.06 Phosh / Debian):** boots in RAM (compatible with both **Android 16 & Android 17** bootloaders via `boot_img_hdr v2` 4096-byte page `kunzite-gic-access.img`) + repacked `mu.efi` with vanilla mainline **Linux 7.3.11** (config in [Linux/config-7.3.11](Linux/config-7.3.11), DTS in [Linux/kunzite-wifi.dts](Linux/kunzite-wifi.dts)). Working: **native 2.4/5 GHz Wi-Fi** (Qualcomm WCN3990 `ath10k_snoc` + `WPSS`), `simpledrm` AMOLED display (`1080×2392`) with native Phosh brightness slider (`DSI0 DCS 0x51`), touchscreen (**FocalTech FT3683G/FT5672** & **Goodix GT9916K** Berlin-D SPI — both hardware-verified!), all 3 side buttons (`Power`, `Vol+`, `Vol-`), hardware LED torch (`PM6150L`), live battery % & charging (`mpc8011b` + `PM7250B`), and USB CDC NCM / SSH.
