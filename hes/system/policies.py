"""Verify raw APFS images against the 26C5035r profile before signing local block tables."""
import hashlib,json,os,subprocess,sys,tomllib
from pathlib import Path
os.umask(0o077)
os.environ.setdefault("DEVELOPER_DIR","/Applications/Xcode.app/Contents/Developer")
root=Path(__file__).resolve().parents[2]
work=root/'private/d105-work'
p=tomllib.loads((root/'upstream/profiles/os/macos-27.3-26C5035r/profile.toml').read_text())
components=json.loads((work/'components.json').read_text())
cache=work/'ipsw'/p['ipsw']['build']
images={w['name']:cache/components[w['component']][0].removesuffix('.aea') for w in p['userdata']['windows']}
def run():
    args=[sys.executable,root/'upstream/scripts/make-root-policies.py','--tree',work,'--output',work/'policies']
    for n,f in images.items():
        key=n.lower()
        with f.open('rb') as stream:
            assert stream.read(36)[32:]==b'NXSB',n
            stream.seek(0)
            assert hashlib.file_digest(stream,'sha256').hexdigest()==p['root'][key+'_image_sha256'],n
        args+=['--window',f"{n}={f}:{p['root'][key+'_volume_uuid']}"]
    subprocess.run(args,check=True)
if __name__=='__main__':run()
