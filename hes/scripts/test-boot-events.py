"""Offline tests for USB reports, truncated batches and enumeration boundaries."""
import json,runpy,tempfile,zlib,subprocess,io,contextlib
from pathlib import Path
from unittest.mock import patch
import watch190
summarize=runpy.run_path(str(Path(__file__).with_name('boot-events.py')))['summarize']
def packet(words):
    body=('HES243-'+''.join('%08X'%w for w in words)+'-').encode()
    return body+b'%08X'%zlib.crc32(body)
def line(entry,packets):
    return json.dumps(dict(entry=entry,ep0=[watch190.decode_d9(p) for p in packets]))
for flags in (0,3,0x403,0x8403):
    state=watch190.decode_d9(packet([0xda000243,1,2,3,4,5,0,7,8,(flags<<16)|1025]))
    assert state.get('frame_transferred',False)==bool(flags&1024)
    assert state['panic']==bool(flags&32768) and state['address_config']==1025
    assert state['exec_seen']==(['WindowServer','loginwindow'] if flags&3 else [])
    assert not state['exit_seen']
# First transfer can be the only change while launchd is idle.
frames=[packet([0xda000243,i,2,3,4,5,0,7,8,(flags<<16)|1025])
        for i,flags in enumerate((3,0x403,0x403))]
frame_events=list(summarize([line(41,frames)]))
assert len(frame_events)==2 and "'frame_transferred': True" in frame_events[1]
# A blank can retire before GPU work, and a transfer need not contain visible pixels.
flags_sequence=(3,0xc03,0xc03,0x2c03,0x6c03,0x7c03,0xfc03)
events=list(summarize([line(42,[packet([0xda000243,i,2,3,4,5,0,7,8,(f<<16)|1025])
                                for i,f in enumerate(flags_sequence)])]))
assert len(events)==6
for i,key in enumerate(('blank_fill','swap_retired','gpu_submitted','surface_transferred','panic'),1):
    assert ("'%s': True"%key) in events[i] and ("'%s': True"%key) not in events[i-1]
# E4 counts non-render-client submissions. Preserve changes and
# suppress identical samples only within the same USB enumeration.
def desktop(seq,submissions):
    return packet([0xe4000243,seq,200+seq,7,0x230000,0,0,0,submissions,32])
events=list(summarize([line(41,[desktop(0,0),desktop(1,0),desktop(2,1)]),
                       line(42,[desktop(0,1)])]))
assert len(events)==3 and all(' DESKTOP ' in s for s in events)
assert all('gpu_submissions excludes WindowServer' in s for s in events)
assert "'secondary_started': 7" in events[0] and "'store_check': 35" in events[0]
assert "'persist_state': 0" in events[0] and "'write_pages': 0" in events[0]
assert "'gpu_submissions': 0" in events[0] and "'gpu_submissions': 1" in events[1]
assert events[2].startswith('42 ') and "'gpu_busy_pct': 32" in events[2]
msg=b'EXIT 3 mount status=0 sig=6 ns=6 code=1024'.ljust(96,b'\0')
parts=[packet([0xdd000243,i,100+i,4+i]+[int.from_bytes(msg[j:j+4],'big') for j in range(i*24,i*24+24,4)]) for i in range(4)]
status=packet([0xde000243,4,105,4,0,1,0,3,0xffffffff,2])
result=list(summarize([line(1,parts[:2]),line(1,parts[2:]+[status])]))
assert 'EXIT 3 mount' in result[0] and "'shim_status': -1" in result[-1] and "'dropped': 2" in result[-1]
fragments=list(summarize([line(1,parts[:2]),line(2,parts[2:])]))
assert len(fragments)==2 and all('INCOMPLETE' in s for s in fragments)
assert "missing=[2, 3] prefix='EXIT 3 mount" in fragments[0]
assert 'prefix=' not in fragments[1]
gap=list(summarize([line(1,[parts[0],parts[2]])]))
assert 'missing=[1, 3]' in gap[-1] and gap[-1].endswith(repr(msg[:24].decode()))
assert any('GAP' in s for s in summarize([line(3,parts[::2])]))
bad=parts[1][:50]+b'F0'+parts[1][52:]
with patch.object(subprocess,'run',side_effect=subprocess.TimeoutExpired('reader',5,output=parts[0]+bad+parts[2]+b'truncated')):
    out=io.StringIO()
    with contextlib.redirect_stdout(out):
        watch190.read_e6('reader',1,2,watch190.decode_d9)
    r=json.loads(out.getvalue())
    assert len(r['ep0'])==2 and len(r['invalid'])==2 and r['rc']==124
