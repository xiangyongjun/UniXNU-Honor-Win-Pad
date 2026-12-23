from pathlib import Path

def volatile_ram_source(source):
    # The large SeedDisk branch can only read until a persistent store attaches.
    # Keep its seed digest, then use upstream ramSparseIO and its normal teardown.
    anchor = '    memory=nullptr;\n  }else{\n  if(sparse.pages){'
    if (source.count(anchor) != 1 or source.count('#include "DirectDisk.h"') != 1 or
            not source.index('seedIdentity(big,') < source.index(anchor) < source.index('memcpy(native_ram_block_seed_sha256,')):
        raise ValueError('Review NativeRamBlock seed import before building HES')
    setup = '''    struct VolatileIndex {
      void *zero(size_t n) { return IOMallocZero(n); }
      void release(void *p, size_t n) { IOFree(p, n); }
    } indexOps;
    if (!hesVolatileData(big, sparse, indexOps)) return false;
    isBig = false;
    IOLog("HES writable RAM Data ready\\n");
'''
    return source.replace('#include "DirectDisk.h"', '#include "DirectDisk.h"\n#include "volatile_data.h"').replace(anchor, setup + anchor)

def pooled_ram_source(source):
    """Apply only after volatile_ram_source, with the read-only store probe."""
    def replace(old, new):
        nonlocal source
        if source.count(old) != 1:
            raise ValueError('Review HES RAM disk integration at ' + old[:70])
        source = source.replace(old, new)

    replace('#include "volatile_data.h"', '''#include "ram_pages.h"
extern "C" void hes_record(const char *);
extern "C" uint32_t hesVmMode __asm__("_vm_compressor_mode");
extern "C" unsigned int hes_upl_4k[2];''')
    # Share the read-only zero page across the digest, seed read and write paths.
    for following in ('\n    for(uint64_t i=0;i<logical/4096;', '\n      uint64_t done=0,offset=block*512;'):
        replace('static const uint8_t zero[4096]={};' + following,
                'const uint8_t *zero=hesRamZero;' + following)
    decl = '  IOReturn doAsyncReadWrite(IOMemoryDescriptor *'
    replace(decl, '#include "ram_device.inc"\n' + decl)
    # The HES 16 GiB seed is already sparse. Import straight into batches
    # and record the reverse map while the sorted seed index still exists.
    replace('if(!big.index||!big.page||!seedImportSparse(big,memory,bytes,ops))return false;',
            '''ramPages.enabled = (logical == (1ULL << 34));
      if (!big.index || !big.page) return false;
      if (ramPages.enabled) {
        if (!seedImportSparse(big, memory, bytes, ramPages)) return false;
        ramPages.indexSeed(big);
      } else if (!seedImportSparse(big, memory, bytes, ops)) return false;''')
    anchor = '    isBig = false;'
    replace(anchor, anchor + '''
    if (ramPages.enabled) {
      OSDictionary *features = OSDictionary::withCapacity(1);
      if (features && features->setObject(kIOStorageFeatureUnmap, kOSBooleanTrue))
        setProperty(kIOStorageFeaturesKey, features);
      OSSafeReleaseNULL(features);
      reportPages(true);
    }''')
    # The persistent loader owns individual pages. Never let it mix those
    # pages into a pooled disk, even if the store provider changes later.
    replace('    if (mode && (sparse.pages || isBig)', '    if (!ramPages.enabled && mode && (sparse.pages || isBig)')
    io = '    actual=ramSparseIO(sparse,write,block*512,bytes,ops,noMemory);'
    replace(io, '''    if (ramPages.enabled && write) {
      actual = ramPages.write(sparse, block*512, bytes, ops, noMemory);
      reportPages();
    } else {
    ''' + io + '\n    }')
    replace('  if (isBig) {\n    for (uint64_t k = 0; k < big.count; ++k)',
            '  ramPages.clear();\n  if (isBig || big.index || big.page) {\n    if (!ramPages.enabled) for (uint64_t k = 0; k < big.count; ++k)')
    loop = '    for(uint64_t i=0;i<sparse.bytes/4096;++i)if(sparse.pages[i])'
    replace(loop, '    if (!ramPages.enabled) ' + loop.lstrip())
    return source

