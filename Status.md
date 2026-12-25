| Symbol | Meaning     |
|:------:|:-----------:|
| ✅     | Working     |
| ⚠️     | Problematic |
| ❌     | Not Working |
| ❔     | Unknown     |

## Poco M8 5G

<img align="right" src="Resources/Pictures/Poco-M8-5G.png" width="250" alt="Preview">

**State:** Active <br>
**Codename:** kunzite

**Contributors:** [unix-qv](https://github.com/unix-qv/)

### UEFI Status

| Feature            | Description | State |
|:-------------------|:------------|:-----:|
| Display            | SimpleFbDxe (1080×2392) | ✅    |
| Internal Storage   | UFSDxe (512 GB UFS) | ✅    |
| Side Buttons       | Vol+/Vol− + Power=Enter | ✅    |
| USB Host Mode      | No 5V VBUS boost in UEFI | ❌    |
| USB Device Mode    | UsbfnDwc3 / Mass Storage | ✅    |
| USB Power Delivery |             | ❔    |
| Mass Storage       | Qualcomm MMC Storage (509 GB) | ✅    |
| Windows Boot       | WinPE boots | ⚠️    |
| Linux Boot         | See Linux Status below | ✅    |

<table>
<tr>
<td valign="top">

**Linux**

| Feature            | State |
|:-------------------|:-----:|
| Display            | ✅    |
| Backlight          | ✅    |
| Touchscreen        | ✅    |
| Side Buttons       | ✅    |
| USB / SSH          | ✅    |
| Wi-Fi (2.4/5 GHz)  | ✅    |
| Battery / Charging | ✅    |
| Torch (LED)        | ✅    |
| Bluetooth          | ❌    |
| Audio              | ❌    |
| Cameras            | ❌    |
| Modem / SIM        | ❌    |
| GPU                | ❌    |

</td>
<td valign="top">

**Windows (WinPE)**

| Feature          | State |
|:-----------------|:-----:|
| Boot             | ⚠️    |
| Display          | ✅    |
| Touchscreen      | ✅    |
| Internal Storage | ⚠️    |
| USB              | ✅    |
| Wi-Fi            | ❔    |
| GPU              | ❔    |

</td>
</tr>
</table>
