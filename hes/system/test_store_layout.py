"""Offline cross-check using the deployed root receipt and actual Data seed."""
from pathlib import Path
import uuid, json, struct, subprocess, tempfile, sys
root=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root/'upstream/drivers/DarwinBoot/Test'))
from packed_ramdisk import regions, seed_identity
if not __debug__: raise SystemExit("run without -O")
work=root/'private/d105-work'
r=json.loads((work/'deploy/receipt.json').read_text())
assert (r['device'],r['partition'],r['partition_number'],r['partuuid'])==('HES-W00','unixnu',65,'9c30cab1-655f-4d25-8314-3a7a190cdd87')
assert r['verified_bytes']==(work/'hes-system.shngroot').stat().st_size==17603493888
if len(sys.argv)>2:raise SystemExit('usage: test_store_layout.py [build-directory]')
seed=Path(sys.argv[1])/'d121-work/root.img' if len(sys.argv)==2 else root/'private/hes-data/data.dbr'
logical,extents=regions(seed.read_bytes())
assert logical==16*1024**3
partition=(r['verified_bytes']+r['remaining_bytes'])//4096
assert partition==67108864
here=Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as tmp:
    post=work/'plan256/run/postboot'
    files=[post/'new-primary.bin',post/'new-backup.bin']
    for f,base in zip(files,(8192,0)):
        data=f.read_bytes()
        i=base+(r['partition_number']-1)*128
        assert data[i+56:i+128].decode('utf-16le').rstrip('\0')=='unixnu'
        assert str(uuid.UUID(bytes_le=data[i+16:i+32]))==r['partuuid']
        assert struct.unpack_from('<QQ',data,i+32)==(57510400,124619263)
    test=Path(tmp)/'read'
    subprocess.run(['xcrun','clang','-std=c11','-fsanitize=address,undefined','-I',work/'deploy',here/'hes_read.c',here/'test_read.c','-o',test],check=True)
    subprocess.run([test,*files,work/'hes-system.shngroot'],check=True)
    exe=Path(tmp)/'window'
    subprocess.run(['xcrun','clang++','-std=c++17','-O1','-fsanitize=address,undefined',here/'test-store-window.cpp','-o',exe],check=True)
    output=subprocess.check_output([exe],text=True)
    limit=57510400+partition-262144
    pages=logical//4096
    start=limit-pages-(pages+32767)//32768-1
    assert f'[{start},{limit})' in output
    print(output.strip())
    for testname in ('test-volatile-data','test-ram-pages','test-seed-replay','test-store-crash'):
        binary=Path(tmp)/testname
        subprocess.run(['xcrun','clang++','-std=c++17','-O1','-fsanitize=address,undefined','-fno-sanitize-recover=all',
                        '-I',root/'upstream/drivers/RamBlock',here/(testname+'.cpp'),'-o',binary],check=True)
        result=subprocess.check_output([binary,seed],text=True)
        if testname=='test-seed-replay':
            key,result=result.split('\n',1)
            assert key==seed_identity(logical,extents)
            print('Native seed identity verified',key)
        print(result.strip())
    print('Historical GPT geometry and offline seed tests passed. Live media not checked.')
