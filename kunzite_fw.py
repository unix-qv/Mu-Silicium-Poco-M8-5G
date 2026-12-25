from pathlib import Path
import zlib, struct, uuid, re, sys, hashlib

EXPECTED_SHA256 = '1d6932dc34952f22c5409afaae82506421f92b4b7067e28687032cc7601d3ff8'

# Verified ARM64 hardware patches for chainloaded Mu-Silicium UEFI on kunzite (stock uefi.elf):
# 1) SPMIDxe.efi: skip SPMI writes to slave 8 or non-owner EE (prevents XPU external abort at 0x0C73E008 / 0x0C73D008)
SPMI_GUARD_OFF = 0x7600
SPMI_GUARD_BIN = bytes.fromhex(
    'e81240f98a3c4092cb0080524a210b9b4c0140398c1100129f210071c0000054'
    '4b0540396b1100126c1c00127f010c6b80000054070200b90000805218f1ff17'
    'e84240394df0ff17'
)
# 2) UFSDxe.efi: wake UFS from ABL sleep via ufs_scsi_start_stop_unit(x19, ACTIVE=1) before ufs_scsi_unit_rdy(x19)
UFS_WAKE_OFF = 0x1B1F0
UFS_WAKE_BIN = bytes.fromhex('fd7bbfa921008052bdbeff97e00313aa6ebeff97fd7bc1a8c0035fd6')


def volumes(b):
 for m in re.finditer(b'\x1f\x8b\x08', b):
  try:
   d = zlib.decompress(b[m.start():], 31)[8:]
  except zlib.error:
   continue
  if d[40:44] != b'_FVH':
   continue
  assert len(d) == int.from_bytes(d[32:40], 'little')
  yield d


def files(d):
 i = int.from_bytes(d[48:50], 'little')
 while i + 24 <= len(d):
  f = d[i:i + 24]
  if f == b'\xff' * 24:
   break
  n = int.from_bytes(f[20:23], 'little')
  assert n >= 24 and i + n <= len(d)
  if f[18] not in (0xf0, 1):
   s = {}
   j = i + 24
   while j + 4 <= i + n:
    l = int.from_bytes(d[j:j + 3], 'little')
    assert l >= 4 and j + l <= i + n, (hex(j), l)
    s[d[j + 3]] = d[j + 4:j + l]
    j += (l + 3) & ~3
   name = s.get(21, b'').decode('utf-16le').strip('\0')
   if name:
    yield name, str(uuid.UUID(bytes_le=f[:16])).upper(), s
  i += (n + 7) & ~7


def apply_hardware_patches(root):
 # 1) uefipil.cfg: disable AUTO ABL load so PILDxe does not panic when chainloaded
 pil_cfg = root / 'Private/RawFiles/uefipil.cfg'
 pil_txt = pil_cfg.read_text()
 pil_new, cnt = re.subn(r'(\[AUTO\]\r?\n)ABL\b', r'\1#ABL', pil_txt, count=1)
 assert cnt == 1, 'Expected [AUTO] ABL entry in uefipil.cfg'
 pil_cfg.write_text(pil_new)

 # 2) SPMIDxe.efi: guard slave-8 / non-owner SPMI writes
 spmi_p = root / 'Private/QcomPkg/Drivers/SPMIDxe/SPMIDxe.efi'
 sb = bytearray(spmi_p.read_bytes())
 assert sb[0x3774:0x3778] == bytes.fromhex('e8424039')
 assert sb[SPMI_GUARD_OFF:SPMI_GUARD_OFF + len(SPMI_GUARD_BIN)] == b'\x00' * len(SPMI_GUARD_BIN)
 sb[SPMI_GUARD_OFF:SPMI_GUARD_OFF + len(SPMI_GUARD_BIN)] = SPMI_GUARD_BIN
 sb[0x3774:0x3778] = bytes.fromhex('a30f0014')  # b 0x7600
 spmi_p.write_bytes(sb)

 # 3) PmicDxeLa.efi: skip failing Xiaomi PM7250B/MPC8011B ADC battery check (returns EFI_DEVICE_ERROR in chainload)
 pmic_p = root / 'Private/QcomPkg/Drivers/PmicDxe/PmicDxeLa.efi'
 pb = bytearray(pmic_p.read_bytes())
 assert pb[0x163c:0x1640] == bytes.fromhex('88460094')
 pb[0x163c:0x1640] = bytes.fromhex('00008052')  # mov w0, #0
 pmic_p.write_bytes(pb)

 # 4) UFSDxe.efi: send SCSI START STOP UNIT (ACTIVE=1) before TEST UNIT READY to wake UFS from ABL sleep
 ufs_p = root / 'Private/QcomPkg/Drivers/UFSDxe/UFSDxe.efi'
 ub = bytearray(ufs_p.read_bytes())
 assert ub[0x9960:0x9964] == bytes.fromhex('96040094')
 assert ub[UFS_WAKE_OFF:UFS_WAKE_OFF + len(UFS_WAKE_BIN)] == b'\x00' * len(UFS_WAKE_BIN)
 ub[UFS_WAKE_OFF:UFS_WAKE_OFF + len(UFS_WAKE_BIN)] = UFS_WAKE_BIN
 ub[0x9960:0x9964] = bytes.fromhex('24460094')  # bl 0x1b1f0
 ufs_p.write_bytes(ub)

 # 5) ButtonsDxe.efi: map Power button (KEY_PWR) from SCAN_SUSPEND (0x102) to CHAR_CARRIAGE_RETURN (Enter)
 btn_p = root / 'Private/QcomPkg/Drivers/ButtonsDxe/ButtonsDxe.efi'
 bb = bytearray(btn_p.read_bytes())
 assert bb[0x3b7c:0x3b80] == bytes.fromhex('48208052')
 bb[0x3b7c:0x3b80] = bytes.fromhex('f5ffff17')  # b 0x3b50
 btn_p.write_bytes(bb)


