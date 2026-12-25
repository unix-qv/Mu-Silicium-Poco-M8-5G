# Mu-Silicium for POCO M8 5G (kunzite)

Experimental RAM bring-up. This is a UEFI target, without a Windows payload. No installation or flashing is intended. Use only with the tested hardware. The first release build was accepted by stock fastboot and left a black screen. This did not demonstrate DXE or Windows startup.

The platform uses the upstream garnet package as a structural reference. The SM6475 variant of Netrani uses the kunzite device tree, 1080 x 2392 display at 0xB8000000 and GICD/GICR at 0x17200000/0x17260000. The map reserves the 33 fixed no-map ranges from the local DT. It retains a conservative larger PIL reservation and divides the stock 4 MiB FD allocation into a 1 MiB reservation and 3 MiB Mu FD. Dynamic reservations and the driver dependencies still need hardware validation.

## Reproduce

Use the Project-Silicium/Mu-Silicium revision 08427148f2f344615b0106922aefdfaea6f1269c. Initialize the pinned Mu_Basecore and other upstream dependencies first, then overlay this archive on the checkout. Apply the DXE logging patch with git -C Mu_Basecore apply ../kunzite-dxe.patch. The private Device-Binaries submodule is not used by this profile. Use the project's Building.md instructions for the toolchain. On Windows enable long paths in the Git process used for the recursive dependencies. A separate local virtual environment with pip-requirements.txt was used.

Supply Resources/DTBs/kunzite.dtb from hakios-sm6475/devices/parrot/prebuilt/device-tree.dtb. The firmware and device tree are intentionally excluded from this source overlay. Only for the optional vendor profile and vendor checks, generate the private modules with the tested stock kunzite uefi.elf. The extraction tool checks the exact input hash. Only local firmware files are read.

```powershell
# Optional vendor checks
python kunzite_fw.py PATH_TO_STOCK_UEFI_ELF
python check_kunzite.py audit-kunzite-reserved-memory.py PATH_TO_KUNZITE_DTS
$env:KUNZITE_RAM_TRACE='1'
python build_uefi.py -d kunzite
python verify_kunzite_image.py
```

The boot shim trace switch is for this test target only. The device package also sets the C trace flag. The diagnostic build keeps the inherited display mapping. Bands are numbered from the top, starting at 1. The first two are white and the rest alternate white and green.

1. BootShim entry
2. FD copy done
3. SEC C entry
4. Before PlatformInitialize
5. Before InitializeMemory
6. Memory initialized
7. Platform HOBs built
8. Firmware volume decompressed, about to load DXE
9. SimpleFb callback entered
10. About to install GOP

Display clearing may erase earlier bands. A missing band alone cannot identify a fault. The first-stage profile omits the native UFS, SDCC and USB mass-storage export drivers, uses SimpleFb, and does not include a kunzite Windows ACPI package. Enabling the upstream Netrani errata configuration does not prove that the NT bug check is resolved.

## Device results

The second build displayed all eight early bands through firmware volume decompression. The next profile moves SimpleFb immediately after PCD and adds a live LOAD / START / DONE / ERROR line in DXE. The last visible phase is a checkpoint, not proof that the named module caused the fault. The DXE name table uses the first 32 bits of each file GUID from the current FV map.
The third build reached START PMICDXELA. The fourth adds AcpiTableDxe before PmicDxeLa, because the stock driver's DEPEX requires the ACPI SDT protocol. This provides the protocol only. No kunzite-specific Windows ACPI tables are included yet.

The fourth build stopped at the same START PMICDXELA marker. The current RAM profile uses RamAPRIORI.inc and RamDXE.inc, with no vendor binaries or vendor raw sections. It can be built without the optional extraction step. It is for brief display and boot diagnostics. It has no charging control, phone key driver or storage access. Do not rely on it for charging or leave it running unattended.
Hardware milestone: the user saw the Mu-Silicium logo on POCO M8 5G with this minimal RAM profile. The exact tested image is 1101824 bytes, SHA-256 `e733446e9822bbd2cd2135c50570ce1b7f61089190c9435a6d8b753f50e26bd5` (available in Releases). The unpacked FV contained none of the 50 extracted vendor driver GUIDs. This does not isolate a single faulty driver. The active boot DTB comes from the local HakiOS checkout (`749e5d5`).

### Subsequent milestones & fixes

