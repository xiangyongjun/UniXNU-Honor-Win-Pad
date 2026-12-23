"""Build HES touch code with the same XNU recipe as the display."""
from pathlib import Path
import os,sys,tempfile
root=Path(__file__).resolve().parents[2]
local=root/'hes/package'

def build(env):
    pkg=env['pkg']
    dest=env['out']/'touch'
    dest.mkdir(exist_ok=True)
    spi=root/'upstream/drivers/QcomGeniSpi'
    hid=root/'ShengHidInput'
    # Reuse only Iceland's OS-specific IOHIDDevice ABI adapter. No tablet
    # firmware, board constants, probe or power policy from Iceland.
    template=(pkg/'touch/build_touch.py').read_text()
    body=template[template.index('    # 3. Compile NativeHidInput'):template.index("    print(f'SUCCESS IcelandTouch")]
    import subprocess
    sdkdir=subprocess.check_output(['xcrun','--sdk','macosx','--show-sdk-path'],text=True).strip()
    body=body.replace("sdk_usr_hdr = tree / '.cache/fakeroot/usr/include'","sdk_usr_hdr = Path(sdkdir)/'usr/include'")
    body=body.replace("'-DNATIVE_HID_SOURCE_API=1',","'-DNATIVE_HID_SOURCE_API=1','-DXNU_TARGET_OS_OSX=1','-D__MACTYPES__','-idirafter',str(Path(sdkdir)/'System/Library/Frameworks/Kernel.framework/Headers'),'-I',str(hid),'-Wno-deprecated-declarations',")
    src=(hid/'NativeHidInput.cpp').read_text()
    match='entry->metaCast("IOHIDEventDriver")'
    if src.count(match)!=1:raise ValueError('HID event lookup changed')
    src=src.replace(match,'('+match+' || entry->metaCast("IOHIDEventService"))')
    # Default to the Iceland combined collection while respecting split mode.
    opt='touchEnabled=!touchOnly && split!=1 && PE_parse_boot_argn("touch-hid",&touch,sizeof(touch)) && touch==1;'
    if src.count(opt)!=1:raise ValueError('HID collection selection changed')
    src=src.replace(opt,'touchEnabled=!touchOnly && split!=1 && (!PE_parse_boot_argn("touch-hid",&touch,sizeof(touch)) || touch==1);')
    for before,after in [('30480','23040'),('20320','36864'),('3048','1440'),('2032','2304'),('Offline touch digitizer','HONOR WIN Pad Touch'),('Offline HID input probe','HONOR WIN Pad Input')]:
        src=src.replace(before,after)
    (dest/'NativeHidInput.cpp').write_text('typedef unsigned char Byte;\n'+src)
    # Refer links in a copied XNU build may still name the original volume.
    import runpy
    feed=runpy.run_path(str(local/'recipe.py'))['pinned_feed'](root,env['tree'],'IOHIDFamily')
    body=body.replace("(tree / 'refer/IOHIDFamily').resolve()", "feed")
    body=body.replace("for h in sorted(src_sub.glob('*.h')):", "for h in sorted(src_sub.glob('*.h')):\n            if h.name.startswith('._'): continue")
    ns=dict(env,feed=feed,abi_sha=env['abi']['kernelcache_sha256'],pure_target=env['PURE_TARGET'],
            touch_dir=local,touch_out=dest,sheng_hid=dest/'NativeHidInput.cpp',hid=hid,sdkdir=sdkdir)
    exec('if True:\n'+body,ns)
    objects=[dest/n for n in ('NativeHidInput.late.o','hid-bindings.o','hid-addresses.o')]
    flags=('-I',str(spi),'-I',str(root/'sheng/package'),'-I',str(local),'-DHES_GOODIX=1')
    if os.getenv('HES_AUTO_LOGIN')=='1':
        flags+=('-DHES_TOUCH_AFTER_DESKTOP=1',)
    if os.getenv('HES_JOINT_USB')=='1':
        flags+=('-DHES_TOUCH_GPI=1',)
    for src in (spi/'GeniSpi.c',root/'sheng/package/QcomRpmh.c'):
        obj=dest/(src.stem+'.o')
        env['compile_c'](src,obj,flags)
        objects.append(obj)
    for name in ('HesInput','HesTouch','HesGoodix','HesThp','HesTouchBoard'):
        obj=dest/(name+'.o')
        env['compile_cpp'](local/(name+'.cpp'),obj,flags)
        objects.append(obj)
    return objects

if __name__=='__main__':
    pkg=root/'iceland/package'
    builder=pkg/'build-iceland-legacy-display.py'
    tree=next(root.glob('upstream/out/hes/*/*/tree'))
    os.environ['PATH']='/opt/homebrew/opt/llvm/bin:'+os.environ['PATH']
    os.environ['DEVELOPER_DIR']='/Applications/Xcode.app/Contents/Developer'
    os.environ['CCC_OVERRIDE_OPTIONS']='#+-Wno-incompatible-sysroot x-Wno-unused-but-set-global'
    with tempfile.TemporaryDirectory(dir=root/'private') as tmp:
        sys.argv=[str(builder),'--tree',str(tree),'--device',str(pkg.parent)]
        code=builder.read_text().split('    renames = []')[0]
        code=code.replace("out = tree / 'build/native-legacy-display'",'out = Path(tmp)')
        import runpy
        code=runpy.run_path(str(local/'recipe.py'))['relocate'](code,root,True)
        exec(code+'    print(build(dict(globals(),**locals())))\nmain()\n',dict(globals(),__file__=str(builder)))