# Generate private binary modules from the local kunzite firmware only.
def extract(src):
 root = Path(__file__).resolve().parent / 'Platforms/Xiaomi/kunzitePkg'
 data = src.read_bytes()
 digest = hashlib.sha256(data).hexdigest()
 if digest != EXPECTED_SHA256 or b'UEFI Stack' not in data or b'0xA760D000' not in data:
  raise ValueError('Check firmware configuration')
 mods = {}
 for v in volumes(data):
  for name, g, s in files(v):
   mods.setdefault(name.lower(), (g, s))
 aliases = dict(
  shmbridgedxela='ShmBridgeDxe',
  chipinfodxe='ChipInfo',
  platforminfodxe='PlatformInfoDxeDriver',
  dalsysdxe='DALSys',
  haliommudxe='HALIOMMU',
  hwiodxe='HWIODxeDriver',
  i2cdxe='I2C',
  tlmmdxe='DALTLMM',
  pmicdxela='PmicDxe',
  spmidxe='SPMI',
  spidxe='SPI',
  xhcipciemulationdxe='XhciPciEmulation',
 )
 paths = re.findall(r'kunzitePkg/(Private/[^\s]+\.inf)', (root / 'Include/DXE.inc').read_text())
 used = set()
 for rel in paths:
  out = root / rel
  name = out.stem
  guid, s = mods[aliases.get(name.lower(), name).lower()]
  assert guid not in used
  used.add(guid)
  pe = s[16]
  off = struct.unpack_from('<I', pe, 60)[0]
  assert pe[:2] == b'MZ' and pe[off:off + 6] == b'PE\x00\x00\x64\xaa'
  out.parent.mkdir(parents=True, exist_ok=True)
  out.with_suffix('.efi').write_bytes(pe)
  dep = ''
  if 19 in s:
   out.with_suffix('.depex').write_bytes(s[19])
   dep = f'  DXE_DEPEX|{name}.depex|*\n'
  dep_sec = '' if dep else '\n[Depex]\n  TRUE\n'
  out.write_text(f"""[Defines]
  INF_VERSION = 0x0001001B
  BASE_NAME = {name}
  FILE_GUID = {guid}
  MODULE_TYPE = DXE_DRIVER
  VERSION_STRING = 1.0
  ENTRY_POINT = EfiEntry

[Binaries.AARCH64]
{dep}  PE32|{name}.efi|*
{dep_sec}""")
 raw = root / 'Private/RawFiles'
 raw.mkdir(parents=True, exist_ok=True)
 raw_names = [
  'SecParti.cfg',
  'uefipil.cfg',
  'QcomChargerCfg.cfg',
  'Panel_p17_35_0F_0b_amoled_dsc_vid.xml',
  'Panel_p17_41_02_0a_amoled_dsc_vid.xml',
  'Panel_p17_41_0F_0c_amoled_dsc_vid.xml',
  'Panel_p17_dummy_amoled_dsc_vid.xml',
 ]
 for name in raw_names:
  (raw / name).write_bytes(mods[name.lower()][1][25])
 apply_hardware_patches(root)
 print(len(used), 'ARM64 modules,', len(raw_names), 'raw files (5 kunzite patches applied), source SHA256', digest)


if __name__ == '__main__':
 extract(Path(sys.argv[1]))
