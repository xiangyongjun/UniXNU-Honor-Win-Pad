"""Check the exact prelink input without unpacking the restore image to disk."""
import ctypes as c
import hashlib,json,os,zipfile
from pathlib import Path
source=Path(os.environ.get('HES_IPSW',Path.home()/'Downloads/UniversalMac_27.3_26C5035r_Restore.ipsw'))
with zipfile.ZipFile(source) as z:
    b=z.read('kernelcache.release.mac17j')
i=b.index(b'bvx2')
size=int.from_bytes(b[i-4:i],'big')
if b[i-6:i-4]!=b'\x04\x84' or b[i+size-4:i+size]!=b'bvx$':
    raise ValueError('unexpected mac17j IM4P')
decode=c.CDLL('/usr/lib/libcompression.dylib').compression_decode_buffer
decode.argtypes=[c.c_void_p,c.c_size_t,c.c_void_p,c.c_size_t,c.c_void_p,c.c_int]
decode.restype=c.c_size_t
buf=c.create_string_buffer(256<<20)
n=decode(buf,len(buf),b[i:i+size],size,None,0x801)
if not (0<n<len(buf)): raise ValueError('LZFSE decode failed')
digest=hashlib.sha256(memoryview(buf)[:n]).hexdigest()
plan=json.loads(Path('upstream/scripts/data/ioaccelerator-base-abi-26C5035r.json').read_text())
if digest!=plan['kernelcache_sha256']: raise ValueError('IOAccelerator kernelcache mismatch '+digest)
print('26C5035r mac17j kernelcache matches IOAccelerator plan',digest)
