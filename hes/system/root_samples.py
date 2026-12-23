"""Produce HES GPT + SHNGROOT read-only sample locations for a KBL smoke test."""
from hashlib import sha256
from struct import unpack_from
from zlib import crc32
from verify_root import work, image, names, require

B = 4096
saved = work / 'plan256/run/postboot'
edges = [
    (0, 'primary', '3216f896ffc4bbd0ce02632f3f4739ebb278c82859f8ed2f72a143f676dd84ee'),
    (124636672, 'backup', 'e74bb2bb78c0fbd0aea2e67665c8c8043e8c12f8fbdea2b92f0139bc600276a5'),
]

def samples():
    out = {}
    for start, name, digest in edges:
        data = (saved/f'new-{name}.bin').read_bytes()
        require(sha256(data).hexdigest()==digest, 'GPT snapshot changed')
        for idx in ([0,1,2,3,4,5] if not start else [0,1,2,3,511]):
            out[start+idx] = crc32(data[idx*B:idx*B+B])
        entry = (0 if start else 2*B) + 64*128
        first, last = unpack_from('<QQ', data, entry+32)
        require((first,last)==(57510400,124619263), 'unixnu geometry')
        require(data[entry+56:entry+128].decode('utf-16le').rstrip(chr(0))=='unixnu','partition name')
    with image.open('rb') as src:
        h = src.read(B)
        require(sha256(h[:4064]).digest()==h[4064:], 'bad header')
        require(unpack_from('<8sIIQ',h)==(b'SHNGROOT',2,6,17603493888), 'container')
        out[first] = crc32(h)
        for i,name in enumerate(names):
            label,pos,size = unpack_from('<32sQQ',h,24+128*i)
            require(label.rstrip(b'\0').decode()==name and pos%B==size%B==0, 'window')
            require(0<pos<pos+size<=image.stat().st_size, 'out of bounds')
            for offset in [pos, pos+size//(2*B)*B, pos+size-B]:
                src.seek(offset)
                page = src.read(B)
                require(len(page)==B and first+offset//B<=last,'sample out of bounds')
                if i<3 and offset==pos:
                    require(page[32:36]==b'NXSB', 'APFS magic')
                out[first+offset//B]=crc32(page)
    require(len(out)==30, 'sample count')
    return out

if __name__=='__main__':
    print('static const unsigned samples[][2] = {')
    for addr, digest in samples().items():
        print('{%d,0x%08xu},'%(addr,digest))
    print('};')