def build(tree,out,pkg,compile_cpp,make_late,objcopy):
    import runpy
    checkout=Path(__file__).resolve().parents[2]
    feed=runpy.run_path(str(checkout/'hes/package/recipe.py'))['pinned_feed']
    storage=feed(checkout,tree,'IOStorageFamily')
    headers_inc=tree/'build/storage-abi/include'
    osx_hdr = out / 'macos-target.h'
    osx_hdr.write_text(
        '/* Generated: macOS IOStorageFamily ABI on the iOS-triple arm64e kernel. */\n'
        '#include <TargetConditionals.h>\n'
        '#undef TARGET_OS_OSX\n'
        '#define TARGET_OS_OSX 1\n'
    )

    # Patch IOBlockStorageDevice.cpp to register late as "UniXNUBlockStorageDevice" under Apple's IOBlockStorageDevice
    base_cpp = out / 'IOBlockStorageDevice.cpp'
    original = (storage / 'IOBlockStorageDevice.cpp').read_text()
    macro = 'OSDefineMetaClassAndAbstractStructors(IOBlockStorageDevice,IOService)'
    if original.count(macro) != 1:
        raise SystemExit('IOBlockStorageDevice.cpp registration macro mismatch')
    base_cpp.write_text(original.replace(macro, '''
extern "C" const OSMetaClass *native_source_storage_parent(void);
extern "C" const uint32_t iceland_expected_ioblockstoragedevice_size = sizeof(IOBlockStorageDevice);
OSDefineMetaClassWithInit(IOBlockStorageDevice, IOService, )
IOBlockStorageDevice::MetaClass::MetaClass()
    : OSMetaClass("UniXNUBlockStorageDevice", native_source_storage_parent(), sizeof(IOBlockStorageDevice)) {}
OSDefineAbstractStructors(IOBlockStorageDevice, IOService)
OSDefineOperatorMethods(IOBlockStorageDevice)
'''))


    import runpy
    runpy.run_path(str(pkg.parent.parent/'hes/system/page_hashes.py'))['generate'](out/'PagePins.inc')
    result=[]
    import os
    sources=[base_cpp,pkg.parent.parent/'hes/system/HesWindow.cpp']
    flags=[]
    if os.getenv('HES_DATA_ROOT')=='1':
        ram=pkg.parent.parent/'upstream/drivers/RamBlock/NativeRamBlock.cpp'
        flags=['-DHES_DATA_ROOT=1','-I',str(ram.parent),'-I',str(tree/'.cache/xnu-work/osfmk')]
        if os.getenv('HES_DESKTOP')=='1' and os.getenv('HES_METAL')=='1':
            generated=out/ram.name
            source=volatile_ram_source(ram.read_text())
            if os.getenv('HES_STORE_PROBE')=='1':
                source=pooled_ram_source(source)
            generated.write_text(source)
            ram=generated
            flags+=['-I',str(pkg.parent.parent/'hes/system')]
        sources.append(ram)
    if os.getenv('HES_UFS_WIDE')=='1':flags.append('-DHES_UFS_WIDE=1')
    if os.getenv('HES_DESKTOP')=='1':flags.append('-DHES_DESKTOP=1')
    if os.getenv('HES_STORE_PROBE')=='1':
        assert all(os.getenv(k)=='1' for k in ('HES_DESKTOP','HES_DATA_ROOT','HES_METAL','HES_PERSONA_DIAG'))
        flags.append('-DHES_STORE_PROBE=1')
    for src in sources:
        obj=out/(src.stem+'.o')
        late=out/(src.stem+'.late.o')
        compile_cpp(src,obj,flags+['-I',str(out),'-I',str(headers_inc),'-include',str(osx_hdr),'-Wno-error'])
        make_late(objcopy,obj,late,src.name)
        result.append(late)
    return result
