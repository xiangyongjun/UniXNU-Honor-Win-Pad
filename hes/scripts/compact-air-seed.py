"""Prioritize SkyLight and fit small QuartzCore shaders in the HES boot addon."""
import gzip, io, struct, sys, tarfile, zlib
from pathlib import Path

def read(path):
    entries={}
    with tarfile.open(path) as src:
        for m in src:
            data=src.extractfile(m).read()
            name=Path(m.name)
            key=name.stem
            if (len(key)!=64 or bytes.fromhex(key).hex()!=key or
                name!=Path(key[:2],key[2:4],key+'.nmir3') or name in entries or
                struct.unpack_from('<4sIII',data)!=(b'NMAC',12,6,0x44050a31)):
                raise ValueError(m.name)
            entries[name]=data
    return entries

def compact(full,sky,out,budget=120000):
    all_entries=read(full)
    required=read(sky)
    if not required or any(all_entries.get(k)!=v for k,v in required.items()):
        raise ValueError('SkyLight cache mismatch')
    # Estimate zlib payload plus per-file path, signature and addon overhead.
    cost={k:len(zlib.compress(v,9))+240 for k,v in all_entries.items()}
    chosen=[]
    for k in sorted(cost,key=lambda k:(k not in required,cost[k],k)):
        if cost[k]>budget:
            if k in required: raise ValueError('SkyLight exceeds budget')
            break
        chosen.append(k)
        budget-=cost[k]
    with open(out,'xb') as raw,gzip.GzipFile(filename='',fileobj=raw,mode='wb',mtime=0) as gz,tarfile.open(fileobj=gz,mode='w') as dst:
        for k in sorted(chosen):
            f=tarfile.TarInfo(str(k))
            f.size=len(all_entries[k])
            dst.addfile(f,io.BytesIO(all_entries[k]))
    print(len(required),'SkyLight +',len(chosen)-len(required),'QuartzCore')

if __name__=='__main__':
    compact(*sys.argv[1:])
