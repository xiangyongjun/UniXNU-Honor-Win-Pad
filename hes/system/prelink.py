"""Build the macOS profile's full extension set with the HES native kernel."""
from policies import root,work,p,hashlib,sys,subprocess
import json
tree=root/'upstream/out/hes/macos-27.3-26C5035r/hes_macos/tree'
spec=p['kernel']['prelink']
native=tree/spec['kernel']
cache=root/'private/d12-work/mac17j'
assert hashlib.sha256(cache.read_bytes()).hexdigest()==spec['kernelcache_sha256']
assert hashlib.sha256(native.read_bytes()).hexdigest()==json.loads((root/'private/d104-work/kernel.json').read_text())['inputs']['native_sha256']
args=[sys.executable,root/'hes/scripts/hes-aes-link.py','--kernel',native,'--prelinked',cache,'--slide=0','--early-security-init',spec['early_security_init']]
for name in spec['roots']:args+=['--root',name]
subprocess.run([*args,'--output',work/'kernel.macho'],cwd=tree,check=True)
display=work/'display'
display.mkdir(exist_ok=True)
(display/'original-addresses.S').write_bytes((root/'private/d104-work/display/original-addresses.S').read_bytes())
subprocess.run([sys.executable,root/'hes/display/verify.py',work],cwd=root,check=True)
