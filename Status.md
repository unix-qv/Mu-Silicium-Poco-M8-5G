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
| Display            |             | ✅    |
| Internal Storage   |             | ⚠️    |
| Side Buttons       |             | ✅    |
| USB Host Mode      |             | ❌    |
| USB Device Mode    |             | ❔    |
| USB Power Delivery |             | ❔    |
| Mass Storage       |             | ❔    |
| Windows Boot       | WinPE boots | ⚠️    |
| Linux Boot         | See Linux Status below | ✅    |

<table>
<tr>
<td valign="top">

### Linux Status

Tested: postmarketOS (Plasma Mobile), kernel 6.12 and Debian (XFCE), kernel 6.6.

| Feature       | Description | State |
|:--------------|:------------|:-----:|
| Display       |             | ✅    |
| Touchscreen   |             | ✅    |
| USB / SSH     |             | ❔    |
| Wi-Fi         |             | ❔    |
| Bluetooth     |             | ❔    |
| Audio         |             | ❔    |
| Cameras       |             | ❔    |
| Modem / SIM   |             | ❔    |
| GPU           |             | ❔    |

</td>
<td valign="top">

### Windows Status

Tested: WinPE (RAM boot, see [WinPE/](WinPE/README.md)).

| Feature          | Description                                              | State |
|:-----------------|:---------------------------------------------------------|:-----:|
| Boot             | WinPE boots                                              | ⚠️    |
| Display          |                                                          | ✅    |
| Touchscreen      |                                                          | ✅    |
| Internal Storage | 512 GB userdata and partitions are detected, not written | ⚠️    |
| USB              | Screenshots over USB                                     | ✅    |
| Wi-Fi            |                                                          | ❔    |
| GPU              |                                                          | ❔    |

</td>
</tr>
</table>
