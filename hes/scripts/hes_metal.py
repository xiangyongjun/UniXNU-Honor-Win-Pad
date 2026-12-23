"""Build or test the HES A840 overlay without editing the NativeMetal checkout."""
import argparse
import hashlib
import os
from pathlib import Path
import runpy
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT/'NativeMetal'
PATCH = ROOT/'hes/gpu/hes-a840-render.patch'
BUILDER = ROOT/'upstream/scripts/build-native-metal-plugin.py'
LIBS = {
    'System/Library/PrivateFrameworks/SkyLight.framework/Versions/A/Resources/SkyLightShaders.air64.metallib':
        '5ce42e4917a98d0d7cb8df5a632f6df995e725a8384f845f1b2f48302300f9c9',
    'System/Library/Frameworks/QuartzCore.framework/Versions/A/Resources/default.metallib':
        '0752419eaf1fa55490b9f2c42d22018fb02182c34bde13c1d5ef56c98bd2fad9',
}


def stage(work):
    # Include local Gen8 changes that are not in the upstream Git commit.
    src = work/'NativeMetal'
    src.mkdir()
    for name in ('cpp', 'manifests', 'objc', 'rust', 'schema', 'tools'):
        shutil.copytree(SOURCE/name, src/name, symlinks=True,
                        ignore=shutil.ignore_patterns('__pycache__', 'target', '.git'))
    for name in ('Cargo.lock', 'Cargo.toml', 'LICENSE'):
        shutil.copyfile(SOURCE/name, src/name)
    rev = subprocess.check_output(['git', '-C', SOURCE, 'rev-parse', 'HEAD'])
    (src/'.driver-rev').write_bytes(rev)
    subprocess.run(['git','apply','--whitespace=error',PATCH], cwd=src, check=True,
                   env=dict(os.environ, GIT_CEILING_DIRECTORIES=str(work.resolve())))
    return src


def build(os_root, dest):
    import hes_air_pack as air
    os.environ.update(HES_A840_ONLY='1', PYTHONDONTWRITEBYTECODE='1')
    if dest.exists():
        raise FileExistsError(dest)
    dest.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=dest.parent, prefix='.hes-metal-') as td:
        work = Path(td)
        src = stage(work)
        for rel, expected in LIBS.items():
            lib = os_root/rel
            with lib.open('rb') as f:
                if hashlib.file_digest(f, 'sha256').hexdigest() != expected:
                    raise ValueError(f'Need 26C5035r OS volume library {rel}')
            target = work/'os'/rel
            target.parent.mkdir(parents=True, exist_ok=True)
            target.symlink_to(lib.resolve())
        builder = runpy.run_path(str(BUILDER))
        mesa = builder['DEFAULT_MESA_SRC']
        env = builder['check_env'](builder['DEFAULT_MESA_ARM64E'], mesa, target='macos27')
        if not env['ok']:
            raise RuntimeError(env['errors'])
        out = work/'result'
        tar = builder['ensure_desktop_seed_air_cache_tar'](
            src, mesa, work/'host', env['tools'], work/'os', out)
        if (not tar or tar.name != air.SEED.name or
                hashlib.sha256(tar.read_bytes()).hexdigest() != air.SEED_SHA):
            raise ValueError(f'Unexpected desktop shaders from {tar}')
        subprocess.run([sys.executable, '-B', BUILDER, '--source', src, '--target', 'macos27',
                        '--pagesize', '4096', '--work', work/'target', '--no-seed-cache',
                        '--out', out/air.BUNDLE], check=True)
        air.check_compiler(out/air.BUNDLE)
        out.rename(dest)


if __name__ == '__main__':
    import hes_air_pack
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--os-root', type=Path, required=True, help='26C5035r OS root or extracted library tree')
    ap.add_argument('--out', type=Path, default=hes_air_pack.GPU)
    args = ap.parse_args()
    build(args.os_root.resolve(), args.out.resolve())
