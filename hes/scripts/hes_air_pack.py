"""Stage NativeMetal's read-only cache pack for the 26C5035r HES desktop."""
import hashlib
import json
from pathlib import Path
import runpy
import shutil
import struct
import subprocess
import tempfile
import zlib

ROOT = Path(__file__).resolve().parents[2]
GPU = ROOT/'private/gpu/hes-a840-render-v6'
BUNDLE = 'NativeAdrenoMetal.bundle'
EXE = 'Contents/MacOS/NativeAdrenoMetal'
RESOURCE = 'Contents/Resources'
PACK = 'air-cache.nmpack'
SEED = GPU/'air-cache-52fb007271b02043.tar.gz'
SEED_SHA = 'bb60670361d6d5b8433be8fd382d94836ed71f9a0797d52cb8a4c34a4b66996d'
TOOLS = ROOT/'NativeMetal/cpp/air-to-nir/tools'
# The 312-entry seed leaves too little room with a 4 MiB prefix. Let the
# outer LZMA encoder see one more MiB of instructions, keeping the shader
# stream compressed in RAM and the firmware payload limit unchanged.
PREFIX = 5 << 20


def entries():
    if hashlib.sha256(SEED.read_bytes()).hexdigest() != SEED_SHA:
        raise ValueError('unexpected HES A840 seed archive')
    read = runpy.run_path(str(Path(__file__).with_name('compact-air-seed.py')))['read']
    files = read(SEED)
    if len(files) != 312 or any(f[64:96].hex() != p.stem for p, f in files.items()):
        raise ValueError('A840 seed header or key mismatch')
    return files


def verify_pack(data, files):
    if data[:16] != struct.pack('<8sII', b'NMAIRPK1', len(files), 0):
        raise ValueError('bad AIR pack header')
    pos = 16 + len(files)*48
    for i, name in enumerate(sorted(files)):
        key, offset, size = struct.unpack_from('<32sQQ', data, 16 + i*48)
        if (key.hex() != name.stem or offset != pos or size != len(files[name]) or
                data[pos:pos+size] != files[name]):
            raise ValueError(f'AIR pack entry {i} differs from the seed')
        pos += size
    if pos != len(data):
        raise ValueError('extra AIR pack data')


def check_compiler(bundle):
    code = (bundle/EXE).read_bytes()
    if b'air-to-nir-v39hes2-' not in code or b'air-cache.nmpack' not in code:
        raise ValueError('NativeMetal compiler or cache version mismatch')


def stage(work):
    # Keep the known-good installed bundle immutable. Only the staged copy
    # gains resources, so it must be signed before generating the addon.
    plugin = work/'hes-metal'
    src = GPU/BUNDLE
    check_compiler(src)
    dst = plugin/BUNDLE
    resource = dst/RESOURCE
    files = entries()
    shutil.copytree(src, dst, ignore=shutil.ignore_patterns('air-cache', PACK))
    metadata = resource/'gpu-build.json'
    info = json.loads(metadata.read_bytes())
    manifest = json.loads(SEED.with_suffix('').with_suffix('.json').read_bytes())
    if (info['mesa_compiler_commit'] != manifest['mesa_commit'] or info['target'] != 'macos27'
            or info['page_size'] != 4096):
        raise ValueError('wrong NativeMetal compiler, target or loader')
    with tempfile.TemporaryDirectory(dir=work) as tmp:
        for name, data in files.items():
            path = Path(tmp)/name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
        pack_dir = runpy.run_path(str(TOOLS/'pack_air_cache.py'))['pack_dir']
        count, size, digest = pack_dir(Path(tmp), resource/PACK)
    verify_pack((resource/PACK).read_bytes(), files)
    info.update(air_cache_entries=count, air_cache_tar_sha256=SEED_SHA, air_cache_pack_sha256=digest)
    metadata.write_text(json.dumps(info, indent=2)+'\n')
    subprocess.run(['codesign','--force','--sign','-','--pagesize','4096',
                    '--identifier','org.blu-sharky.NativeAdrenoMetal',dst],check=True)
    subprocess.run(['codesign','--verify','--strict',dst],check=True)
    print('NativeMetal A840 single-file seed',count,'entries',size,'bytes',digest)
    return plugin


def verify_bundle(bundle):
    check_compiler(bundle)
    resource = bundle/RESOURCE
    files = entries()
    blob = (resource/PACK).read_bytes()
    verify_pack(blob, files)
    info = json.loads((resource/'gpu-build.json').read_bytes())
    if ((resource/'air-cache').exists() or info['air_cache_entries'] != len(files)
            or info['air_cache_tar_sha256'] != SEED_SHA or
            info['air_cache_pack_sha256'] != hashlib.sha256(blob).hexdigest()):
        raise ValueError('inconsistent A840 cache metadata')
    # Compare code independently of the regenerated resource signature.
    with tempfile.TemporaryDirectory() as tmp:
        copies = []
        for n, source in enumerate((GPU/BUNDLE/EXE, bundle/EXE)):
            copy = Path(tmp)/str(n)
            shutil.copyfile(source, copy)
            subprocess.run(['codesign','--remove-signature',copy],check=True)
            copies.append(copy.read_bytes())
        if copies[0] != copies[1]:
            raise ValueError('NativeMetal executable changed')
    print('Verified A840 shader cache entries',len(files),'in NMAIRPK1, identical plugin code')


def text_stream(body):
    # A zlib stored prefix lets the outer LZMA stream compress the dense ARM64
    # instructions. Resume DEFLATE for the tail, limiting extra boot memory.
    n = min(PREFIX, len(body))
    prefix = zlib.compressobj(0)
    tail = zlib.compressobj(9, wbits=-15)
    return (prefix.compress(body[:n]) + prefix.flush(zlib.Z_FULL_FLUSH) +
            tail.compress(body[n:]) + tail.flush() + struct.pack('>I', zlib.adler32(body)))


def store_text(addon):
    # Change just one stream. Keep the NGPUADD2 header, file order, modes,
    # paths, uncompressed sizes and all other streams intact.
    buf = bytearray(addon.read_bytes())
    magic, count, _, total = struct.unpack_from('<8sIIQ', buf)
    if magic != b'NGPUADD2' or total != len(buf):
        raise ValueError('unexpected addon header')
    pos = 24
    for _ in range(count):
        plen, _, size, packed = struct.unpack_from('<IIQQ', buf, pos)
        start = pos + 24 + ((plen+7) & ~7)
        end = start + ((packed+7) & ~7)
        if buf[pos+24:pos+24+plen] == f'GPUBundles/{BUNDLE}/{EXE}\0'.encode():
            body = zlib.decompress(buf[start:start+packed])
            stream = text_stream(body)
            if len(body) != size or zlib.decompress(stream) != body:
                raise ValueError('plugin round trip failed')
            buf[start:end] = stream + bytes(-len(stream)%8)
            struct.pack_into('<Q', buf, pos+16, len(stream))
            struct.pack_into('<Q', buf, 16, len(buf))
            if len(buf) > 64 << 20:
                raise ValueError('addon exceeds firmware limit')
            addon.write_bytes(buf)
            print('HES GPU addon',len(buf),'bytes, executable stream',packed,'->',len(stream))
            return
        pos = end
    raise ValueError('missing NativeMetal executable')
