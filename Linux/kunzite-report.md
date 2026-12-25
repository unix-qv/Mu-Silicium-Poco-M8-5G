# kunzite Linux check

- Kernel: 7.3.11 (vanilla mainline + `pm6450` RPMh LDO11/LDO14 entry)
- OS: postmarketOS v25.06 Phosh (RAM boot via Mu-Silicium)
- Date: 2026-12-25

| Feature | State | Info |
|:--|:--:|:--|
| Display | ✅ | `simpledrm` 1080×2392 @ 60 Hz |
| Backlight | ✅ | AMOLED DCS `0x51` via DSI0 (`0x0AE94000`, 6G v2.6) + Phosh top-bar slider |
| Touchscreen | ✅ | FocalTech FT3683G/FT5672 (`kunzite-inputd`) & Goodix GT9916K (`kunzite-inputd-goodix`, `goodix,brl-d` Berlin-D SPI, `0x10308`) — both hardware-verified |
| Side Buttons | ✅ | `KEY_POWER`, `KEY_VOLUMEDOWN` (PMIC PON `0x01300`), `KEY_VOLUMEUP` (PM6450 GPIO1 `0x18800`) |
| USB | ✅ | `dwc3` peripheral (`a600000.usb`), CDC NCM network + SSH (`172.16.42.1`) |
| Wi-Fi | ✅ | Native `wlan0` — WCN3990 `ath10k_snoc` + `WPSS` (`adrastea/wpss.mdt` + `bd17glt.bin`), 2.4 & 5 GHz VHT 80 MHz (verified live up to 390 Mbit/s) |
| Battery / Charging | ✅ | `mpc8011b` fuel gauge (I2C `0x55` on GPIO 32/33) + `PM7250B` SCHG + Phosh UPower top bar |
| LEDs / Torch | ✅ | `PM6150L` SPMI `0x5D300` hardware flash torch (`kunzite-hwctl torch on/off`) |
| CPU | ✅ | 8 cores (`4× A55 + 4× A78`), `aarch64` (`phoc`/`phosh`/`firefox` pinned to A78 `cpu4-7`) |
| Bluetooth | ❌ | WCN3990 BT not yet wired |
| Audio | ❌ | no ALSA card (ADSP not yet wired) |
| Cameras | ❌ | no v4l2 |
| Modem / SIM | ❌ | no MPSS node |
| GPU | ❌ | software rendering (Adreno 710 / GMU not yet wired) |
| Internal Storage | ❌ | no UFS block device in Linux (works in UEFI) |
| Thermal | ❌ | none |
| Sensors | ❌ | none |

Note: Hardware features marked `✅` above have been functionally verified on real POCO M8 5G (`kunzite`) hardware across both FocalTech FT3683G/FT5672 and Goodix GT9916K panels, and on both Android 16 and Android 17 bootloaders (`boot_img_hdr v2`, 4096-byte pages, `text_offset=0`).
