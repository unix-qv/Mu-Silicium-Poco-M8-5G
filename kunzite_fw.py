from pathlib import Path
import zlib, struct, uuid, re, sys, hashlib
def volumes(b):
 for m in re.finditer(b'\x1f\x8b\x08',b):
  try: d=zlib.decompress(b[m.start():],31)[8:]
  except zlib.error: continue
  if d[40:44]!=b'_FVH': continue
  assert len(d)==int.from_bytes(d[32:40],'little')
  yield d
def files(d):
 i=int.from_bytes(d[48:50],'little')
 while i+24<=len(d):
  f=d[i:i+24]
  if f==b'\xff'*24: break
  n=int.from_bytes(f[20:23],'little')
  assert n>=24 and i+n<=len(d)
  if f[18] not in (0xf0,1):
   s={}; j=i+24
   while j+4<=i+n:
    l=int.from_bytes(d[j:j+3],'little')
    assert l>=4 and j+l<=i+n,(hex(j),l)
    s[d[j+3]]=d[j+4:j+l]
    j+=(l+3)&~3
   name=s.get(21,b'').decode('utf-16le').strip('\0')
   if name: yield name,str(uuid.UUID(bytes_le=f[:16])).upper(),s
  i+=(n+7)&~7
# Generate private binary modules from the local kunzite firmware only.
def extract(src):
 root=Path(__file__).resolve().parent/'Platforms/Xiaomi/kunzitePkg'
 data=src.read_bytes()
 if hashlib.sha256(data).hexdigest() != '1d6932dc34952f22c5409afaae82506421f92b4b7067e28687032cc7601d3ff8' or b'UEFI Stack' not in data or b'0xA760D000' not in data: raise ValueError('Check firmware configuration')
 mods={}
 for v in volumes(data):
  for name,g,s in files(v):
   mods.setdefault(name.lower(),(g,s))
 aliases=dict(shmbridgedxela='ShmBridgeDxe',chipinfodxe='ChipInfo',platforminfodxe='PlatformInfoDxeDriver',dalsysdxe='DALSys',haliommudxe='HALIOMMU',hwiodxe='HWIODxeDriver',i2cdxe='I2C',tlmmdxe='DALTLMM',pmicdxela='PmicDxe',spmidxe='SPMI',spidxe='SPI',xhcipciemulationdxe='XhciPciEmulation')
 paths=re.findall(r'kunzitePkg/(Private/[^\s]+\.inf)',(root/'Include/DXE.inc').read_text())
 used=set()
 for rel in paths:
  out=root/rel
  name=out.stem
  guid,s=mods[aliases.get(name.lower(),name).lower()]
  assert guid not in used
  used.add(guid)
  pe=s[16]; off=struct.unpack_from('<I',pe,60)[0]
  assert pe[:2]==b'MZ' and pe[off:off+6]==b'PE\x00\x00\x64\xaa'
  out.parent.mkdir(parents=True,exist_ok=True)
  out.with_suffix('.efi').write_bytes(pe)
  dep=''
  if 19 in s:
   out.with_suffix('.depex').write_bytes(s[19])
   dep=f'  DXE_DEPEX|{name}.depex|*\n'
  dep_sec='' if dep else '\n[Depex]\n  TRUE\n'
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
 raw=root/'Private/RawFiles'
 raw.mkdir(parents=True,exist_ok=True)
 raw_names=['SecParti.cfg','uefipil.cfg','QcomChargerCfg.cfg','Panel_p17_35_0F_0b_amoled_dsc_vid.xml','Panel_p17_41_02_0a_amoled_dsc_vid.xml','Panel_p17_41_0F_0c_amoled_dsc_vid.xml','Panel_p17_dummy_amoled_dsc_vid.xml']
 for name in raw_names:
  (raw/name).write_bytes(mods[name.lower()][1][25])
 print(len(used),'ARM64 modules,',len(raw_names),'raw files, source SHA256',hashlib.sha256(data).hexdigest())
if __name__=='__main__': extract(Path(sys.argv[1]))