with tempfile.TemporaryDirectory() as tmp:
    for mode in (False,True):watch190.build_reader(tmp,mode)
print('USB readers, CRC, partial timeout, gaps, reconnect isolation, status and reassembly OK')
sample=dict(pid1_calls=120,fcntl=97,syscall=92,pages=42000)
assert watch190.scan_delay([sample])==3
for x in [dict(part=0),dict(panic=True),dict(storage_error=5),dict(sample,syscall=361),dict(sample,pages=610000)]:
    assert watch190.scan_delay([sample,x])<0.1
critical=[packet([0xdd000243,i,100+i,0x80000004+i]+[int.from_bytes(msg[j:j+4],'big') for j in range(i*24,i*24+24,4)]) for i in range(4)]
assert '#priority-1 EXIT 3' in next(summarize([line(1,critical)]))
urgent=[packet([0xdd000243,i,100+i,0xc0000004+i]+[int.from_bytes(msg[j:j+4],'big') for j in range(i*24,i*24+24,4)]) for i in range(4)]
assert '#critical-1 EXIT 3' in next(summarize([line(1,urgent)]))
print('Priority IDs and adaptive sampling OK')
def perf(seq,pages,ops):
    return packet([0xe2000243,seq,seq+100,ops,pages,100,80,20,50,3])
def metric_row(seq,ns,pages,ops):
    return json.dumps(dict(entry=7,unix_ns=ns,ep0=[watch190.decode_d9(perf(seq,pages,ops))]))
rates=list(summarize([metric_row(0,0,0xffffff00,20),metric_row(1,5_000_000_000,1024,30)]))
assert len(rates)==1 and '1.00 MiB/s ops=10' in rates[0],rates
for n,event,success in [(4,False,True),(3,False,False),(4,True,False),(32,True,True)]:
    data=b''.join(parts[i] if event and i<4 else perf(i,500,10) for i in range(n))
    batch=[]
    with patch.object(subprocess,'run',return_value=subprocess.CompletedProcess([],0,data,b'')) as run:
        with contextlib.redirect_stdout(io.StringIO()):
            watch190.read_e6('ep0',7,2,watch190.decode_d9,batch,True)
        assert run.call_args[0][0][-1]=='quiet'
        assert bool(batch)==success,(n,event)
print('UFS rate, counter wrap, quiet polling and event burst OK')
# Simulate 200ms polls. A reset during the three-second scan delay must be
# detected immediately. An unreadable snapshot must preserve the delay.
def target(entry,port=42):
    return dict(locationID=port, idVendor=0x1209,idProduct=1,IORegistryEntryID=entry,
        IORegistryEntryChildren=[dict(bInterfaceNumber=0,bInterfaceClass=255,
                                      bInterfaceSubClass=0,bInterfaceProtocol=0)])
def replay(frames):
    calls=[]
    now=[0.]
    def read(exe,entry,port,decoder,batch,quiet):
        calls.append((entry,port,quiet))
        batch.append(sample)
    def sleep(dt):now[0]+=dt
    with patch('sys.argv',['watch','--serial','stub','--resume-port','42','--d9','--seconds','1']), \
         patch.object(watch190,'build_reader',return_value='mock'), \
         patch.object(watch190,'snapshot',return_value=[target(1)]), \
         patch.object(watch190,'poll',side_effect=frames), \
         patch.object(watch190,'read_e6',side_effect=read), \
         patch.object(watch190.time,'monotonic',side_effect=lambda:now[0]), \
         patch.object(watch190.time,'sleep',side_effect=sleep),contextlib.redirect_stdout(io.StringIO()):
        watch190.main()
    return calls
assert replay([None,[target(1)],[],[target(2,43)],[target(3)]])==[(1,42,False),(3,42,False)]
assert replay([[target(2)]]*5)==[(1,42,False),(2,42,False)]
print('Reconnect, unchanged enumeration, missing snapshot and other-port isolation OK')

