"""Resolve raw HES WindowServer trace PCs using the exact packaged SystemOS."""
import argparse, hashlib, json, subprocess, tempfile, tomllib
from pathlib import Path

root = Path(__file__).resolve().parents[2]
work = root / 'private/d105-work'
profile = tomllib.loads((root/'upstream/profiles/os/macos-27.3-26C5035r/profile.toml').read_text())
parser = argparse.ArgumentParser()
parser.add_argument('--slide', type=lambda x: int(x, 16), required=True)
parser.add_argument('pcs', nargs='*', type=lambda x: int(x, 16))
args = parser.parse_args()
if not 0 <= args.slide <= 0x20000000:
    parser.error('invalid shared cache slide')
entry = next(e for e in json.loads((work/'layout.json').read_text())['entries'] if e['name']=='SystemOS')
with tempfile.TemporaryDirectory(dir=work) as tmp:
    directory = Path(tmp)
    image = directory/'SystemOS.dmg'
    mount = directory/'mount'
    mount.mkdir()
    digest = hashlib.sha256()
    with (work/'hes-system.shngroot').open('rb') as src, image.open('xb') as out:
        src.seek(entry['offset'])
        left = entry['bytes']
        while left:
            chunk = src.read(min(left, 8388608))
            if not chunk:
                raise EOFError('short SystemOS')
            digest.update(chunk)
            out.write(chunk)
            left -= len(chunk)
    if digest.hexdigest() != profile['root']['systemos_image_sha256']:
        raise ValueError('SystemOS hash mismatch')
    run = subprocess.run
    run(['hdiutil','attach','-readonly','-nobrowse','-mountpoint',mount,image],check=True,stdout=subprocess.DEVNULL)
    try:
        cache = mount/'System/Library/dyld/dyld_shared_cache_arm64e'
        if not cache.resolve(strict=True).is_relative_to(mount.resolve()):
            raise ValueError('invalid cache location')
        tool = work/'bin/ipsw'
        if not args.pcs:
            symbols = subprocess.check_output([tool,'dyld','symaddr',cache,'--image','SkyLight'],text=True)
            print('SkyLight symbol lines',len(symbols.splitlines()))
            print(*[s for s in symbols.splitlines() if 'WSSystemCanCompositeWithMetal' in s],sep='\n')
        for pc in args.pcs:
            addr = pc-args.slide
            print(f'{pc:#x} -> {addr:#x}',flush=True)
            # A saved arm64 link register points just past the four-byte BL.
            # Restrict the diagnosis to the specific call site in this SystemOS.
            if (entry['sha256'] == digest.hexdigest() ==
                    '14330ed990fe7022114b10718f4defe3049d49b6e5d52fd3ac71a487541cd1f3'
                    and addr == 0x1828dff34):
                print('SkyLight WSSystemCanCompositeWithMetal: return address after '
                      'abort at 0x1828dff30 (no suitable Metal device)',flush=True)
            if (entry['sha256'] == digest.hexdigest() ==
                    '14330ed990fe7022114b10718f4defe3049d49b6e5d52fd3ac71a487541cd1f3'
                    and addr in (0x182886a28,0x182886a48)):
                condition='texture != nil' if addr==0x182886a48 else 'device != nil'
                print(f'SkyLight WSCompositeDestinationCreateWithMetalTexture '
                      f'assertion at {addr-4:#x}: {condition}',flush=True)
            if 0x180000000 <= addr < 0x34c168000:
                run([tool,'dyld','a2s',cache,hex(addr),'-i','--cache',directory/'symbols.a2s'],check=True)
            else:
                print('outside shared cache')
    finally:
        run(['hdiutil','detach',mount],check=True)
