"""Run from the root of Mu-Silicium after local extraction."""
from pathlib import Path
import struct,tomllib,re,sys
import build_uefi as mu
root=Path(mu.get_device_package_path("kunzite"))
fd=mu.parse_device_config('kunzite')['uefi_fd']
dsc=(root/'kunzite.dsc').read_text()
assert 'NetraniPkg' in dsc and re.search(r'SOC_TYPE\s*= 2',dsc)
assert 'Width|1080' in dsc and 'Height|2392' in dsc
mm=(root/'Library/MemoryMapLib/MemoryMapLib.c').read_text()
rows=sorted((int(x,16),int(x,16)+int(y,16),n,rest) for n,x,y,rest in re.findall(r'\{"([^"]+)",\s*(0x\w+),\s*(0x\w+),([^}]+)',mm))
assert 40<len(rows)<128
for a,b in zip(rows,rows[1:]):assert a[1]<=b[0],(a,b)
for a,b,n,r in rows:
 assert a<b and not (a%4096 or b%4096),n
 if n=='UEFI FD':assert a==fd['base'] and b-a==fd['size']
 if n=='Display Reserved':assert a==0xb8000000 and b-a>=4320*2392
 if n=='UEFI Stack':assert f'StackBase|0x{a:X}' in dsc
assert {'UEFI FD','UEFI Stack','Display Reserved'}.issubset({r[2] for r in rows})
ram=(root/'kunzite.fdf').read_text()
assert 'Include/RamAPRIORI.inc' in ram and 'Include/RamDXE.inc' in ram
for inc in ['RamAPRIORI.inc','RamDXE.inc']:
 text=(root/'Include'/inc).read_text()
 assert 'Private/' not in text and 'SimpleFbDxe.inf' in text
 print(inc, text.count('  INF '), 'modules')
refs=set()
for inc in (root/'Include').glob('*.inc'):
 for rel in re.findall(r'kunzitePkg/(Private/\S+)',inc.read_text()):
  if (root/'Private').exists(): assert (root/rel).is_file(),rel
  refs.add(rel)
assert len(refs)==57 and all(any(d in s for s in refs) for d in ('UFSDxe','SdccDxe','UsbMsdDxe'))
print('OK',len(rows),'regions,',len(refs),'private references')
if len(sys.argv)>1:
 import runpy
 audit=runpy.run_path(sys.argv[1])
 fixed=list(audit['fixed_no_map_regions'](Path(sys.argv[2])))
 assert fixed
 for name,start,end in fixed:
  assert any(a<=start and end<=b and 'Reserv' in r for a,b,n,r in rows),name
 print('Covered fixed no-map ranges:',len(fixed))

if not (root/'Private').exists(): sys.exit(0)
import uuid
pmic=root/'Private/QcomPkg/Drivers/PmicDxe/PmicDxeLa.depex'
assert b'\x02'+uuid.UUID('eb97088e-cfdf-49c6-be4b-d906a5b20e86').bytes_le in pmic.read_bytes()
order=(root/'Include/APRIORI.inc').read_text()
assert order.index('AcpiTableDxe.inf')<order.index('PmicDxeLa.inf')
assert 'AcpiTableDxe.inf' in (root/'Include/DXE.inc').read_text()
print("PMIC requires ACPI SDT, AcpiTableDxe precedes PmicDxeLa")
assert (root/'Private/QcomPkg/Drivers/SPMIDxe/SPMIDxe.efi').read_bytes()[0x3774:0x3778] == bytes.fromhex('a30f0014')
assert (root/'Private/QcomPkg/Drivers/PmicDxe/PmicDxeLa.efi').read_bytes()[0x163c:0x1640] == bytes.fromhex('00008052')
assert (root/'Private/QcomPkg/Drivers/UFSDxe/UFSDxe.efi').read_bytes()[0x9960:0x9964] == bytes.fromhex('24460094')
assert (root/'Private/QcomPkg/Drivers/ButtonsDxe/ButtonsDxe.efi').read_bytes()[0x3b7c:0x3b80] == bytes.fromhex('f5ffff17')
assert '#ABL' in (root/'Private/RawFiles/uefipil.cfg').read_text()
print("All 5 kunzite hardware patches verified")