def timing(seq,stamp,busy,count,hz=19200000,entry=8):
    p=packet([0xe3000243,seq,100+seq,hz,busy>>32,busy&0xffffffff,96000,0x05050202,0x110205,count])
    return json.dumps(dict(entry=entry,unix_ns=stamp,ep0=[watch190.decode_d9(p)]))
start=0xffffffff-50
report=list(summarize([timing(0,1,start,90),timing(1,5000000001,start+19200000,1090),
                       timing(2,6000000001,0,0),timing(3,7000000001,0,0,0),
                       timing(4,9000000001,0,0,entry=9)]))
assert 'TX=G5x2 RX=G5x2' in report[0]
assert 'mean_us=1000.0 peak_ms=5.00 service_s=1.000 wall_s=5.000' in report[1]
assert sum('UFS LINK' in r for r in report)==3 and 'timer unavailable' in report[3]
print('UFS timing counter carry, reset, zero frequency and reconnect OK')
timeline=runpy.run_path(str(Path(__file__).with_name('login-display-report.py')))['timeline']
def persona(seq,read=258):
    return packet([0xe5000243,seq,301+seq,259,read,3,4,2,1,8682])
obs=list(summarize([line(3,[persona(24),persona(25)]),line(4,[persona(24,0)])]))
a,b='\n'.join(timeline(obs)).split('USB 4，')
assert a.count('缓存写入 临时，usermanagerd 读取 非临时')==1 and '累计读取 3，启动 4，信号 6 退出 2，空值断言 1' in a
assert '读取 未观测' in b and '峰值 8682' in b
for invalid in (persona(24,1),persona(24)[:-1]+b'!'):
    try:watch190.decode_d9(invalid)
    except ValueError:pass
    else:raise AssertionError('invalid E5 accepted')
