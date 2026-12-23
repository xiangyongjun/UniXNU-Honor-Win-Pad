"""Pin each 4 KiB verification-table page to the known HES system package."""
import hashlib,json
from pathlib import Path

def generate(out):
    work=Path(__file__).resolve().parents[2]/'private/d105-work'
    entries=json.loads((work/'layout.json').read_text())['entries']
    pins=['f10b77a0b2f0475c296a66c69ec3c1d26598dbca3e6b09751a0b1cc31af533b0',
          '48402d8eccea26cd5e226830f97a08fe3c1d8d2265bdd38977c39b761a79d608',
          '8e0bfe4d34f4bda99b8f04fb2dc7af157ebf587631ed093b344023c4a092ec62']
    buf=bytearray()
    with (work/'hes-system.shngroot').open('rb') as f:
        for i,(start,end,table) in enumerate([(57510656,61049088,61774592),(61049088,61761280,61802240),(61761280,61774592,61807872)]):
            base=entries[i]
            assert (base['offset'],base['bytes'])==((start-57510400)*4096,(end-start)*4096)
            f.seek((table-57510400)*4096)
            data=f.read((end-start)*32)
            assert hashlib.sha256(data).hexdigest()==pins[i] and len(data)%16384==0
            for n in range(0,len(data),16384):
                buf.extend(hashlib.sha256(data[n:n+16384]).digest())
    out.write_text('static const unsigned char pins[] =\n'+''.join('"'+''.join('\\x%02x'%v for v in buf[i:i+32])+'"\n' for i in range(0,len(buf),32))+';\n')
