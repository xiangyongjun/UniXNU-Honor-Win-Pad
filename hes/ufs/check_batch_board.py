"""Offline board constraints only. Neither DTB establishes an active DMA mapping."""
from pathlib import Path
from subprocess import check_output
import re
from audit152 import audit
root=Path(__file__).resolve().parents[2]
if not __debug__: raise RuntimeError("run with assertions enabled")
lo,hi=0xbd220000,0xc0000000
def ranges(words):
    assert len(words)%4==0
    for a,b,c,d in zip(*[iter(words)]*4):
        base=(a<<32)|b
        end=base+((c<<32)|d)
        assert end<=1<<64
        if end>base:yield base,end
for name in ('live','running'):
    path=root/'private'/f'{name}.dtb'
    def cells(node,key):
        return tuple(int(v,16) for v in check_output(['fdtget','-tx',path,node,key]).split())
    dts=check_output(['dtc','-q','-I','dtb','-O','dts',path],text=True)
    usb=check_output(['fdtget','-ts',path,'/__symbols__','dwc3_0'],text=True).strip()
    assert audit(dts,usb)==(113,2)
    node='/soc/ufshc@1d84000'
    assert cells(node,'reg')[:4]==(0,0x1d84000,0,0x3000)
    assert cells(node,'interrupts')==(0,297-32,4)
    assert cells(node,'lanes-per-direction')==(2,)
    res='/soc/ufshc_dma_resv_region'
    assert cells(node,'memory-region')==cells(res,'phandle')
    assert cells(res,'iommu-addresses')==cells(node,'phandle')+(0,0,0,4096)
    assert all(cells(n,k)==(2,) for n in ('/','/reserved-memory') for k in ('#address-cells','#size-cells'))
    ram=list(ranges(cells('/memory','reg')))
    stack=[]; fixed=[]; dynamic=0
    for line in dts.splitlines():
        line=line.strip()
        if line.endswith(' {'):stack.append(line[:-2].split()[-1])
        elif line=='};':stack.pop()
        elif len(stack)==3 and stack[1]=='reserved-memory':
            if line.startswith('reg = '):
                words=[int(w,0) for w in re.fullmatch(r'reg = <(.+)>;',line).group(1).split()]
                fixed.extend(ranges(words))
            elif line.startswith('size = '):dynamic+=1
    assert fixed
    pages=range(lo,hi,65536)
    for p in pages:
        assert any(a<=p and p+65536<=b for a,b in ram),hex(p)
        assert not any(a<p+65536 and p<b for a,b in fixed),hex(p)
    print(name,len(pages),'candidates within RAM, no collision with',len(fixed),'fixed ranges;',dynamic,'dynamic nodes not resolved')
