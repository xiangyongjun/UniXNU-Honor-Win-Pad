from pathlib import Path
import sys,struct
sys.path.insert(0,'upstream/kits/XnuPrelink')
from kc_image import Image,signed
b=Path(sys.argv[1]).read_bytes()
kc=Image(b)
def module(name):
    return Image(b,kc.entries[name][1])
def symbols(image):
    return {name:a for a,names in image.symbols().items() for name in names}
native=module('com.apple.kernel')
aes=symbols(module('com.apple.iokit.IOCryptoAcceleratorFamily'))
names=symbols(native)
imports={k.replace('HSAES','IOAES'):v for k,v in names.items() if k.startswith('__ZN16HSAESAccelerator')}
assert len(imports)==11
refs={p[0] for p in kc.fixups().values()}
targets=set()
for sec in native.sections:
    if sec['name']!='__text':continue
    for i,(ins,) in enumerate(struct.iter_unpack('<I',native.read(sec['va'],sec['size']))):
        if ins & 0x7c000000==0x14000000:
            targets.add(sec['va']+4*i+4*signed(ins&0x3ffffff,26))
assert not set(imports.values()) & (refs|targets)
for k in imports:
    if 'gMetaClass' in k:continue
    assert aes[k] in (targets if 'AcceleratorC2' in k or 'AcceleratorD2' in k else refs), k
assert b"'IOClass'         = NativeAES;" in b
print('HES AES method branches and pointers verified')
meta='__ZN16IOAESAccelerator10gMetaClassE'
found=0
for sec in native.sections:
    if sec['name']!='__text':continue
    code=native.read(sec['va'],sec['size'])
    for i,(ins,) in enumerate(struct.iter_unpack('<I',code)):
        if ins & 0x9f000000!=0x90000000 or 4*i+8>len(code):continue
        page=((sec['va']+4*i)&~4095)+(signed(((ins>>5&0x7ffff)<<2)|(ins>>29&3),21)<<12)
        add=struct.unpack_from('<I',code,4*i+4)[0]
        if add&0xffc00000==0x91000000 and (add>>5&31)==(ins&31):
            address=page+(add>>10&4095)
            assert address!=imports[meta]
            found+=address==aes[meta]
print('AES parent metaclass direct references',found,'pointer',aes[meta] in refs)
assert found or aes[meta] in refs
