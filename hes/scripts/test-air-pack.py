"""Compare the HES shader pack against NativeMetal's per-file loader."""
from pathlib import Path
import runpy
import struct
import subprocess
import sys
import tempfile
import zlib

import hes_air_pack as air
import hes_metal
import hes_lzma
import hashlib


def unpack(image, tmp):
    boot = image.read_bytes()
    assert boot.startswith(b'ANDROID!') and len(boot)==0x2702000
    (tmp/'packed').write_bytes(boot[0x102000:])
    hes_lzma.decode(tmp/'packed',tmp/'fat')
    data = subprocess.check_output(['mtype','-i',tmp/'fat','::EFI/UniXNU/Payloads/kernel.macho.gpuaddon'])
    (tmp/'addon').write_bytes(data)
    runtime = runpy.run_path(str(air.ROOT/'upstream/scripts/build-boot-runtime.py'))
    hashes = runtime['addon_hashes'](tmp/'addon',tmp/'verify')
    assert len(hashes)==2
    # XNU consumes exactly one stream per entry with no unconsumed input.
    magic, count, _, total = struct.unpack_from('<8sIIQ',data)
    assert (magic,count,total)==(b'NGPUADD2',8,len(data)) and total<=64<<20
    pos=24
    for _ in range(count):
        plen,mode,raw,packed=struct.unpack_from('<IIQQ',data,pos)
        pos+=24+((plen+7)&~7)
        dec=zlib.decompressobj()
        assert len(dec.decompress(data[pos:pos+packed]))==raw
        assert dec.eof and not dec.unused_data and not dec.unconsumed_tail
        pos+=(packed+7)&~7
    assert pos==len(data)
    print('All',count,'GPU addon streams fully consumed, bytes',total)
    return tmp/'verify/GPUBundles'/air.BUNDLE


def compile_reader(tmp):
    src=hes_metal.stage(tmp)/'cpp/air-to-nir/src'
    subprocess.run(['clang++','-std=c++20','-DNM_HES_A840_ONLY=1','-O1','-Wl,-dead_strip','-fsanitize=address,undefined',
                    '-fno-sanitize-recover=all','-I',src.parent/'include',
                    src/'air_metadata.cpp',src/'bitcode_reader.cpp',
                    src/'air_cache.cpp',src/'mtlb_parser.cpp',src/'air_to_nir_cabi.cpp',
                    air.ROOT/'hes/tests/air_seed.cpp','-o',tmp/'check'],check=True)


def main():
    if not __debug__:raise SystemExit('requires assertions')
    with tempfile.TemporaryDirectory() as directory:
        tmp=Path(directory)
        bundle=unpack(Path(sys.argv[1]),tmp) if len(sys.argv)>1 else air.stage(tmp)/air.BUNDLE
        air.verify_bundle(bundle)
        subprocess.run(['codesign','--verify','--strict',bundle],check=True)
        pack=bundle/air.RESOURCE/air.PACK
        files=air.entries()
        for name,data in files.items():
            path=tmp/'entries'/name
            path.parent.mkdir(parents=True,exist_ok=True)
            path.write_bytes(data)
        compile_reader(tmp)
        for allow_map in ('0','1'):
            subprocess.run([tmp/'check',tmp/'entries',pack,allow_map],check=True)
        if len(sys.argv)>2:
            extract=runpy.run_path(str(hes_metal.BUILDER))['extract_mtlb_slice']
            slices=[]
            for rel,expected in hes_metal.LIBS.items():
                path=Path(sys.argv[2])/rel
                with path.open('rb') as f:
                    assert hashlib.file_digest(f,'sha256').hexdigest()==expected
                slice_path=tmp/path.name
                slice_path.write_bytes(extract(path))
                slices.append(slice_path)
            subprocess.run([tmp/'check','--mtlb',pack,*slices],check=True)
        for n in (0,1,65535,65536,air.PREFIX-1,air.PREFIX,air.PREFIX+1):
            raw=(bytes(range(256))*(1+n//256))[:n]
            stream=air.text_stream(raw)
            dec=zlib.decompressobj()
            assert dec.decompress(stream)==raw and dec.eof and not dec.unused_data
        for offset in (0,16,48,-1):
            blob=bytearray(pack.read_bytes())
            blob[offset]^=1
            try:air.verify_pack(blob,files)
            except ValueError:pass
            else:raise AssertionError(offset)
        print('A840 archive, key order, offsets, data and zlib boundaries OK')


if __name__=='__main__': main()