print('E5 mode, integrity, counters and timeline isolation OK')
route=packet([0xe7000243,56,1,1,0,4,0,12,100,450])
empty=packet([0xe7000243,184,2,0,0,0,0,0,0,0])
samples=list(summarize([line(7,[route]),line(8,[empty])]))
assert 'route=25.00% table_ops=12/100 KiB_per_op=18.00' in samples[0]
assert 'route=NA table_ops=0/0 KiB_per_op=NA' in samples[1]
print('E7 route and table counters, 64-bit values and zero samples OK')
mcq=packet([0xe8000243,120,4,0xe0000f,80,23,55,2,4,0])
sample=list(summarize([line(9,[mcq])]))[0]
assert 'MCQ attempted,active,irq,timer cfg=0x1c000' in sample
assert 'commands=80 pairs=23 irqs=55 missed=2 idle_cycles=4 mcq_error=0 storage_fault=0' in sample
print('E8 queue geometry, IRQ and clock counters OK')
dock=packet([0xe9000243,88,42,515,1,209,5,32,2,(5<<16)|13])
views=list(timeline(summarize([line(17,[dock,dock]),line(18,[dock])])))
assert sum('Dock PID 515' in row and '最近错误调用 5 errno 13' in row for row in views)==2
print('Dock activity counters, duplicate and reconnect handling OK')
sweep=packet([0xe8000243,120,4,0xe0004f,80,23,55,2,4,0])
assert 'timer,route_sweep cfg=0x1c000' in next(summarize([line(12,[sweep])]))
print('E8 distinguishes full and striped route checks')
active=packet([0xe8000243,120,4,0xe0008f,80,23,55,2,4,0])
assert 'timer,active_routes cfg=0x1c000' in next(summarize([line(12,[active])]))
pinned=packet([0xe8000243,120,4,0xe000cf,80,23,55,2,4,0])
assert 'timer,pinned_routes cfg=0x1c000' in next(summarize([line(12,[pinned])]))
clock=packet([0xea000243,64,6,19200000,0,0xffffffff,4299,4300,299,88])
event=next(summarize([line(12,[clock])]))
assert 'BOOT CLOCK ws_ok_ms=0 ws_error_ms=NA surface_ms=4299 retired_ms=4300 lock_ms=299 copy_ms=88' in event
print('EA device timestamps, missing samples, lock wait and copy time OK')
wide=packet([0xeb000243,96,6,28,100,7,2,3,0,123])
assert 'DMA wide_pages=28 wide_batches=100 paired_reads=7 pool_full=2 ws_ok=3 ws_error=0 gui_bits=123' in next(summarize([line(12,[wide])]))
print('EB pool fallback, queue pairing and compositor counters OK')
stream=packet([0xeb000243,96,6,28|(4<<8)|(1234<<12),100,7,2,3,0,123])
assert 'queue_peak=4 refills_mod=1234' in next(summarize([line(12,[stream])]))
peak=packet([0xeb000243,96,6,28|128|(71<<12),100,7,2,3,0,123])
assert 'queue_peak=16 refills_mod=71' in next(summarize([line(12,[peak])]))
deep=packet([0xec000243,32,6,(3<<26)|(1<<25)|(4<<20)|64,12,13,8,9,16,32])
deeptext=next(summarize([line(12,[deep])]))
assert 'mac_depth=16 ' in deeptext and 'its_detail=3' in deeptext
lanes=packet([0xec000243,32,6,0x040820,12,13,8,9,16,32])
assert 'MCQ LANES device_depth=32 lu_depth=8 mac_depth=4 cq0=12 cq1=13 irq0=8 irq1=9 cpu_mask0=16 cpu_mask1=32' in next(summarize([line(12,[lanes])]))
print("EC device/LU depth, ring completions, interrupt and CPU masks OK")
for code in (3,6):
    for depth in (8,16,17,32,63,64):
        d=((min(depth,17)&15)<<16)|((min(depth,17)&16)<<21)|(5<<20)|(code<<26)|(1<<23)
        extra=depth-1 if depth>16 else 0
        trace=(0xd<<17)|(1<<16)|(2<<14)|(1<<12)|(3<<10)|1000
        def sample(desc,value):
            return packet([0xec000243,32,6,desc,12,13,8,9,
                           ((extra&7)<<29)|(value<<8)|16,((extra>>3)<<29)|32])
        raw=sample(d,trace)
        lanes=watch190.decode_d9(raw)
        assert lanes['esi0']==lanes['esi1']==0 and lanes['mac_depth']==depth
        assert lanes['cpu_mask0']==16 and lanes['cpu_mask1']==32 and lanes['hw_queues']==10
        assert f'its_cpu={3+code//3} its_write=1 its_before=8 its_after=1 its_seen=9 its_polls=1000' in next(summarize([line(12,[raw])]))
        for desc,value in ((d,0),(d,trace+1),(d|1<<24,trace),(d|2<<20,trace)):
            legacy=watch190.decode_d9(sample(desc,value))
            assert legacy['esi0']==value and 'its_cpu' not in legacy
print('ITS enable failure trace, legacy ESI, CPU masks and extended queue depths OK')
esi=packet([0xec000243,32,6,0x1740820,12,13,8,9,0x510,0x620])
assert "its_stage=7 esi_ready=1 esi0=5 esi1=6" in next(summarize([line(12,[esi])]))
plan=packet([0xf0000243,84,7,400,400,1,700,2,1200,1])
assert 'ICC PLAN plan_sn2=400 plan_sn0=400 plan_sh1=1 plan_sh0=700 plan_acv=2 plan_mc0=1200 plan_cn0=1' in next(summarize([line(12,[plan])]))
ten=packet([0xec000243,32,6,0x82f00040,12,13,8,9,16,32])
report=next(summarize([line(12,[ten])]))
assert 'hw_queues=10 poll_completed=1' in report and 'its_stage=7' in report
for depth in range(17,65):
    desc=64|(1<<25)|(1<<16)|(1<<23)|(1<<24)|(7<<20)
    lanes=watch190.decode_d9(packet([0xec000243,32,6,desc,12,13,8,9,
                  0x12345610|(((depth-1)&7)<<29),0x10302020|(((depth-1)>>3)<<29)]))
    assert lanes['mac_depth']==depth and lanes['hw_queues']==10 and lanes['esi_ready']==1
    assert (lanes['esi0'],lanes['esi1'])==(0x123456,0x103020)
    packed=28|((depth&15)<<8)|((depth&16)<<3)|(depth&96)|(9<<12)
    peak=watch190.decode_d9(packet([0xeb000243,96,6,packed,100,7,2,3,0,123]))
    assert peak['wide_pages']==28 and peak['queue_peak']==depth and peak['refills_mod']==9
