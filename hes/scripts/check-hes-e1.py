"""Offline release check for a completed HES E1 diagnostic build."""
from pathlib import Path
import hashlib,sys,subprocess,tomllib
root=Path(__file__).resolve().parents[2]
build=Path(sys.argv[1]).resolve()
work=build/'d121-work'
out=build/'hes-d121'
assert (build/'status').read_text().strip()=='verified'
subprocess.run(['shasum','-a','256','-c','SHA256SUMS'],cwd=out,check=True)
subprocess.run([sys.executable,'hes/display/verify.py',work],cwd=root,check=True)
kernel=(work/'kernel.macho').read_bytes()
rev=next(r for r in ('E9','E8','E7','E6','E5','E4','E3','E2','E1') if ('D121  '+r).encode() in kernel)
if rev in ('E4','E5','E6','E7','E8','E9'):
    sys.path.insert(0,str(root/'upstream/kits/XnuPrelink'))
    from kc_image import Image
    assert 'com.apple.security.sandbox' in Image(kernel).entries
    if rev in ('E7','E8','E9'): assert all(b'OD mkdir '+x+b' pid=' in kernel for x in b'path mac auth lookup create'.split())
    if rev in ('E6','E7','E8','E9'): assert b'OD %d %s err=%d' in kernel
    if rev in ('E5','E6','E7','E8','E9'):
        subprocess.run([sys.executable, '-B', root/'hes/scripts/audit-hes-components.py', work/'kernel.macho'], check=True)
if rev in ('E2','E3','E4','E5','E6','E7','E8','E9'):
    for marker in [b'_hesDemandPages',b'_hesAheadPages',b'_hesCachePages']:
        assert marker in kernel,marker
for marker in [b'D121  '+rev.encode(),b'AKS selector=',b'AKS stage=',b'EN0 state=',b'_sheng_ethernet_probe',b'_native_keystore_probe',b'SHIM inflate=',b'timebase-hz',b'_hes_important']:
    assert marker in kernel,marker
cfg=tomllib.loads((work/'hes/board.toml').read_text())['payload']
args=set(cfg['kernel_args'])
required={'offline-key-events=1','aks=1','ethernet=1','timebase-hz=24000000','apfs-boot-shim=1','native-ufs-root=1'}
import json
page=json.loads((work/'kernel.json').read_text())['page_size']
assert page in (4096,16384)
if page==4096:
    assert b'cs-lazy' in kernel
    required.add('cs-lazy=1')
else:
    assert b'cs-lazy' not in kernel and not any(x.startswith('cs-lazy=') for x in args)
    required.update(['offline-mobile-graphics-load=1','offline-legacy-register=1','offline-legacy-gop=1','offline-legacy-cpu-present=1'])
assert not required-args,required-args
assert not any(x.startswith(('iceufs_write=', 'data-reset=', 'timebase-user=')) for x in args)
if 'smp=1' in args:
    assert {'armcpu-spi-ipi=1','armcpu-self-ipi=1'}<=args
    if 'gpu-metal=1' in args:
        assert {'hes-gpu=11','gpu-addon=1'}<=args
        assert not any(x.startswith('data-persist=') for x in args)
    else:
        assert 'hes-gpu=10' in args
        assert [x for x in args if x.startswith('data-persist=')]==['data-persist=2']
    for marker in (b'_hes_adreno840_probe',b'_armcpu_smp_running',b'_hesStoreBind',b'_hesStoreIssue',b'_native_data_persist_state'):
        assert marker in kernel,marker
else:
    assert not any(x.startswith('data-persist=') for x in args)
assert hashlib.sha256((work/'trust.bin').read_bytes()).hexdigest() in cfg['trust_cache_sha256']
assert b'bootshim/apfs_boot_util' in (work/'bootshim.bin').read_bytes()
print(rev,'kernel markers, launch arguments, APFS helper and trust digest OK')
