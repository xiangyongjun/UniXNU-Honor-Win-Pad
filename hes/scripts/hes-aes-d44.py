from pathlib import Path
import json,subprocess
root=Path(__file__).resolve().parents[2]
tree=next((root/'upstream/out/hes').glob('*/*/tree'))
work=root/'private/d44-work'
src=root/'upstream/drivers/SoftwareAES/NativeAES.cpp'
cmd=json.loads((tree/'build/armcpu/compile-command.json').read_text())
cmd=[str(src) if a.endswith('/ArmCpu.cpp') else str(work/'NativeAES.o') if a.endswith('/ArmCpu.o') else a for a in cmd]
record=next(tree.glob('build/xnu/ios-obj/*/iokit/DEVELOPMENT/IOPlatformExpert.cpo.json'))
cwd=json.loads(record.read_text().strip().rstrip(','))['directory']
subprocess.run(cmd+['-DNATIVE_AES_DARWIN26=1'],cwd=cwd,check=True)
# Reserve unique link symbols; the board's fileset linker must resolve every
# reference against the actual IOAccelerator kext before an image is packed.
import sys,struct
sys.path.insert(0,str(tree/'kits/XnuPrelink'))
from kc_image import Image
family='com.apple.iokit.IOCryptoAcceleratorFamily'
reference=root/'private/d29-work/kernel.macho'
if not reference.exists():reference=root/'private/d104-work/kernel.macho'
if not reference.exists():
 # Older builds may have been pruned. Use the same pinned input as prelink.
 reference=root/'private/d12-work/mac17j'
b=reference.read_bytes()
if reference.name == 'mac17j':
 import hashlib
 if hashlib.sha256(b).hexdigest() != 'd1003b5143ffd88439b4d45b6017f587171cfe6855660bed05370a2ea5db9fe9':
  raise ValueError('unexpected mac17j prelink input')
kc=Image(b)
exports={n:a for a,names in Image(b,kc.entries[family][1]).symbols().items() for n in names}
obj=work/'NativeAES.o'
names=[n for n in subprocess.check_output(['nm','-u',obj],text=True).split() if n.startswith('__ZN16IOAESAccelerator')]
assert len(names)==11 and all(n in exports for n in names)
data=obj.read_bytes()
asm=[]
for n in names:
 alias=n.replace('IOAES','HSAES')
 assert data.count(n.encode()+b'\0')==1
 data=data.replace(n.encode()+b'\0',alias.encode()+b'\0')
 if 'gMetaClass' in n:
  asm+=['.data','.p2align 14',f'.space {exports[n]%16384}',f'.globl {alias}',alias+':','.quad 0']
 else:
  asm+=['.section __TEXT,__hes_aes,regular,pure_instructions','.p2align 2',f'.globl {alias}',alias+':','brk #0']
(work/'imports.S').write_text('\n'.join(asm)+'\n')
(work/'hes-aes.o').write_bytes(data)
subprocess.run([cmd[0],next(a for a in cmd if a.startswith('--target=')),'-c',work/'imports.S','-o',work/'imports.o'],check=True)
subprocess.run(['xcrun','ar','rcs',tree/'build/armcpu/libArmCpu.a',work/'hes-aes.o',work/'imports.o'],check=True)
