"""Build just the Iceland display components with the HES XNU compile recipe."""
from pathlib import Path
import hashlib, json, os, sys
root=Path(__file__).resolve().parents[2]
os.chdir(root)
os.environ['PATH']='/opt/homebrew/opt/llvm/bin:'+os.environ['PATH']
os.environ['DEVELOPER_DIR']='/Applications/Xcode.app/Contents/Developer'
tree=next(root.glob('upstream/out/hes/*/*/tree'))
pkg=root/'iceland/package'
out=root/'private/d103-work/display'
out.mkdir(parents=True,exist_ok=True)
abi=json.loads((pkg/'legacy-display-26C5035r.json').read_text())
assert hashlib.sha256(Path('private/d12-work/mac17j').read_bytes()).hexdigest()==abi['kernelcache_sha256']
probe=(pkg/'IcelandLegacyDisplayProbe.cpp').read_text()
# Exclude OnePlus stats sampling, direct scanout and peripheral startup.
probe=probe[:probe.index('extern void native_keystore_probe')]+'''void native_legacy_display_late_probe(void);
void native_legacy_display_late_probe(void) {
'''+probe[probe.index('    IOService *display = pendingLegacyDisplay;'):]
probe=probe.replace('iceland_power_log("%s", rline);','IOLog("%s", rline);')
probe=probe[:probe.index('            // OnePlus Pad')]+probe[probe.index('            {\n                const uint32_t dotsPerInch'):]
probe=probe.replace('dotsPerInch = 315','dotsPerInch = 323')
probe=probe.replace('video.v_baseAddr && video.v_width && video.v_height &&','video.v_baseAddr == 0xfc800000ULL && video.v_width == 1440 && video.v_height == 2304 && video.v_rowBytes == 5760 &&')
assert 'video.v_width == 1440' in probe and '3392' not in probe.split('#include',1)[1]
local=root/'hes/display'
probe='#define native_legacy_frame_colors hes_sample_colors\n#include "'+str(root/'upstream/drivers/GopFramebuffer/NativeLegacyRequest.h')+'"\n#undef native_legacy_frame_colors\n#include "'+str(local/'pattern.h')+'"\n'+probe
anchor='void native_legacy_display_late_probe(void);'
assert probe.count(anchor)==1 and probe.count('OSSafeReleaseNULL(surface);')==1
probe=probe.replace(anchor,(local/'strip.inc').read_text()+anchor)
probe=probe.replace('    OSSafeReleaseNULL(surface);','')
probe=probe.replace('                        native_legacy_stage = 10;', """                        native_legacy_stage = 10;
                        hes_frame_state=1;
                        thread_t worker=nullptr;
                        if(kernel_thread_start(hes_strip_worker,surface,&worker)==KERN_SUCCESS){
                            thread_deallocate(worker);
                            surface=nullptr;
                        }
                        OSSafeReleaseNULL(surface);""")
i=probe.rindex('    native_legacy_display_checkpoint();')
probe=probe[:i]+'    OSSafeReleaseNULL(surface);\n'+probe[i:]
(out/'HesProbe.cpp').write_text(probe)
builder=pkg/'build-iceland-legacy-display.py'
s=builder.read_text().split('    # 5. Compile AppleKeyStoreState')[0]
sheng=root/'sheng/scripts/legacy-display-26C5035r.json'
other=json.loads(sheng.read_text())
for key in ('kernelcache_sha256','collection_slide','slots'):
    assert abi[key]==other[key],key
notify='_native_legacy_relbufinfo_notify_dispatch'
abi['bindings'][notify]=other['bindings'][notify]
(out/'combined.json').write_text(json.dumps(abi))
s=s.replace("pkg / 'legacy-display-26C5035r.json'", "out / 'combined.json'")
# Resolve optional weak function addresses as absent on the CPU-only build.
import re
def cpu_only(text):
    return re.sub(r'&((?:native_adreno_|native_gpu_trace_)\w+)',r'static_cast<decltype(&\1)>(nullptr)',text)
s=s.replace('disp_text = disp_orig.read_text()', 'disp_text = cpu_only(disp_orig.read_text())')
(out/'NativeGpuTrace.h').write_text(cpu_only((root/'upstream/drivers/GopFramebuffer/NativeGpuTrace.h').read_text()))
s=s.replace("-Wno-unused-but-set-global","-Wno-unused-but-set-variable")
s=s.replace("tree / 'build/native-legacy-display'",repr(out).replace('PosixPath','Path')).replace("tree / 'drivers/GopFramebuffer'","Path('"+str(root/"upstream/drivers/GopFramebuffer")+"')")
s=s.replace("pkg / 'IcelandLegacyDisplayProbe.cpp'","out / 'HesProbe.cpp'")
s=s[:s.index('    dpu_src =')]+s[s.index('    support_src ='):]
s+='''
    archive=out/'libHesDisplay.a'
    archive.unlink(missing_ok=True)
    files=[disp_late,gop_late,out/'IcelandLegacyDisplayProbe.o',out/'LegacyDisplaySupport27.o',out/'original-bindings.o',out/'original-addresses.o']
    run(['xcrun','ar','rcs',archive,*files])
    print('Verified slots',len(slots),'bindings',len(bindings),archive)
main()
'''
sys.argv=[str(builder),'--tree',str(tree),'--device',str(pkg.parent)]
exec(compile(s,str(builder),'exec'),{'__file__':str(builder),'cpu_only':cpu_only})
import shutil
target=tree/'build/native-legacy-display'
target.mkdir(parents=True,exist_ok=True)
archive=target/'libNativeLegacyDisplay.late.a'
shutil.copyfile(out/'libHesDisplay.a',archive)
def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()
sources=[local/"pattern.h",local/"strip.inc",Path(__file__).resolve(),sheng,builder,pkg/'IcelandLegacyDisplayProbe.cpp',pkg/'legacy-display-26C5035r.json',*sorted((root/'upstream/drivers/GopFramebuffer').glob('*.h')),*(root/'upstream/drivers/GopFramebuffer'/n for n in ('NativeLegacyDisplay.cpp','NativeGOPPresenter.cpp'))]
(target/'build-report.json').write_text(json.dumps(dict(archive_sha256=digest(archive),source_sha256={os.path.relpath(p,tree):digest(p) for p in sources}),indent=2))