classes=packet([0xef000243,68,7,28,400,50,30,16,1023,801])
assert 'max_queues=16 completed_mask=1023 poll_commands=801' in next(summarize([line(12,[classes])]))
assert 'scatter_pages=28 io_normal=400 io_low=50 io_background=30' in next(summarize([line(12,[classes])]))
client=packet([0xee000243,76,6,100,20,30,10,5,70,0])
assert "direct_pages=70 quarantine=0" in next(summarize([line(12,[client])]))
extra=packet([0xec000243,32,6,0xe2000040,12,13,8,9,16,32])
assert "hw_queues=8 poll_completed=1" in next(summarize([line(12,[extra])]))
ahead=packet([0xed000243,108,6,3,512,492,450,4,20,0])
assert "READ AHEAD ahead_jobs=3 ahead_read=512 ahead_saved=492 ahead_used=450 ahead_busy=4 ahead_discard=20 ahead_errors=0" in next(summarize([line(12,[ahead])]))
print("ED background reads and first-use accounting OK")
perf=packet([0xf1000243,100,7,0x40000,0,1,2400000,2600000,2,0xfffffc18])
assert 'UFS PDP perf_version=262144 perf_error=0 perf_mode=1 cpu0_khz=2400000 cpu1_khz=2600000 perf_sets=2 peak_deci_c=-1000' in next(summarize([line(12,[perf])]))
lat=packet([0xf2000243,116,7,1024,80,32,1,13,0,44])
assert 'UFS LATENCY wfe_windows=1024 cq_short=80 cq_deadline=32 cq_backoff=1 cq_irq_sleep=13 cq_missed=0 wfe_us=44' in next(summarize([line(12,[lat])]))
bcm=packet([0xf3000243,124,7,1029,0,127,35,127,0,2918])
assert 'UFS BCM rsc_version=1029 rsc_error=0 bcm_read=127 bcm_raised=35 bcm_confirmed=127 mc_before=0 mc_after=2918' in next(summarize([line(12,[bcm])]))
md=packet([0xf5000243,92,8,3,0,0x1027,448,16,450,0])
irq=packet([0xf6000243,44,9,1,13170,0x12345678,99,10,20,30])
view=packet([0xf7000243,28,9,140,170,3,4,2,2,2])
preempt=packet([0xf8000243,4,3,2,171840,176675,0,0x08110000,0x08f03c0c,0x0bcac410])
assert 'PREEMPT count=2 first_net=171840 first_gross=176675 bt=00000000/08110000/08f03c0c resume=0bcac410' in next(summarize([line(12,[preempt])]))
assert 'UFS VIEW alias_pages=140 view_pages=170 alias_io=3 view_io=4 alias_unmanaged=2 alias_cache=2 alias_unwritable=2' in next(summarize([line(12,[view])]))
observed=next(summarize([line(12,[irq])]))
assert 'IRQ DMA irq_slow=1 irq_peak_ticks=13170 irq_site=305419896 md_setup_ms=99 s1_wait_ms=10 s1_install_ms=20 s1_revoke_ms=30' in observed
timeline=runpy.run_path(str(Path(__file__).with_name('login-display-report.py')))['timeline']
summary='\n'.join(timeline([observed,observed,'12 PANIC Interrupts held disabled timed out: 548 us >= 500 us (start: 1, end: 2)']))
assert summary.count('548.8 微秒，恢复点 0x12345678')==1 and '映射 20，解除 30' in summary
assert '普通中断屏蔽 548 微秒，阈值 500 微秒' in summary
assert 'UFS MD buffers=3 generic_md=0 bad_length=4135 bad_direction=448 prepare_fail=16 map_fail=450 generic_pages=0' in next(summarize([line(12,[md])]))
s1=packet([0xf4000243,92,8,3,0,0x1027,448,16,450,0])
assert 'UFS S1 s1_phase=3 s1_error=0 s1_control=4135 iova_pages=448 iova_releases=16 s1_commands=450 s1_fsr=0' in next(summarize([line(12,[s1])]))
