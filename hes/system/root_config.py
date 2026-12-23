"""Set paired BSD root-audit compilation options for the HES verified driver."""
import os
from pathlib import Path
folder=Path('out/hes/macos-27.3-26C5035r/hes_macos')
cfg=folder/'.config'
root=os.getenv('HES_SYSTEM_ROOT')=='1'
data=os.getenv('HES_DATA_ROOT')=='1'
if data:assert root
if root:
    assert os.getenv('HES_ACTIVE_BATCH')=='1'
    s=cfg.read_text()
    if os.getenv('HES_PAGE_SIZE')=='16384':
        assert 'CONFIG_XNU_ARM64_16K_PAGES=n' in s
        s=s.replace('CONFIG_XNU_ARM64_16K_PAGES=n','CONFIG_XNU_ARM64_16K_PAGES=y')
        s=s.replace('CONFIG_XNU_NATIVE_CS_HASH_CACHE=y','CONFIG_XNU_NATIVE_CS_HASH_CACHE=n')
    assert s.count('CONFIG_XNU_SOURCE_STORAGE=n')==1
    if data:
        for flag in ('NATIVE_RAM_BLOCK','OWNER_DATA_MOUNT'):
            key='CONFIG_XNU_'+flag+'='
            assert s.count(key+'n')==1
            s=s.replace(key+'n',key+'y')
        s+='\nCONFIG_XNU_OWNER_DATA_VOLUME_UUID="809AC3EC-0EB2-4F58-9734-2EF2161C0FF9"\n'
    if os.getenv("HES_DESKTOP")=="1":
        assert data and s.count("CONFIG_XNU_NATIVE_ADRENO=n")==1
        s=s.replace("CONFIG_XNU_NATIVE_ADRENO=n","CONFIG_XNU_NATIVE_ADRENO=y")
    cfg.write_text(s.replace('CONFIG_XNU_SOURCE_STORAGE=n','CONFIG_XNU_SOURCE_STORAGE=y')+
                   '\nCONFIG_XNU_OWNER_ROOT_AUDIT=y\nCONFIG_XNU_OWNER_ROOT_TRUST=y\nCONFIG_XNU_OWNER_CACHE_MOUNT=y\nCONFIG_XNU_OWNER_CACHE_STARTUP=y\nCONFIG_XNU_OWNER_UNION_SYSTEMOS=y\nCONFIG_XNU_OWNER_BOOT_MANIFEST=y\n')
obj=folder/'tree/build/xnu/ios-obj/DEVELOPMENT_ARM64_BCM2837'
# Avoid recycling objects built with incompatible scheduler structures.
edge=os.getenv('HES_EDGE')=='1'
if obj.parent.exists() and (obj.parent/'.hes-edge').exists()!=edge:
    # Keep at most one inactive object tree, even across repeated switches.
    cached=obj.parent.with_name('ios-obj-smp' if edge else 'ios-obj-edge')
    if cached.exists():raise RuntimeError(f'unexpected inactive object tree: {cached}')
    obj.parent.rename(cached)
if not obj.parent.exists():
    wanted=obj.parent.with_name('ios-obj-edge' if edge else 'ios-obj-smp')
    if wanted.exists():
        assert (wanted/'.hes-edge').exists()==edge
        wanted.rename(obj.parent)
if edge:
    obj.parent.mkdir(parents=True,exist_ok=True)
    (obj.parent/'.hes-edge').touch()
if root: obj.mkdir(parents=True, exist_ok=True)
stamp=obj/'.hes-owner-root'
if root or stamp.exists():
    for name in ('bsd_init','vfs_syscalls'):
        (obj/'bsd/DEVELOPMENT'/(name+'.o')).unlink(missing_ok=True)
    if root:stamp.write_text('1')
    else:stamp.unlink()
# Object flags are not part of XNU make's dependency graph.
for unit in ('arm_init','start'):
    (obj/'osfmk/DEVELOPMENT'/(unit+'.o')).unlink(missing_ok=True)
