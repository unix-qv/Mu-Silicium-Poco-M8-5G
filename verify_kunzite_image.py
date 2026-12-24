"""Verify kunzite Android boot container against locally built Mu firmware."""
from pathlib import Path
import zlib,struct,hashlib,tomllib
cfg=tomllib.loads(Path('Resources/Configs/kunzite.toml').read_text())
fd=Path('Build/kunzitePkg/RELEASE_CLANGPDB/FV/SILICIUM_UEFI.fd').read_bytes()
shim=Path('BootShim/BootShim.bin').read_bytes()
dt=Path('Resources/DTBs/kunzite.dtb').read_bytes()
img=Path('Mu-kunzite.img').read_bytes()
assert img[:8]==b'ANDROID!' and struct.unpack_from('<I',img,40)[0]==1
size=struct.unpack_from('<I',img,8)[0]
page=struct.unpack_from('<I',img,36)[0]
assert page>=2048 and size<=len(img)-page
z=zlib.decompressobj(31)
payload=z.decompress(img[page:page+size])
assert z.eof and z.unused_data==dt and dt[:4]==bytes.fromhex('d00dfeed')
assert len(fd)==cfg['uefi_fd']['size'] and b'_FVH' in fd[:128]
assert shim[56:60]==b'ARM\x64' and struct.unpack_from('<QQ',shim,8)==(cfg['uefi_fd']['base'],len(fd))
assert payload==shim+fd
print('Image OK',len(img),'bytes, FD',len(fd),'bytes, SHA256',hashlib.sha256(img).hexdigest())
