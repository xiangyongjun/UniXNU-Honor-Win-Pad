from pathlib import Path
import re,sys,struct
sys.path.insert(0,'upstream/kits/XnuPrelink')
from kc_image import Image,signed
d=Path(sys.argv[1] if len(sys.argv)>1 else 'private/d102-work')
data=(d/'kernel.macho').read_bytes()
kc=Image(data)
def module(name): return Image(data,kc.entries[name][1])
kernel=module('com.apple.kernel')
names={name:a for a,group in kernel.symbols().items() for name in group}
print([x for x in kc.entries if 'Surface' in x or 'MobileGraphics' in x])
for n in ('_native_legacy_display_probe','_native_legacy_display_late_probe','_native_legacy_stage'):
    assert n in names,n
targets=re.findall(r'^\.set (\S+), (0x\w+)',(d/'display/original-addresses.S').read_text(),re.M)
errors=[]
for name,address in targets:
    if not name.endswith('.original'):continue
    pc=names[name.removesuffix('.original')]+4
    op=struct.unpack('<I',kernel.read(pc,4))[0]
    dest=pc+4*signed(op&0x3ffffff,26)
    if op>>26!=5 or dest!=int(address,16): errors.append((name,hex(dest),address))
print(len(targets),len(errors),errors[:2])
assert len(targets)==214 and not errors
for n in ['com.apple.iokit.IOMobileGraphicsFamily','com.apple.iokit.IOSurface']:
    assert n in kc.entries
sections=[s for n in kc.entries if n!='com.apple.kernel' for s in module(n).sections]
for name,address in targets:
    va=int(address,16)
    assert any(s['va']<=va<s['va']+s['size'] for s in sections),(name,address)
print('All display targets within packaged extension sections')
eth=d/'display/ethernet/eth-addresses.S'
if eth.exists():
    for entry in ('com.apple.iokit.IONetworkingFamily','com.apple.iokit.IOTimeSyncFamily'):
        assert entry in kc.entries,entry
    net=module('com.apple.iokit.IONetworkingFamily').sections
    refs=re.findall(r'^\.set (\S+), (0x\w+)',eth.read_text(),re.M)
    assert refs and '_sheng_ethernet_probe' in names
    for sym,addr in refs:
        dest=int(addr,16)
        assert any(s['va']<=dest<s['va']+s['size'] for s in net),(sym,addr)
        if sym.endswith('.original'):
            pc=names[sym.removesuffix('.original')]+4
            op=struct.unpack('<I',kernel.read(pc,4))[0]
            assert op>>26==5 and pc+4*signed(op&0x3ffffff,26)==dest,sym
    print('Ethernet targets and branches verified',len(refs))
