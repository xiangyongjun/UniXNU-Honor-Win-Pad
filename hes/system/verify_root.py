"""D105: authenticate the local container against its recorded layout before use."""
import hashlib
import json
from pathlib import Path
import struct

work = Path(__file__).resolve().parents[2] / 'private/d105-work'
image = work / 'hes-system.shngroot'
M = 1 << 20
names = ['OS','SystemOS','App','OS.vroot','SystemOS.vroot','App.vroot']

def require(ok, why):
    if not ok:
        raise ValueError(why)

def verify():
    layout = json.loads((work/'layout.json').read_text())
    size = image.stat().st_size
    require(size == layout['bytes'] == 17603493888, 'image length')
    require([x['name'] for x in layout['entries']] == names, 'window names')
    whole = hashlib.sha256()
    with image.open('rb') as src:
        h = src.read(4096)
        require(struct.unpack_from('<8sIIQ', h) == (b'SHNGROOT',2,6,size), 'header')
        require(hashlib.sha256(h[:4064]).digest() == h[4064:], 'header digest')
        whole.update(h)
        for i, entry in enumerate(layout['entries']):
            name, pos, length, block, flags, digest = struct.unpack_from('<32sQQII32s',h,24+128*i)
            require(name.rstrip(b'\0').decode() == names[i], 'name mismatch')
            require((block,flags)==((512,1) if i<3 else (4096,3)), 'window geometry')
            require(pos == entry['offset'] == (src.tell()+M-1)//M*M and length == entry['bytes'] and
                    0 < length <= size-pos and length%block==0, 'window bounds')
            gap = src.read(pos-src.tell())
            require(not any(gap), 'padding')
            whole.update(gap)
            part = hashlib.sha256()
            while length:
                data = src.read(min(8*M,length))
                if not data:
                    raise EOFError()
                part.update(data)
                whole.update(data)
                length -= len(data)
            require(part.digest()==digest and part.hexdigest()==entry['sha256'], names[i])
            print(names[i], 'OK', flush=True)
        tail = src.read()
        require(len(tail)<M and not any(tail), 'trailing bytes')
        whole.update(tail)
    return whole.hexdigest()

if __name__=='__main__':
    print(verify(), image.name)
