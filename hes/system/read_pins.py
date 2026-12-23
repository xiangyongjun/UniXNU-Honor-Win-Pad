from root_samples import samples, image, require, crc32, unpack_from
pins = samples()
print('static const unsigned gpt[][2] = {')
for addr, digest in pins.items():
    if addr < 6 or addr >= 124636672:
        print('{%d,0x%08xu},' % (addr,digest))
print('};')
with image.open('rb') as src:
    h=src.read(4096)
    print('static const unsigned char root_header[4096]={'+','.join(map(str,h))+'};')
    print('static const unsigned checks[6][4]={')
    for i in range(6):
        pos,size=unpack_from('<QQ',h,56+i*128)
        row=[]
        for off in [0,3584,size//2+17,size-1024]:
            src.seek(pos+off)
            b=src.read(1024)
            require(len(b)==1024,'short sample')
            row.append(hex(crc32(b)))
        print('{'+','.join(row)+'},')
    print('};')
