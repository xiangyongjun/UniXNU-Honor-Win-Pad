"""HES FAT sector store. Each chunk is an independent known-size LZMA stream."""
import lzma, os, struct
from concurrent.futures import ThreadPoolExecutor
MAGIC=b'HESLZMA1'
SIZE=4*1024*1024
def compress(data):
    stream=lzma.compress(data,format=lzma.FORMAT_ALONE,preset=6)
    if os.getenv('HES_METAL')=='1' and len(stream)>100000:
        # Kernel code benefits from 4-byte alignment. Packed data often
        # prefers fewer position bits. UEFI allocates 64 KiB of scratch.
        # Even 32-bit probabilities fit: (1984 + (768 << 4)) * 4 = 57088.
        for lc,lp,pb in ((1,2,2),(2,2,2),(4,0,0),(4,0,2)):
            candidate=lzma.compress(data,format=lzma.FORMAT_ALONE,filters=[
                dict(id=lzma.FILTER_LZMA1,preset=6|lzma.PRESET_EXTREME,lc=lc,lp=lp,pb=pb)])
            if len(candidate)<len(stream):
                stream=candidate
    return stream[:5]+struct.pack('<Q',len(data))+stream[13:]
def encode(src,dest):
    size=src.stat().st_size
    assert size==192*1024**2
    count=size//SIZE
    with src.open('rb') as f, dest.open('wb') as out, ThreadPoolExecutor(4) as pool:
        out.write(struct.pack('<8sQII',MAGIC,size,SIZE,count))
        out.write(bytes(8*count))
        entries=[]
        for chunk in pool.map(compress,iter(lambda:f.read(SIZE),b'')):
            entries.append((out.tell(),len(chunk)))
            out.write(chunk)
            out.write(bytes(-out.tell()%8))
        out.seek(24)
        for entry in entries:
            out.write(struct.pack('<II',*entry))
def decode(src,dest):
    data=src.read_bytes()
    assert struct.unpack_from('<8sQII',data)==(MAGIC,192*1024**2,SIZE,48)
    cursor=24+48*8
    with dest.open('wb') as out:
        for i in range(48):
            pos,n=struct.unpack_from('<II',data,24+i*8)
            assert pos==cursor and 13<n<=len(data)-pos
            assert struct.unpack_from('<Q',data,pos+5)[0]==SIZE
            block=lzma.decompress(data[pos:pos+n],format=lzma.FORMAT_ALONE)
            assert len(block)==SIZE
            out.write(block)
            cursor=(pos+n+7)&~7
        assert not any(data[cursor:])
