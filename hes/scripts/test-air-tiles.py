"""Exercise QuartzCore and SkyLight with the A840 host-mock Metal driver.

Use --boot to replay the exact signed plugin's pack from a release. Host
transport records commands and emits the A840 PM4 stream without a device.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import os
from pathlib import Path
import runpy
import subprocess
import tempfile

import hes_air_pack as air
import hes_metal


def use_real_draw_state(source):
    # The host transport emits a four-word stand-in for CP_SET_DRAW_STATE.
    # Keep the mock allocator and transport, but dispatch both PSO compilers
    # to the exact Gen8 C++ code in this temporary macOS test build.
    path = source/'rust/native-metal-v2-ffi/src/lib.rs'
    text = path.read_text()
    abi = text[text.index('    fn nm_pm4_a740_compile_pso_draw_state('):
               text.index('    fn nm_pm4_a740_profile_arm(')]
    if abi.count('    fn ') != 2:
        raise RuntimeError('NativeMetal PSO ABI changed')
    for suffix in ('', '_binning'):
        start = text.index(f'fn nm_v2_compile_pso_draw_state{suffix}(')
        end = text.index('\n}', start)
        fn = text[start:end]
        flag = 'not(feature = "host-mock")'
        if fn.count(flag) != 2 or '0x0000_A740' not in fn:
            raise RuntimeError('NativeMetal host PSO compiler changed')
        text = text[:start]+fn.replace(flag,'feature = "host-mock"')+text[end:]
    path.write_text(text+'\n#[cfg(feature = "host-mock")]\nunsafe extern "C" {\n'+abi+'}\n')


def build_host(work, host, builder):
    source = hes_metal.stage(work)
    mesa = builder['DEFAULT_MESA_SRC']
    env = builder['check_env'](builder['DEFAULT_MESA_ARM64E'], mesa, target='macos27')
    if not env['ok']:
        raise RuntimeError(env['errors'])
    tools = env['tools']
    builder['ensure_host_mesa_compiler_archives'](host, mesa, tools)
    use_real_draw_state(source)
    target = work/'cargo'
    subprocess.run([tools['cargo'], 'build', '--locked', '--offline', '--manifest-path',
                    source/'Cargo.toml', '-p', 'native-metal-v2-ffi', '--features',
                    'host-mock,hes-a840-only', '--config', 'profile.dev.debug=0',
                    '--config', 'profile.dev.incremental=false'], check=True,
                   env=dict(os.environ, CARGO_TARGET_DIR=str(target)))
    # Use the driver's own list, with the same generation as the HES target.
    sources = runpy.run_path(str(source/'tools/run_objc_tests.py'))
    driver = source/'objc/NativeAdrenoMetalV2'
    pm4 = source/'cpp/pm4-a740'
    shader = source/'cpp/air-to-nir'
    common = [tools['clang++'], '-isysroot', tools['sdk'], '-std=c++20', '-O1',
              '-DNM_HES_A840_ONLY=1', '-DNM_V2_HOST_TEST=1', '-Wno-deprecated-declarations',
              '-Wno-missing-field-initializers']
    for path in (source/'schema/include', pm4/'include', pm4/'third_party/mesa-registers/generated',
                 driver, shader/'src', shader/'include'):
        common.extend(['-I', path])
    mesa_flags = ['-DNM_AIR_HAS_MESA=1', '-DNDEBUG', '-DHAVE_FUNC_ATTRIBUTE_PACKED=1',
                  '-DUTIL_ARCH_LITTLE_ENDIAN=1', '-DUTIL_ARCH_BIG_ENDIAN=0', '-DHAVE_PTHREAD=1',
                  '-DHAVE_TIMESPEC_GET=1', '-DHAVE_STRUCT_TIMESPEC=1']
    for root, directories in (
            (mesa, ['include', 'src', 'src/compiler', 'src/compiler/nir', 'src/freedreno',
                    'src/freedreno/common', 'src/freedreno/ir3']),
            (host, ['src', 'src/compiler', 'src/compiler/nir', 'src/freedreno/ir3', 'src/freedreno/isa'])):
        for subdir in directories:
            mesa_flags.extend(['-isystem', root/subdir])

    def compile_source(path):
        flags = ['-fobjc-arc'] if path.suffix == '.mm' else []
        if path.is_relative_to(shader):
            flags.extend(mesa_flags)
        obj = work/(path.stem+'.o')
        subprocess.run([*common, *flags, '-c', path, '-o', obj], check=True)
        return obj

    # The upstream AIR fixtures target A740 explicitly. Retarget the chip
    # arguments only in this temporary source tree, then link the entire
    # suite against the very same AIR objects as the Metal replay.
    suite = shader/'tests/test_air_v6_unit.cpp'
    fixture = suite.read_text()
    if 'dev_id.chip_id = NM_AIR_CHIP_ADRENO_740;' not in fixture:
        raise RuntimeError('AIR unit target changed, check the HES chip selection')
    suite.write_text(fixture.replace('NM_AIR_CHIP_ADRENO_740', 'NM_AIR_CHIP_ADRENO_840')
                            .replace('A740 0x43050a01', 'A840 0x44050a31'))
    compiler = [shader/'src'/s for s in sources['AIR_SOURCES']]
    files = [air.ROOT/'hes/tests/air_host.mm', air.ROOT/'hes/tests/air_tiles.mm']
    files.extend(pm4/s for s in sources['PM4_SOURCES'] if '_g7.' not in s)
    with ThreadPoolExecutor(max_workers=4) as pool:
        unit_obj, *objects = pool.map(compile_source, [suite, *compiler, *files])
    archives = [host/lib for lib in builder['MESA_COMPILER_ARCHIVES']]
    unit = work/'test-air-unit'
    subprocess.run([*common, unit_obj, *objects[:len(compiler)], *archives,
                    '-lpthread', '-lz', '-o', unit], check=True)
    libs = [target/'debug/libnative_metal_v2_ffi.a', *archives]
    libs.extend(['-F'+str(tools['sdk'])+'/System/Library/PrivateFrameworks',
                 '-Wl,-weak_framework,IOGPU', '-lpthread', '-lz'])
    for name in ['Foundation', 'Metal', 'IOSurface', 'IOKit', 'OSLog', 'QuartzCore']:
        libs.extend(['-framework', name])
    exe = work/'test-air-tiles'
    subprocess.run([*common, *objects, *libs, '-o', exe], check=True)
    return unit, exe


def run(work, args):
    libs = {}
    for rel, expected in hes_metal.LIBS.items():
        path = args.os_root/rel
        with path.open('rb') as f:
            if hashlib.file_digest(f, 'sha256').hexdigest() != expected:
                raise ValueError(f'Wrong 26C5035r library {path}')
        libs[path.name] = path
    if args.boot:
        unpack = runpy.run_path(str(Path(__file__).with_name('test-air-pack.py')))['unpack']
        bundle = unpack(args.boot, work)
    else:
        bundle = air.stage(work)/air.BUNDLE
    air.verify_bundle(bundle)
    pack = bundle/air.RESOURCE/air.PACK
    builder = runpy.run_path(str(hes_metal.BUILDER))
    unit, exe = build_host(work, args.mesa_host or work/'mesa-host', builder)
    env = {k: v for k, v in builder['clean_compiler_env']().items()
           if not k.startswith(('NM_', 'NATIVE_METAL_'))}
    env['TMPDIR'] = str(work)
    subprocess.run([unit], cwd=work, env=env, check=True)
    env.update(NATIVE_METAL_CACHE_DIR=str(work/'writable'), NATIVE_METAL_AIR_CACHE_ONLY='1',
               NATIVE_METAL_SEED_CACHE_PACK=str(pack), NATIVE_METAL_SEED_CACHE_DIR=str(work/'absent'),
               NATIVE_METAL_DIAG_LOG=str(work/'driver.log'))
    (work/'writable').mkdir()
    for inline in (False,True):
        print('Checking inline pipeline state' if inline else 'Checking precompiled pipeline state')
        result = subprocess.run([exe, libs['default.metallib'], libs['SkyLightShaders.air64.metallib']],
                                env=dict(env,NM_DISABLE_SDS='1') if inline else env,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        print(result.stdout, end='')
        result.check_returncode()
        if ('AIR compile failed' in result.stdout or 'newComputePipelineState -> nil' in result.stdout
                or any((work/'writable').rglob('*.nmir3'))):
            raise RuntimeError('tile dispatch used an uncached shader')
    print('A840 pack-only Metal host replay passed')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--os-root', type=Path, required=True)
    parser.add_argument('--boot', type=Path)
    parser.add_argument('--mesa-host', type=Path, help='reuse the Mesa host compiler build')
    options = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix='hes-tile-') as directory:
        run(Path(directory), options)
