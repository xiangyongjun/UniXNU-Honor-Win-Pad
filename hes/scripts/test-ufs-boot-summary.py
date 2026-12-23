"""Synthetic cumulative-counter comparisons without joining partial bursts."""
from pathlib import Path
import runpy,json,tempfile
summarize=runpy.run_path(str(Path(__file__).with_name('ufs-boot-summary.py')))['summarize']
with tempfile.TemporaryDirectory() as d:
    path=Path(d)/'samples'
    def row(t,entry,packets,ok=True):
        return dict(unix_ns=t*10**9,entry=entry,continuous=ok,ep0=packets)
    seq=[dict(unix_ns=10**9,devices=[]),
         row(2,1,[dict(tick=100,counter_hz=1000,ufs_ticks=100,ufs_commands=10)]),
         row(3,1,[dict(tick=200,route_ticks=80,service_ticks=100,total_reads=10,total_pages=40),
                  dict(tick=210,exec_seen=['WindowServer'])]),
         row(4,1,[dict(tick=220,exec_seen=['Finder'])],False),
         row(5,2,[dict(tick=230,exec_seen=['WindowServer','loginwindow'])]),
         row(6,3,[dict(tick=1,exec_seen=['Dock'])])]
    path.write_text('\n'.join(map(json.dumps,seq)))
    lines=list(summarize(path))
    assert len(lines)==3 and lines[0].startswith('WindowServer 2.0s')
    assert lines[1].startswith('loginwindow 4.0s') and lines[2].startswith('last 4.0s')
    assert 'scan_ms/batch=8.000 other_ms/batch=2.000' in lines[0]
print('Timing, partial burst, re-enumeration and tick reset OK')
with tempfile.TemporaryDirectory() as d:
    path=Path(d)/'io'
    def sample(t,pages):
        return row(t,1,[dict(tick=t,disk_pages=pages,demand_pages=pages//2)])
    seq=[sample(1,100),sample(3,1124)]
    path.write_text('\n'.join(map(json.dumps,seq)))
    assert 'physical_MiB/s=2.00 demand_MiB/s=1.00' in next(summarize(path))
    path.write_text('\n'.join(map(json.dumps,seq+[sample(4,5)])))
    assert 'MiB/s' not in next(summarize(path))
print('Physical and requested page rates, counter reset OK')
with tempfile.TemporaryDirectory() as d:
    path=Path(d)/'samples'
    sample=dict(tick=10,ufs_ticks=100,ufs_commands=1,counter_hz=1000,
                tx_gear=5,rx_gear=5,tx_lanes=2,rx_lanes=2,surface_transferred=True)
    path.write_text('\n'.join(map(json.dumps,[row(1,1,[sample]),row(3,1,[dict(sample,tick=11,gpu_submitted=True)])])))
    lines=list(summarize(path))
    assert len(lines)==3 and lines[0].startswith('surface_transferred 0.0s')
    assert lines[1].startswith('gpu_submitted 2.0s') and 'tx=G5X2 rx=G5X2' in lines[1]
print('First surface, GPU submission and negotiated link OK')
with tempfile.TemporaryDirectory() as d:
    path=Path(d)/'queues'
    packets=[dict(tick=1,counter_hz=1000,ufs_ticks=500,ufs_commands=1),
             dict(tick=2,route_ticks=20,service_ticks=500,total_pages=256,total_reads=10),
             dict(tick=3,lock_ms=100,copy_ms=None),
             dict(tick=4,mac_depth=16,hw_queues=10),
             dict(tick=5,direct_pages=144,quarantine=0),
             dict(tick=6,scatter_pages=128,completed_mask=0x305,poll_commands=22,exec_seen=['Finder'])]
    path.write_text('\n'.join(map(json.dumps,[row(1,1,packets),row(2,2,[dict(tick=8,queue_peak=2)])])))
    first,last=summarize(path)
    for field in ('service_MiB/s=2.00','lock_ms=100','hw_queues=10','direct_pages=144','scatter_pages=128','queues_used=4'):
        assert field in first and field not in last
    assert 'copy_ms=' not in first and 'queue_peak=2' in last
print('Service rate, DMA, completion mask and re-enumeration isolation OK')
with tempfile.TemporaryDirectory() as d:
    path=Path(d)/'ws'
    def io(t,ticks,count,entry=1,hz=1000,ok=True,surface=False):
        return row(t,entry,[dict(tick=t,exec_seen=['WindowServer'],ufs_ticks=ticks,
                                  ufs_commands=count,counter_hz=hz,surface_transferred=surface)],ok)
    def report(*samples):
        path.write_text('\n'.join(map(json.dumps,samples)))
        return next(s for s in summarize(path) if s.startswith('surface_transferred'))
    line=report(io(1,0,0),io(2,49,4),io(3,99,8),io(4,100,9,ok=False),
                io(5,400,40),io(6,0,0),io(7,500,4,hz=2000),
                io(18,600,6,hz=2000),io(19,640,9,hz=2000,surface=True))
    for token in ('ws_to_surface_s=18.00','ws_sampled_s=3.00','ws_commands=11 ',
                  'ws_service_s=0.119','ws_light_s=2.00'):
        assert token in line,line
    assert 'ws_to_surface' not in report(io(1,10,1),io(2,50,2,entry=2,surface=True))
    line=report(io(1,10,1),io(2,50,2,entry=2),io(3,80,5,entry=2,surface=True))
    assert 'ws_to_surface_s=1.00' in line and 'ws_commands=3 ' in line
print('WindowServer to first surface, gaps, reset, threshold and USB isolation OK')
only_entry=runpy.run_path(str(Path(__file__).with_name('ufs-boot-summary.py')))['only_entry']
with tempfile.TemporaryDirectory() as d:
    one,two=(Path(d)/name for name in ('head','tail'))
    def seen(t,entry):
        return dict(unix_ns=t*10**9,devices=[[0x1209,1,entry]])
    one.write_text('\n'.join(map(json.dumps,[dict(unix_ns=10**9,devices=[]),io(5,4,1,1),
        dict(unix_ns=20*10**9,devices=None),seen(330,2),io(336,300,5,2)])))
    two.write_text('\n'.join(map(json.dumps,[seen(337,2),io(339,450,8,2,surface=True),
                                             seen(350,3),io(360,1,1,3)])))
    a,b,c=only_entry([one,two],2)
    assert a.startswith('WindowServer 6.0s') and b.startswith('surface_transferred 9.0s')
    assert 'ws_commands=3 ' in b and 'ws_service_s=0.150 ' in b and c.startswith('last 9.0s')
    assert not list(only_entry([one,two],4))
    assert next(only_entry([one,two],1)).startswith('WindowServer 0.0s')
    assert list(only_entry([one,two],2,5))==[]
    assert list(only_entry([one,two],2,6))[-1].startswith('last 6.0s')
    assert list(only_entry([one,two],2,9))==[a,b,c]
print('Silent boot, split read-only captures and USB-relative milestones OK')