- **RAM receiver & OS bring-up:** Using the `kunzite-gic-access.img` RAM receiver (`KZEFIRAM01`) and repacked `mu.efi`:
  - **WinPE ARM64** boots from RAM with working display, touchscreen, USB screenshots, and 512 GB UFS partition detection (see [WinPE/README.md](WinPE/README.md)).
  - **Linux** (postmarketOS v25.06 Phosh, Plasma Mobile, and Debian Trixie) boots from RAM on both **Android 16 & Android 17** firmware (`boot_img_hdr v2`, 4096-byte pages, `text_offset = 0x0`) on vanilla mainline **Linux 7.3.11** with working `simpledrm` AMOLED display (`1080×2392`), both **FocalTech FT3683G/FT5672** (`kunzite-inputd`) and **Goodix GT9916K Berlin-D SPI** (`kunzite-inputd-goodix`, hardware-verified at `touch_data_addr=0x10308`) touchscreens, all 3 side buttons (`Power`, `Vol+`, `Vol-`), **native 2.4/5 GHz Wi-Fi** (Qualcomm WCN3990 `ath10k_snoc` + `qcom_q6v5_pas` WPSS using `adrastea/wpss.mdt` + calibrated `bd17glt.bin`, `apps-smmu`, `qcom_scm`, `cmd-db`, `smem`, `ipcc`, `aoss-qmp`, `smp2p`, `rpmh-rsc` + `rpmhpd` + `pm6450`/`pm6150l` RPMh regulators — DTS in [Linux/kunzite-wifi.dts](Linux/kunzite-wifi.dts)), native Phosh brightness slider (`DSI0` 6G v2.6 DCS `0x51`), hardware LED torch (`PM6150L` SPMI `0x5D300`), live battery % & charging (`mpc8011b` bit-banged I2C GPIO 32/33 + `PM7250B` + UPower), BIG Cortex-A78 UI pinning (`cpu4-7`), and USB CDC NCM / SSH (see [Linux/kunzite-report.md](Linux/kunzite-report.md)).
- **Full vendor Mu-Silicium UEFI bring-up (verified on hardware in both `DEBUG` and `RELEASE` RAM boots):**
  - Switched `kunzite.dsc` default to `USE_RAM_PROFILE = 0` and `KUNZITE_RAM_TRACE = 0` (so `NetraniPkg`'s `ArmSmmuDetach` runs and detaches stale ABL SMMU contexts such as UFS stream `0x20` while preserving MDP display streams `0x800, 0x801, 0x804, 0xC01`).
  - Enabled `UFSDxe.inf`, `SdccDxe.inf`, and `UsbMsdDxe.inf` in `DXE.inc` / `APRIORI.inc` (matching upstream `garnetPkg`).
  - Encoded 5 hardware-verified binary/config fixes automatically inside `kunzite_fw.py` (strictly checked against stock `uefi.elf` SHA-256 `1d6932dc...`; no proprietary binaries are committed to git):
    1. **`SPMIDxe.efi` (`0x3774` → `0x7600`):** Skip SPMI writes to slave 8 or non-owner EE, fixing the XPU `Synchronous external abort` at `0x0C73E008` (in `PmicDxeLa`) and `0x0C73D008` (in `BdsDxe → PmicDxe`).
    2. **`PmicDxeLa.efi` (`0x163c`):** Bypass Xiaomi's PM7250B/MPC8011B ADC battery check (`mov w0, #0`) that otherwise fails with `adc_read error` / `EFI_DEVICE_ERROR` when chainloaded.
    3. **`UFSDxe.efi` (`0x9960` → `0x1b1f0`):** Send SCSI `START STOP UNIT` (`ACTIVE = 1`) before `TEST UNIT READY` in `ufs_open`, waking the 512 GB UFS chip from ABL's sleep state (fixes SCSI Sense `02/04/02` / `ufs_error_log: 28b`).
    4. **`ButtonsDxe.efi` (`0x3b7c` → `b 0x3b50`):** Map the Power button (`KEY_PWR`) from `SCAN_SUSPEND (0x102)` to `CHAR_CARRIAGE_RETURN (0x0D)` so Power acts as Enter in Project Mu's Boot Manager Menu.
    5. **`uefipil.cfg`:** Comment out `ABL` under `[AUTO]` (`#ABL`) so `PILDxe` does not panic when chainloaded.
  - **Hardware result:** Clean `RELEASE` build (`1,701,888` bytes) boots via `fastboot boot` straight to the Project Silicium logo, enters Boot Manager via **Volume Up**, navigates with **Volume Up/Down** and selects with **Power**, initializes the 512 GB UFS drive, and exposes **USB Mass Storage** (`USB\VID_05C6&PID_F000`, `Qualcomm MMC Storage`, 509 GB online in Windows). USB Host Mode (OTG flash drive in UEFI) does not power 5V VBUS, matching upstream `garnet`.
