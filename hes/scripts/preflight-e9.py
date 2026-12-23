"""Offline HES E9 release audit. No device or flash operations."""
from pathlib import Path
import hashlib, os, runpy, shutil, struct, subprocess, sys, tempfile, tomllib
import hes_lzma
if not __debug__: raise SystemExit('run without -O')
root=Path(__file__).resolve().parents[2]
os.chdir(root)
os.umask(0o077)
build=Path(sys.argv[1]).resolve()
assert (build/'status').read_text().strip()=='verified'
out=build/'hes-d121'
work=build/'d121-work'
release=build/'release'
release.mkdir(exist_ok=True)
def digest(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
import json,re
page_size=json.loads((work/'kernel.json').read_text())['page_size']
assert page_size in (4096,16384) and page_size==int(os.getenv('HES_PAGE_SIZE','4096'))
if page_size==16384:
    print('Experimental 16K image. HES-W00 reports TGran16=0. Hardware compatibility unverified.',flush=True)
sys.path.insert(0,str(root/'upstream/kits/XnuPrelink'))
from kc_image import Image
kernel=work/'kernel.macho'
native=Image(kernel.read_bytes())
symbols=subprocess.check_output(['xcrun','nm',kernel],text=True)
# arm64 copyinstr stores through x3 unconditionally. Check the linked syscall
# probes for a stack length pointer, including the 256-byte GPU pathname.
def check_copyinstr(native, symbols):
    def sym(name):
        return int(re.search(r'(?m)^([0-9a-f]+) S _'+name+r'$',symbols)[1],16)
    target=sym('copyinstr')
    calls=0
    gpu=False
    for pc in range(sym('unix_syscall'),sym('unix_syscall_return'),4):
        word=int.from_bytes(native.read(pc,4),'little')
        if word != (0x94000000 | (((target-pc)//4)&0x3ffffff)):
            continue
        prev=struct.unpack('<5I',native.read(pc-20,20))
        assert any((op & 0xffc003ff)==0x910003e3 for op in prev),f'copyinstr length pointer missing at {pc:#x}'
        assert not any(op in (0xd2800003,0x52800003,0xaa1f03e3) for op in prev),f'null copyinstr length at {pc:#x}'
        calls+=1
        gpu |= 0x52802002 in prev
    assert calls and gpu, 'GPU copyinstr call not found'
    print(f'Checked {calls} syscall copyinstr length pointers',flush=True)
check_copyinstr(native,symbols)
for name in ('hes_ws_state','hes_ws_count','hes_ws_line','hes_ws_abort','hes_ws_abort_state','hes_ws_trace','hes_ws_trace_state'):
    assert re.search(r'(?m)^[0-9a-f]+ [A-Za-z] _'+name+r'$',symbols),name
addr=int(re.search(r'(?m)^([0-9a-f]+) S _arm_hardware_page_size$',symbols)[1],16)
assert int.from_bytes(native.read(addr,4),'little')==page_size
assert all((seg['va']|seg['size']|seg['fileoff'])%page_size==0 for seg in native.segments)
# PAGE_SHIFT guards can silently eliminate root publication even if all
# external symbols link. Check the final fileset, not just archive inputs.
read_addr=int(re.search(r'(?m)^([0-9a-f]+) S _hesReadPages$',symbols)[1],16)
# MCQ can be inlined between the two counter reads. Limit inspection to
# this symbol, never count a timer read from a neighbouring function.
read_end=min(addr for addr in (int(x,16) for x in re.findall(r'(?m)^([0-9a-f]+) [SsTt] ',symbols)) if addr>read_addr)
length=read_end-read_addr
assert 16<=length<=32768 and not length%4, 'unexpected hesReadPages size'
body=struct.unpack(f'<{length//4}I',native.read(read_addr,length))
assert 0xd65f03c0 not in body[:4], 'hesReadPages compiled to an early return'
for name in ('diskLock','hesRootReady','jointWorker','hesReadOps','storageReads'):
    assert name in symbols,name
if os.getenv('HES_DOCK_VISIBLE')=='1':
    assert os.getenv('HES_STORE_PROBE')=='1' and '_hes_dock_snapshot' in symbols
if os.getenv('HES_UFS_MCQ')=='1':
    assert os.getenv('HES_STORE_PROBE')=='1'
    assert all(n in symbols for n in ('CanoeIO9interrupt','CanoeMcq','hesIrqBound'))
    if os.getenv('HES_GENERIC_DMA')=='1':
        assert 'hesGenericDMA=true;' in (work/'display/HesProbe.cpp').read_text()
        target=int(re.search(r'(?m)^([0-9a-f]+) S _hesWideClient$',symbols)[1],16)
        start=int(re.search(r'(?m)^([0-9a-f]+) S __ZN9HesWindow7runRead',symbols)[1],16)
        end=min(int(a,16) for a in re.findall(r'(?m)^([0-9a-f]+) [SsTt] ',symbols) if int(a,16)>start)
        calls=sum(int.from_bytes(native.read(pc,4),'little')==(0x94000000|(((target-pc)//4)&0x3ffffff))
                  for pc in range(start,end,4))
        assert calls>=2,'missing paired or single UFS client DMA path'
        if os.getenv('HES_UFS_WIDE')=='1' and os.getenv('HES_QUIET_BOOT')=='1':
            assert 'hesUfsViews' in symbols,'missing pinned-page view counters'
        print(f'UFS generic DMA enabled, {calls} linked client read sites',flush=True)
    if os.getenv('HES_UFS_PIN_ROUTES')=='1':
        assert 'CanoeRoutes5audit' in symbols
    if os.getenv('HES_UFS_IDLE_OPP')=='1':
        assert 'CanoeIdle' in symbols and 'CanoeIO4idle' in symbols
assert 'hesBusyTicks' in symbols and 'hesWorstTicks' in symbols
assert sum((word&~31)==0xd53be040 for word in body)>=2,'missing UFS timer reads'
print('Root publication, USB worker and compiled UFS read path verified',flush=True)
print('XNU hardware page and segment alignment verified',page_size,flush=True)
if page_size==16384:
    subprocess.run([root/'private/shim-test/bin/python',root/'hes/scripts/test-fb16.py',kernel],check=True)
bootname='HES-E9-4K-OD-boot_a.img'
args=tomllib.loads((work/'hes/board.toml').read_text())['payload']['kernel_args']
desktop='smp=1' in args
if desktop and page_size==4096 and os.getenv('HES_A840_ONLY')=='1':
    assert not any(x.partition('=')[0]=='kernel_stack_pages' for x in args)
    subprocess.run([root/'private/shim-test/bin/python','-B',root/'hes/scripts/test-hes-stack.py',work],check=True)
if os.getenv('HES_ISOLATE_DEXT')=='1':
    assert [a for a in args if a.startswith('dk=')]==['dk=0x1001']
    print('DriverKit launch isolation verified')
elif os.getenv('HES_ISOLATE_DEXT')=='hid':
    assert [a for a in args if a.startswith(('dk=', 'hes-hid-only='))]==['hes-hid-only=1']
    assert all(s in kernel.read_bytes() for s in (b'hes-hid-only',b'MARK THP DEXT BEGIN',b'com.apple.driverkit.AppleUserHIDDrivers'))
    print('HID-only DriverKit launch policy verified')
if os.getenv('HES_QUIET_BOOT')=='1':
    assert desktop and '-v' not in args
    assert all(k in symbols for k in ('hes_first_event','hesLockTicks','hesCopyTicks'))
    if os.getenv('HES_UFS_WIDE')=='1':
        assert all(name in symbols for name in ('_hesWideRead','_hesWideRelease','CanoeDispatch'))
        assert '_hes_timer_health' in symbols and b'MARK PMIC n=%u rc=%u retry=%u peak_ms=%u' in kernel.read_bytes()
    print('Quiet boot kernel args and timing counters verified')
edge=tomllib.loads((work/'hes/board.toml').read_text())['device_tree']['source']=='device:dts/hes-edge.dts'
assert edge==('_sched_edge_dispatch' in symbols),'Edge scheduler and board mismatch'
assert not edge or desktop
assert [a for a in args if a.partition('=')[0]=='armcpu-edge']==(['armcpu-edge=1'] if edge else [])
if edge: assert '_armcpu_cpu_init_completed' in symbols
metal='gpu-metal=1' in args
hwsched=os.getenv('HES_HWSCHED_PROBE')=='1'
burst=os.getenv('HES_HWSCHED_BURST')=='1'
render=os.getenv('HES_HWSCHED_RENDER')=='1'
assert int(burst)+int(render)<=int(hwsched)
assert [a for a in args if a.partition('=')[0]=='hes-hwsched']==([f'hes-hwsched={2 if render else 1}'] if hwsched else [])
if render:
    cargo = shutil.which('cargo') or str(Path.home()/'.cargo/bin/cargo')
    with tempfile.TemporaryDirectory() as target:
        tests = subprocess.run([cargo, 'test', '--locked', '--offline', '-p', 'native-metal-v2-ffi',
            '--features', 'hes-a840-only,host-mock', '--lib', '--', '--exact', 'tests::pipeline_key_render_and_compute',
            'tests::committed_plans_are_pooled_and_reused_by_the_next_command_buffer'], cwd=root/'NativeMetal', env=dict(os.environ, CARGO_TARGET_DIR=target),
            capture_output=True, text=True)
        assert tests.returncode == 0 and '2 passed;' in tests.stdout, tests.stderr[-1200:] + tests.stdout[-1200:]
        print('A840 pipeline keys and open-pass commit recovery verified',flush=True)
if hwsched:
    assert desktop and metal and page_size==4096
    def check_hwsched(image):
        assert (b'MARK HWS BURST n=' in image)==burst
        if render:
            for marker in (b'MARK GMU globals mapped=',b'MARK GMU bad code=',b'GMU BAD %u K %u',
                           b'MARK GMU ib1 f=',b'fsr=%x sop=%u',b'MARK GMU pipe=',b'MARK GMU ops f=',b'MARK GMU seq f=',b'MARK GMU rect f='):
                assert marker in image,marker
        for marker in (b'MARK GMU render adopted',b'MARK GMU vm probe ok',b'MARK GMU private VM write verified',b'GMU VM %s RC %X DETAIL %X',b'MARK GMU issue f=',b'MARK GMU job f=',b'MARK GMU stop stage='):
            assert (marker in image)==render,marker
        for marker in (b'hes-hwsched\0',b'MARK HWS FW core=',b'MARK HWS step=',b'MARK HWS MEM ',b'MARK HWS JOB ',b'MARK CSW phase=',b'MARK CSW trusted window verified'):
            assert marker in image,marker
    check_hwsched(kernel.read_bytes())
    if render:
        # Check the linked code, including the local VM callback and the
        # joint EP0 log path. Standalone D243 uses different XDCI classes.
        text=sorted((int(x[0],16),x[2]) for row in symbols.splitlines()
                    if len(x:=row.split())==3 and x[1] in ('s','S'))
        addresses={name:pc for pc,name in text}
        def calls(fragment,target,minimum=1):
            count=0
            dest=addresses[target]
            for (pc,name),(end,_) in zip(text,text[1:]):
                if fragment not in name or not 0<end-pc<=65536:
                    continue
                for i,(word,) in enumerate(struct.iter_unpack('<I',native.read(pc,(end-pc)&~3))):
                    if word>>26 not in (5,37):
                        continue
                    offset=((word&0x3ffffff)^0x2000000)-0x2000000
                    if pc+4*(i+offset)==dest:
                        count+=1
                        if count>=minimum:return True
            return False
        assert calls('NativeAdrenoRing11submitWords','_hesGmuSubmit')
        assert calls('NativeAdrenoGpuContext8createVm','_hesGmuMapGlobals')
        assert calls('native_adreno_publish','_hesGmuSwitch')
        assert calls('SetupSession243','_hes_take')
        assert any('EarlyUsb243' in n and 'jointStart' in n for n in addresses)
        assert calls('_hes_black_frame','_hesGmuStopText')
        assert calls('_hes_black_frame','_hesGmuSequence')
        assert calls('_hes_black_frame','_hesGmuDetail')
        assert b'MARK AXI p=' in kernel.read_bytes()
        assert b'MARK GMU fetch pipe=' in kernel.read_bytes() and b'MARK GMU bridge=' in kernel.read_bytes()
        assert b'MARK GMU edge f=' in kernel.read_bytes()
        assert b'MARK GMU late n=' in kernel.read_bytes()
        assert calls('_hesDisplayReadback','_hesGmuLate')
        assert calls('NativeLegacyDisplay','_hesDisplayReadback',3)  # opaque method names
        assert calls('NativeAdrenoSubmit','_hesGmuSaveSequence')
        assert calls('_hes_black_frame','_hesGmuRetiredFence')
        for method in ('7programEv','9writeWptrEj','14submitUnfencedEPKjm'):
            body=native.read(addresses['__ZN16NativeAdrenoRing'+method],16)
            # BTI, return kIOReturnUnsupported (0xe00002c7), RET.
            assert body==struct.pack('<4I',0xd503245f,0x528058e0,0x72bc0000,0xd65f03c0),method
        print('Linked GMU submit, privileged VM maps, fault markers, VM callback, disabled AP ring and joint USB event reader verified',flush=True)
        print('GMU HWSCHED render, single-job gate and process VM probe before Metal',flush=True)
    else:
        print('GMU HWSCHED', '96-job' if burst else 'single-job', 'probe only. Stops before desktop rendering.',flush=True)
align_dyld=os.getenv('HES_DYLD_ALIGN16K')=='1'
assert [a for a in args if a.partition('=')[0]=='dyld-align16k']==(['dyld-align16k=1'] if align_dyld else [])
if align_dyld:
    assert metal and page_size==4096 and b'dyld-align16k\0' in kernel.read_bytes()
    print('4K Metal dyld image alignment option present in kernel and arguments',flush=True)
if metal:
    assert desktop and page_size==4096 and not any(x.startswith('data-persist=') for x in args)
if desktop:
    # The GMU reads SMMU ID2 via a C callback from C++. Check the linked
    # arm64e instructions, since both objects also link with mismatched ABIs.
    def code_at(name,length):
        m=re.search(r'(?m)^([0-9a-f]+) S '+re.escape(name)+r'$',symbols)
        assert m,name
        return native.read(int(m[1],16),length)
    binder=code_at('_ArmSmmu4KBindMmio',0xc8)
    gmu=code_at('__ZN22NativeAdrenoGmuContext7bringUpEPK11ArmSmmu4KIojjjtPFvjEP28NativeAdrenoGmuContextReport',0x100)
    # mov x17,#0x392e followed by pacia x16,x17 / blraa x8,x17.
    assert binder.count(struct.pack('<II',0xd28725d1,0xdac10230))==2,'SMMU read callback PAC mismatch'
    assert struct.pack('<II',0xd28725d1,0xd73f0911) in gmu,'GMU read callback PAC mismatch'
    print('SMMU read callbacks and GMU caller agree on arm64e discriminator 0x392e',flush=True)
    profile=('hes-gpu=11','gpu-addon=1','gpu-metal=1','gpu-bundle-system=0') if metal else ('hes-gpu=10','data-persist=2')
    for flag in (*profile,'armcpu-spi-ipi=1','armcpu-self-ipi=1'):
        assert [a for a in args if a.partition('=')[0]==flag.partition('=')[0]]==[flag],flag
    assert not any(a.partition('=')[0]=='data-reset' for a in args)
    if os.getenv('HES_UFS_WIDE')=='1' and os.getenv('HES_QUIET_BOOT')=='1':
        assert [a for a in args if a.partition('=')[0]=='hes-irq-trace']==['hes-irq-trace=1']
        assert [a for a in args if a.partition('=')[0]=='hes-preempt-trace']==['hes-preempt-trace=1']
        assert all(n in symbols for n in ('_hes_preempt_first','_hes_preempt_slow'))
        assert b'hes-preempt-trace\0' in kernel.read_bytes()
        assert not any(a.partition('=')[0] in ('interrupt-masked-debug-mode','sched_preemption_disable_debug_mode','wdt') for a in args)
        assert all(n in symbols for n in ('_hes_irq_peak','_hes_irq_slow'))
        assert b'hes-irq-trace\0' in kernel.read_bytes()
        subprocess.run([root/'private/shim-test/bin/python','-B',root/'hes/scripts/test-hes-irq.py',kernel],check=True)
        print('Desktop IRQ threshold telemetry linked, watchdog and handler policy retained',flush=True)
    if metal:
        assert not any(a.partition('=')[0]=='data-persist' for a in args)
        assert b'HES writable RAM Data ready' in kernel.read_bytes()
    store_probe=os.getenv('HES_STORE_PROBE')=='1'
    assert (b'MARK STORE RO status=' in kernel.read_bytes())==store_probe
    if store_probe:
        assert os.getenv('HES_PERSONA_DIAG')=='1' and metal
        assert 'hesProbeOnce' in symbols and '_native_ufs_store_mode' in symbols
        if 'ram_device.inc' in (work/'display/NativeRamBlock.cpp').read_text():
            for name in ('_hes_upl_4k', 'seedImportSparseI11HesRamPages', '11HesRamPages5write',
                         '14NativeRamBlock7doUnmap', '14NativeRamBlock11reportPages'):
                assert name in symbols, name
            assert b'MARK RAM4K n=%u trim=%u zero=%u upl=%u/%u' in kernel.read_bytes()
            print('Temporary Data batch import, writes, unmap and UPL accounting linked')
        if 'hes_persona_snapshot' in (work/'hes/display/joint.inc').read_text():
            assert '_hes_persona_snapshot' in symbols.split()
            print('HES persona snapshot counters linked')
        assert '#define HES_STORE_PROBE 1' in (work/'display/HesProbe.cpp').read_text()
        # Verify the final linked arm64e code, not only the compile flags.
        # BTI C, mov w0,#0, ret. No call to a backend is reachable.
        for name in ('write','write_cached','sync'):
            assert code_at('_native_ufs_store_'+name,12)==struct.pack('<3I',0xd503245f,0x52800000,0xd65f03c0)
        mode=struct.unpack('<7I',code_at('_native_ufs_store_mode',28))
        assert mode[3]>>26==0x25 and mode[4:]==(0x52800000,0xa8c17bfd,0xd65f0fff)
        print('Read-only HES header probe linked, mode zero, writes and sync return failure')
    for fn in ('_hesStoreIssue','_hes_adreno840_probe')+(() if store_probe else ('_native_ufs_store_write',)):
        match=re.search(r'(?m)^([0-9a-f]+) S '+fn+r'$',symbols)
        assert match,fn
        assert 0xd65f03c0 not in struct.unpack('<4I',native.read(int(match[1],16),16)),fn
    print('SMP arguments and GPU/UFS entry points verified',flush=True)
    bootname='HES-E9-4K-OD-EDGE-boot_a.img' if edge else 'HES-E9-4K-OD-SMP-boot_a.img'
if metal:
    bootname=bootname.replace('-boot_a.img','-Metal-boot_a.img')
if hwsched:
    bootname=bootname.replace('-Metal-', '-HWSCHED-Render-' if render else '-HWSCHED-96-' if burst else '-HWSCHED-Probe-')
if page_size==16384:
    bootname=bootname.replace('-4K-', '-16K-TEST-')
imgs={
 bootname:(out/'hes-w00-d121-debug-v4.img',(out/'SHA256SUMS').read_text().split()[0]),
 'HES-original-boot_a.img':(root/'private/boot-input/boot_a.img','565f1e43e9f817e3bb07a5c7629ba286c021d658ed8cdb2535ddc464c01c98b2')}
for name,(p,h) in imgs.items():
    assert digest(p)==h,name
    if not (release/name).exists():
        # Prefer copy-on-write for the unchanged 96 MiB stock image. Keep
        # separate inodes so an export cannot modify the rollback source.
        if sys.platform=='darwin':
            subprocess.run(['/bin/cp','-c','-n',p,release/name],check=True)
        else:
            with p.open('rb') as src,(release/name).open('xb') as dst:shutil.copyfileobj(src,dst)
    assert digest(release/name)==h
stock=(release/'HES-original-boot_a.img').read_bytes()
assert len(stock)==96*1024**2 and stock[:8]==b'ANDROID!'
del stock
img=(release/bootname).read_bytes()
assert len(img)==0x2702000 and img[:8]==b'ANDROID!'
assert struct.unpack_from('<4I',img,8)==(0x2701000,0,0,1584)
assert struct.unpack_from('<I',img,40)==(4,) and img[1580:1584]==bytes(4)
assert img[4096:8192]==(out/'shim.bin').read_bytes()
assert img[8192:0x102000]==(out/'fd.prefix').read_bytes()
with tempfile.TemporaryDirectory() as td:
    t=Path(td)
    packed=t/'packed'
    packed.write_bytes(img[0x102000:])
    fat=t/'decoded.img'
    hes_lzma.decode(packed,fat)
    assert digest(fat)==digest(out/'decoded.img')
    def get(n):return subprocess.check_output(['mtype','-i',str(fat),'::EFI/UniXNU/'+n])
    cfg=tomllib.loads(get('unixnu.toml').decode())
    entry,=[x for x in cfg['entry'] if x['id']==cfg['boot']['default']]
    assert entry['type']=='xnu' and entry['path']=='Payloads/kernel.macho'
    assert entry['args'].split()==tomllib.loads((work/'hes/board.toml').read_text())['payload']['kernel_args']
    assert b'D121  E9' in get(entry['path'])
    assert get(entry['path'])==(work/'kernel.macho').read_bytes()
    seed=Path('private/hes16/data-hes-quiet.dbr' if os.getenv('HES_DOCK_VISIBLE')=='1' else 'private/hes16/data-hes-awake.dbr' if os.getenv('HES_DESKTOP_AWAKE')=='1' else 'private/hes16/data-hes-login.dbr' if os.getenv('HES_AUTO_LOGIN')=='1' else 'private/hes16/data-od.dbr')
    assert digest(seed)==seed.with_suffix('.sha256').read_text().strip()
    assert get(entry['initrd'])==(work/'root.img').read_bytes()==seed.read_bytes()
    adt=get(entry['path']+'.adt')
    if os.getenv('HES_PERSONA_DIAG')=='1' or (work/'display/HesDpu.o').exists():
        from hes_persona_adt import check as check_storage_mode
        diag=os.getenv('HES_PERSONA_DIAG')=='1'
        opts=tomllib.loads((work/'hes/board.toml').read_text())['payload']['adt']
        assert opts.get('persistent_data',False) is diag and opts['packed_data_ramdisk']
        assert not any(x.startswith('data-persist') for x in entry['args'].split())
        if diag:assert os.getenv('HES_AUTO_LOGIN')=='1' and 'hes-dpu=3' in entry['args'].split()
        check_storage_mode(adt,diag)
    if desktop:
        # Match the actual /defaults node the kernel queries in unix_startup.
        node=struct.pack('<32sI9s3x',b'name',9,b'defaults\0')
        assert adt.count(node)==1
        pos=adt.index(node)
        count,children=struct.unpack_from('<II',adt,pos-8)
        defaults={}
        for _ in range(count):
            key,n=struct.unpack_from('<32sI',adt,pos)
            key=key.rstrip(b'\0')
            pos+=36
            assert key not in defaults and pos+n<=len(adt)
            defaults[key]=adt[pos:pos+n]
            pos+=(n+3)&~3
        assert defaults[b'kern.maxvnodes']==struct.pack('<I',32768)
        print('Packed ADT /defaults/kern.maxvnodes = 32768')
        if store_probe:
            assert defaults[b'kern.vm_compressor']==struct.pack('<I',2)
            assert not any(a.startswith(('vm_compressor=', 'vm_compressor_scavenger_enabled=')) for a in args)
            assert '_vm_compressor_mode' in symbols.split()
            print('Temporary Data uses in-memory compression without swap files (kern.vm_compressor = 2)')
        assert all(('cpu%d'%i).encode()+bytes(1) in adt for i in range(8))
        assert adt.count(b'waiting\0')==7 and b'smc\0' in adt
    if edge:
        marker=struct.pack('<32sI',b'cluster-type',4)
        assert adt.count(marker)==8
        for i in range(8):
            pos=adt.index(struct.pack('<32sI',b'name',5)+f'cpu{i}'.encode()+bytes(1))-8
            count,children=struct.unpack_from('<II',adt,pos)
            pos+=8
            props={}
            for _ in range(count):
                key,n=struct.unpack_from('<32sI',adt,pos)
                pos+=36
                props[key.rstrip(bytes(1))]=adt[pos:pos+n]
                pos+=(n+3)&~3
            assert props[b'cluster-type']==struct.pack('<I',ord('E' if i<6 else 'P')),i
            assert props[b'reg']==struct.pack('<I',i*256 if i<6 else 65536+(i-6)*256),i
        print('Edge dispatch and per-CPU 6+2 affinity mapping verified')
    if os.getenv('HES_CA_BGRA')=='1':
        bgra=b'dyld_shared_cache_arm64e.03,5de1134,08060037,1f2003d5\0'
        assert struct.pack('<32sI',b'text-fixups',len(bgra))+bgra in adt
        print('26C5035r QuartzCore BGRA display selection in packed ADT')
    elif os.getenv('HES_CA_BGRA')=='0':
        assert b'dyld_shared_cache_arm64e.03,5de1134,' not in adt
        print('System QuartzCore pixel format selection retained in packed ADT')
    assert hashlib.sha384((work/'owner-set.bin').read_bytes()).digest() in adt
    assert b'84581E99-85BE-4957-AC53-2947E887B3E4' in adt
    addon=t/'addon'
    addon.write_bytes(get(entry['path']+'.gpuaddon'))
    assert digest(addon)==digest(work/'bootshim.bin')
    rt=runpy.run_path('upstream/scripts/build-boot-runtime.py')
    hashes=rt['addon_hashes'](addon,t/'extracted')
    assert len(hashes)==1+int(metal)
    if metal:
        folder=t/'extracted/GPUBundles'
        bundle=folder/'NativeAdrenoMetal.bundle'
        binary=bundle/'Contents/MacOS/NativeAdrenoMetal'
        assert (folder/'NativeAdrenoMetal.publish').read_bytes()==b'1\n'
        if os.getenv('HES_AIR_PACK')=='1':
            import hes_air_pack
            assert os.getenv('HES_A840_ONLY')=='1'
            hes_air_pack.verify_bundle(bundle)
            if os.getenv('HES_ICELAND_CA')=='1':
                plugin=binary.read_bytes()
                for flag in ('ca-triple-buffer=1','ca-free-wakeup=1','ci-mps=0'):
                    assert [a for a in entry['args'].split() if a.partition('=')[0]==flag.partition('=')[0]]==[flag]
                    assert flag.encode()+b'\0' in plugin
                assert b'CA_FORCE_TRIPLE_BUFFERED_LATENCY\0' in plugin and b'CI_ENABLE_MPS\0' in plugin
                print('Iceland CA pacing and Core Image flags present in boot entry and signed driver')
        else:
            assert digest(binary)==digest(root/'private/gpu/NativeAdrenoMetal.bundle/Contents/MacOS/NativeAdrenoMetal')
        if os.getenv('HES_A840_ONLY')=='1' and os.getenv('HES_AIR_PACK')!='1':
            cache=Path('Contents/Resources/air-cache')
            entries=sorted((bundle/cache).rglob('*.nmir3'))
            original=root/'private/gpu/NativeAdrenoMetal.bundle'/cache
            assert len(entries)==len(list(original.rglob('*.nmir3')))
            for shader in entries:
                assert struct.unpack_from('<4sIII',shader.read_bytes())==(b'NMAC',12,6,0x44050a31),shader
                assert digest(shader)==digest(original/shader.relative_to(bundle/cache))
            print('Verified A840 shader cache entries',len(entries))
        plugin_bytes=binary.read_bytes()
        assert b'Adreno840' in plugin_bytes and b'Adreno (TM) 840' in plugin_bytes
        # Clang folds the single Mesa row into _fd_dev_info_raw on arm64e.
        # ldr x8,[x0,#8]; mov x9,#0xa31; movk x9,#0x4405,lsl #16;
        # movk x9,#0xffff,lsl #32; cmp x8,x9
        match840 = bytes.fromhex('080440f9 294681d2 a980a8f2 e9ffdff2 1f0109eb')
        assert (0xffff44050a31).to_bytes(8,'little') in plugin_bytes or match840 in plugin_bytes
        assert b'Qualcomm Adreno 840 (NativeMetal V2)' in plugin_bytes
        for name in (b'Adreno 740', b'Adreno740', b'Adreno 750', b'Adreno750'):
            assert name not in plugin_bytes, f'Unexpected legacy Metal device name: {name!r}'
        assert plugin_bytes.count(b'Adreno (TM) ') == 1, 'Require only A840 in the Mesa device table'
        lower_plugin = plugin_bytes.lower()
        for legacy in (b'opd2404', b'sm8650', b'ubwc4-ios#', b'nm_disable_ubwc_scanout'):
            assert legacy not in lower_plugin, f'Unexpected legacy scanout profile: {legacy!r}'
        for forbidden in (b'NM_A810_', b'Adreno810', b'Adreno (TM) 810', b'a810_sysmem_only',
                          (0xffff44010000).to_bytes(8,'little')):
            assert forbidden not in plugin_bytes, 'Unexpected A810 profile. Rebuild with HES_A840_ONLY=1'
        subprocess.run(['codesign','--verify','--strict',bundle],check=True)
        sig=subprocess.check_output(['codesign','-dvvvv',binary],stderr=subprocess.STDOUT)
        assert b'Page size=4096' in sig
    helper=(t/'extracted/bootshim/apfs_boot_util').read_bytes()
    assert b'apfs_boot_util (owner)' in helper and b'HES OD seed status=' not in helper
    assert b'OpenDirectory' in get(entry['initrd']) and b'Search.plist' in get(entry['initrd'])
    if metal:
        if os.getenv('HES_QUIET_BOOT')=='1':
            assert b'GPU PROBE' not in helper and b'_posix_spawn' not in helper
        else:
            assert b'GPU PROBE access=' in helper and b'_dlopen_preflight' in helper
            assert b'GPU PROBE LOAD ' in helper and b'OBJC_CLASS_$_NativeAdrenoMetalDevice' in helper
            assert all(s in helper for s in (b'_dlopen\0',b'_dlsym\0',b'_posix_spawn\0'))
        assert b'GPU LINK ' in kernel.read_bytes() and b'OD DB ' in kernel.read_bytes()
        assert '_hes_load_status' in symbols and '_hes_critical' in symbols
        assert '_hes_loader_result' in symbols and '__ZL13hesRouteTicks' in symbols
        if os.getenv('HES_QUIET_BOOT')=='1':
            assert b'AUTH OK ' not in kernel.read_bytes()
            probe=(work/'display/HesProbe.cpp').read_text()
            assert '#define HES_QUIET_BOOT 1' in probe and 'hesRunAndReturn(reinterpret_cast<volatile uint32_t *>(maps[0]->getVirtualAddress()))' in probe
        else:
            assert b'AUTH OK ' in kernel.read_bytes()
        assert b'HES LATE PANIC' in kernel.read_bytes() and '_hes_panic_sent' in symbols
        assert struct.unpack_from('<8sIIQ',get(entry['initrd'])) == (b'DBRDISK1',1,4096,1<<34)
        print('16 GiB writable sparse RAM Data path and nonpersistent boot arguments verified')
    # CodeDirectory.pageSize is log2(bytes). codesign -d omits it on some hosts.
    cd=helper.index(bytes.fromhex('fade0c02'))
    assert helper[cd+39]==page_size.bit_length()-1
    if os.getenv('HES_DPU')=='1' or (work/'display/HesDpu.o').exists():
        args=entry['args'].split()
        half='_hes_dpu_rgba16' in symbols
        assert [a for a in args if a.startswith('hes-dpu=')]==['hes-dpu=3' if half else 'hes-dpu=2']
        if os.getenv('HES_DPU')=='1':assert half
        assert not any(a.startswith('dpu-scanout=') for a in args)
        names={'_hes_dpu_'+n for n in ('start','sync','boot','bgra','target','commit')}
        if half:
            names.add('_hes_dpu_rgba16')
            if 'HesSourceSample.h' in (work/'display/NativeLegacyDisplay.cpp').read_text():
                assert b'MARK SCAN %u %s corner=%u grid=%u' in kernel.read_bytes()
                if 'MARK TRIO ' in (work/'display/NativeLegacyDisplay.cpp').read_text():
                    names.add('_hes_dpu_front')
                    assert '_hes_panic_bgra' in symbols
                    assert '_hes_panic_bgra' in subprocess.check_output(['xcrun','nm','-u',work/'display/HesDpu.o'],text=True).split()
                    assert b'MARK TRIO %u s=%u%u%u' in kernel.read_bytes()
                    print('Alternating confirmed slots and CPU panic scanout linked')
                print('Read-only direct surface sampling linked')
            assert b'RGBA16' in kernel.read_bytes() and b'MARK DPU INPUT' in kernel.read_bytes()
        assert names<=set(symbols.split()) and page_size==4096
        assert names<=set(subprocess.check_output(['xcrun','nm','-u',work/'display/NativeLegacyDisplay.o'],text=True).split())
        assert b'MARK DPU ' in kernel.read_bytes()
        subprocess.run([sys.executable,'-B','hes/scripts/check-hes-display.py'],check=True)
        print('HES DPU board, boot argument, presenter imports and kernel hooks verified')
    assert {'vsync=60','fb-half=2','offline-legacy-unit-scale=2'}<=set(entry['args'].split())
    subprocess.run(['codesign','--verify','--strict',t/'extracted/bootshim/apfs_boot_util'],check=True)
    original=Path('private/d105-work/system-trust.bin')
    assert digest(original)=='002db2e6ee9000c891bad43247bfa9c55ad6d3b2ee62e6c0b9e1965e78926da6'
    rt['script']('trust-append-module.py',original,t/'trust',*hashes)
    assert get(entry['path']+'.trustcache')==(t/'trust').read_bytes()==(work/'trust.bin').read_bytes()
    print('48 LZMA chunks, boot entry, args, OS kernel, RAM Data, root identity and trust cache OK',flush=True)
    (t/'private').mkdir()
    (t/'private/hes-d121').symlink_to(out,target_is_directory=True)
    subprocess.run([root/'private/shim-test/bin/python',root/'hes/scripts/test-shim-d88.py'],cwd=t,env=dict(os.environ,HES_REV='121'),check=True)
subprocess.run([sys.executable,'hes/scripts/check-hes-e1.py',build],check=True)
(release/'SHA256SUMS').write_text(''.join(f'{h}  {name}\n' for name,(_,h) in imgs.items()))
subprocess.run(['shasum','-a','256','-c','SHA256SUMS'],cwd=release,check=True)
