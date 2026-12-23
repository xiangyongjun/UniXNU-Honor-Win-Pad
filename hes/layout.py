"""Generate an offline RAM candidate, never a firmware allocator map."""
from pathlib import Path
import subprocess as sp
import re
import csv
import tomllib

here=Path(__file__).resolve().parent
src=here.parent/'private'
dt=src/'live.dtb'
def get(*args):
    return sp.check_output(['fdtget',*args],text=True).strip()

def regions(path):
    cells=[int(x,16) for x in get('-tx',dt,path,'reg').split()]
    if len(cells)%4:
        raise ValueError(path)
    for i in range(0,len(cells),4):
        a,b,c,d=cells[i:i+4]
        start=(a<<32)+b
        size=(c<<32)+d
        if size:
            yield start,start+size

if get(dt,'/rootparam','qcom,product_name')!='HES-W00':
    raise ValueError('wrong product')
for path in ('/','/reserved-memory'):
    for field in ('#address-cells','#size-cells'):
        if get('-tu',dt,path,field)!='2':
            raise ValueError(path)
excluded=[]
with (here/'live-reservations.csv').open('w') as f:
    out=csv.writer(f)
    out.writerow(['name','status','base','end_exclusive'])
    for name in get('-l',dt,'/reserved-memory').splitlines():
        p='/reserved-memory/'+name
        props=get('-p',dt,p).splitlines()
        status=get(dt,p,'status') if 'status' in props else 'unspecified'
        spans=list(regions(p)) if 'reg' in props else []
        if not spans:
            out.writerow([name,status,'',''])
        for a,b in spans:
            excluded.append((a,b))
            out.writerow([name,status,hex(a),hex(b)])
ram=[]
for line in (src/'iomem.txt').read_text().splitlines():
    m=re.fullmatch(r'(\s*)([\da-f]+)-([\da-f]+) : (.*)',line)
    if not m:
        continue
    indent,a,b,kind=m.groups()
    (ram if not indent and kind=='System RAM' else excluded).append((int(a,16),int(b,16)+1))
banks=[]
for a,b in sorted(regions('/memory')):
    if banks and a<=banks[-1][1]:
        banks[-1]=(banks[-1][0],max(banks[-1][1],b))
    else:
        banks.append((a,b))
ranges=[(max(a,c),min(b,d)) for a,b in banks for c,d in ram if max(a,c)<min(b,d)]
for x,y in excluded:
    ranges=[(u,v) for a,b in ranges for u,v in ((a,min(x,b)),(max(y,a),b)) if u<v]
align=2**21
ranges=[((a+align-1)//align*align,b//align*align) for a,b in ranges]
a,b=max(ranges,key=lambda r:r[1]-r[0])
if b-a<2**30:
    raise ValueError('no large candidate')
print('RAM candidate',hex(a),hex(b),'exclusive',(b-a)//2**20,'MiB')
block,start,count=map(int,(src/'display-storage.txt').read_text().splitlines()[-3:])
cfg=tomllib.loads((here.parent/'iceland/board.toml').read_text())['userdata']
lo=max(start*512,cfg['first_lba']*cfg['lba_bytes'])
hi=min((start+count)*512,(cfg['last_lba']+1)*cfg['lba_bytes'])
print('OnePlus overlap with HES userdata:',max(0,hi-lo)/2**30,'GiB', 'block bytes',block)
def cells(x):
    return f'0x{x>>32:x} 0x{x&0xffffffff:08x}'
(here/'dts/memory-candidate.dtsi').write_text(f'''/* Android snapshot only. Reconcile with UEFI memory map before use. */
/ {{
    memory@{a:x} {{
        device_type = "memory";
        reg = <{cells(a)} {cells(b-a)}>;
    }};
}};
''')
