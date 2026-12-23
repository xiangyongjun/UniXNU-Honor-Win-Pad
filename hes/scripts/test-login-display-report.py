from pathlib import Path
from runpy import run_path
timeline=run_path(str(Path(__file__).with_name('login-display-report.py')))['timeline']
panic='22 PANIC Invalid kernel stack pointer (probable overflow). at pc 0xfffffff00bca00f0, lr 0xb5f0c0b00b8cda7c (saved state: 0)'
assert '疑似栈溢出' in '\n'.join(timeline([panic]))
assert '疑似栈溢出' not in '\n'.join(timeline([panic.replace('overflow','corruption or early boot')]))
slow='22 PANIC preemption disable timeout exceeded: gross 7.361 ms, net 7.160 ms >= 5.0 ms (start: 5726576231, end: 5726752906)'
assert '净时长 7.160 毫秒，阈值 5.000 毫秒' in '\n'.join(timeline([slow]))
assert '净时长 7.009 毫秒' in '\n'.join(timeline([slow.replace('7.160','7.9')]))
trace='22 tick=1 PREEMPT count=1 first_net=171840 first_gross=176675 bt=00000000/08110000/08f03c0c resume=0bcac410'
traces=[trace,trace,trace.replace('count=1','count=4'),trace.replace('22 tick','23 tick')]
out='\n'.join(timeline(traces))
assert out.count('禁止抢占超限')==3 and out.count('超限 4 次')==1
assert '首次净时长 7.160 毫秒，总时长 7.361 毫秒，恢复点 0x0bcac410' in out
for value in ('119999','176676','240000'):
    assert not list(timeline([trace.replace('171840',value)]))
assert not list(timeline([trace.replace('0bcac410','0bcac411')]))
report=run_path(str(Path(__file__).with_name('hes_irq_site.py')))['report']
no_sites=trace.split('bt=')[0]+'bt=00000000/00000000/00000000 resume=00000000'
assert len([s for s in report(None,[no_sites]*5) if '禁止抢占超限' in s])==1
lines=[
 '11 tick=3 #critical-1 EXEC 29 WindowServer',
 '11 tick=4 #critical-2 MARK SCAN 64 RGhA corner=84 grid=0',
 '22 tick=4 #priority-7 EXEC 5 Finder',
 '11 GAP 7 -> 10',
 '11 tick=9 #critical-4 REASON 7 usermanagerd failed assertion: _gPersonaManager != nil',
 '22 tick=10 #critical-2 MARK DPU RGBA16 40 3 4f',
 '11 tick=11 #priority-9 EXIT 7 usermanagerd status=0 sig=6 ns=2 code=6',
 '22 tick=12 #critical-3 MARK STORE RO status=5',
 '22 tick=13 #critical-4 MARK PIX 32 raw=1 alpha=3 lit=5 peak=255 pitch=11520',
 '22 tick=14 #critical-5 MARK PIX 33 raw=1 alpha=3 lit=1 peak=255 pitch=11520',
 '11 tick=12 #critical-5 MARK SCAN 8 BGRA corner=4097 grid=3',
 "22 tick=15 DESKTOP {'store_check': 5, 'persist_state': 0, 'write_pages': 0, 'syncs': 0, 'io_errors': 0, 'gpu_submissions': 12, 'gpu_busy_pct': 0} (gpu_submissions excludes WindowServer)",
]
a,b='\n'.join(timeline(lines)).split('USB 22，')
assert '左上角 84/4096' in a and '抽样无效' in a and '空值断言' in a and '信号 6' in a
assert '7 → 10' in a and '未采到 Finder、Dock' in a and '峰值' not in a
assert 'Finder 启动' in b and '未采到 Dock' in b and '峰值 12' in b
assert '区域占用情况未知' in b and '换帧 64 FP16 原页零拷贝' in b
assert '转换帧 32' not in b and '转换帧 33' in b and '空值断言' not in b
print('Login/display timeline: USB isolation, missing events, direct scan, invalid records and storage OK')
flags="11 tick=14 {'seq': 17, 'exec_seen': ['Finder', 'untrusted'], 'exit_seen': ['loginwindow']}"
result='\n'.join(timeline([flags,flags,"11 tick=15 MOUNT {'dropped': 125}", "11 tick=16 MOUNT {'dropped': 0}", "11 tick=17 {'seq': bad}"]))
assert result.count('累计启动标志 Finder，退出标志 loginwindow')==1
assert '未采到 Dock' in result and 'untrusted' not in result and '峰值 125' in result
print('Cumulative flags, invalid snapshot and queue loss OK')
sample=next(x for x in lines if ' DESKTOP ' in x)
def counters(w,s):
    return sample.replace("'write_pages': 0",f"'write_pages': {w}").replace("'syncs': 0",f"'syncs': {s}")
out='\n'.join(timeline([sample.replace("'store_check': 5","'store_check': 255"),sample,counters(2,0),counters(5,3),counters(42,6),counters(1<<32,7)]))
assert '无探测结果' in out and '区域占用情况未知' in out and '快照数值越界' in out
assert '写入页 2，同步 0' in out and 'Data 计数峰值 写入页 42，同步 6，错误 0' in out
print('E4 missing probe and counter-only changes OK')
blank="11 tick=20 {'seq': 19, 'blank_fill': True, 'exec_seen': ['WindowServer','loginwindow','Dock','Finder'], 'exit_seen': []}"
mark="11 tick=19 #critical-446 MARK initial blank fill"
result='\n'.join(timeline([mark,blank,blank,blank.replace('11 tick','12 tick')]))
assert result.count('黑色填充')==1 and result.count('首次观测到清屏标志')==1
assert '未采到' not in result and result.count('Finder、Dock')==2
print('Blank swap marker and cumulative GUI flags OK')
clock='11 tick=44 BOOT CLOCK ws_ok_ms=207575 ws_error_ms=NA surface_ms=207855 retired_ms=207855 lock_ms=8248 copy_ms=1'
events=['11 tick=10 #critical-12 MARK '+s for s in ('WS FIRST METHOD','WS SUBMIT BEGIN','DEXT COPY OK','THP FAIL phase=2 spi=-1')]
out='\n'.join(timeline(events+[clock.replace('207855','100'),clock,clock,clock.replace('11 tick','12 tick')]))
assert out.count('280 ms')==2 and 'WS FIRST METHOD' in out and 'DEXT COPY OK' in out and 'phase=2 spi=-1' in out
print('WS device clock, DEXT and touch failure markers OK')
touch=['11 tick=52 #critical-24 MARK THP '+s for s in ('RESIZED','BASELINE','CONTACT')]
out='\n'.join(timeline(touch))
assert all('THP '+s in out for s in ('RESIZED','BASELINE','CONTACT'))
def marker(text):
    return '11 tick=78 #priority-12 MARK '+text
root='ROOT begin_ms=8 published_ms=28 volumes_ms=98 gpu_ms=120'
ram='RAM4K n=513 trim=43 zero=65 upl=900/700 vm=2'
zone='Z4K z=459 n=900 size=4064 upl=940/900 site.struct upl.struct upl_page_info'
out='\n'.join(timeline([marker(s) for s in (
    root,root.replace('=98','=27'),root.replace('=120','=4294967295'),
    ram,ram.replace('513','4294967296'),zone,zone.replace('=940','=4294967296'),
    'IOWAIT match IOMedia ms=7558 rc=0','IOWAIT match IOMedia ms=10 rc=1',
    'WRITER timeout n=24 target=b/2 done=a/2','THP PRELOAD FAIL','THP WORKER FAIL',
    'THP HID BEGIN','THP CALIBRATED')]))
assert out.count('介质发布前')==1 and '8 ms，发布调用 20 ms，卷轮询阶段 70 ms，之后至 GPU 探测前 22 ms，累计 120 ms' in out
assert out.count('内部 UPL')==2 and '900/700，VM 模式 2' in out and '940/900' in out
assert out.count('IOMedia')==1 and '7558 ms' in out and '延后换帧' in out
assert all(s in out for s in ('THP PRELOAD FAIL','THP WORKER FAIL','THP HID BEGIN','THP CALIBRATED'))
import re
board=(Path(__file__).resolve().parents[1]/'package/HesTouchBoard.cpp').read_text()
for tag in re.findall(r'"MARK (THP [^"]+)"',board):
    tag=tag.replace('%u','2').replace('%d','-1').replace('%x','bc').replace('%s','GPI')
    assert tag in '\n'.join(timeline([marker(tag)])), tag
for kind in ('DOMAIN','ROUTE','FIFO','SE2','GPI','FAULT','SE_DMA','DMA_FAIL','MATRIX','IDENT','HEADER','REJECT'):
    tag='THP BUS '+kind+' 1 2 0 ffffffff'
    assert tag in '\n'.join(timeline([marker(tag)]))
assert '已注册中断处理程序' in '\n'.join(timeline([marker('THP IRQ')]))
assert '中断回调' not in '\n'.join(timeline([marker('THP IRQ'),marker('THP EDGE LATCH')]))
for status,reason in enumerate(('帧头全零','帧头全 FF','本帧长度异常','下帧长度异常','字节和不符',
                                 '接收长度不足','正文校验失败','数据块越界','矩阵过短','触点输出参数'),1):
    for source,path in ((1,'中断回调'),(2,'GPIO 锁存'),(3,'中断回调和 GPIO 锁存'),(4,'低电平'),(8,'短读探测')):
        decoded='\n'.join(timeline([marker(f'THP BUS REJECT {status:x} 1058c 1194 {source}')]))
        assert reason in decoded and path+'触发整帧读取' in decoded and '请求 4500 字节' in decoded,decoded
for suffix in ('0 1058c 1194 1','1 10474 2001 4','5 10474 1000 9','b 1058c 1194 2'):
    assert '触发整帧读取' not in '\n'.join(timeline([marker('THP BUS REJECT '+suffix)]))
print('Root clock, independent media wait, touch gates, SPI transport, GPU deferral and memory counters OK')

pmic=['PMIC START FAIL','PMIC n=1 rc=0 retry=0 peak_ms=0',
      'PMIC n=1 rc=4361 retry=0 peak_ms=10000','PMIC n=2 rc=0 retry=1 peak_ms=10250',
      'PMIC n=2 rc=4361 retry=2 peak_ms=10500','PMIC n=2 rc=265 retry=0 peak_ms=10000',
      'PMIC n=2 rc=0 retry=3 peak_ms=123','PMIC n=4294967296 rc=0 retry=0 peak_ms=0']
report='\n'.join(timeline([f'2 tick={i} #critical-{i} MARK {s}' for i,s in enumerate(pmic,1)]))
assert report.count('PMIC 看门狗')==6 and 'PMIC 看门狗线程启动失败' in report
assert '读取被丢弃，等待重试' in report and '重试成功' in report and '10250 ms' in report
assert report.count('停止喂狗')==2 and '0x109' in report
print('PMIC timer start, status, retry, stop and invalid samples OK')

def ctl(write,before,after,seen,polls=1000):
    return (f'7 tick=11 MCQ LANES device_depth=64 its_cpu=4 its_write={write} its_before={before} '
            f'its_after={after} its_seen={seen} its_polls={polls}')
traces=[ctl(0,1,1,1,0),ctl(0,8,8,8),ctl(1,0,9,9),ctl(1,0,0,1),ctl(1,0,0,0)]
report='\n'.join(timeline([t for row in traces for t in (row,row)]+[ctl(1,0,0,0,1001)]))
assert report.count('ITS 目标 CPU4')==5
for why in ('写入前已启用','写入前等待超时','写入后仍有挂起操作','启用位曾置位','写入后未观察到启用位'):
    assert why in report
print('ITS ownership, RWP timeouts and enable readback OK')

def recorded(usb,msg):
    return f'{usb} tick=99 #critical-37 MARK {msg}'

old=['THP PARENT HID','THP BUS SE2 1 20202864 0 927c00','THP BUS DOMAIN 0 0 0 0',
     'THP SPI FAIL','THP PAIRED']
current=['THP PARENT FALLBACK','THP BUS ROUTE 74 9 5 0','THP BUS SE_DMA 927c00 0 1 0',
         'THP BUS IDENT 2 3 10474 1000','THP BUS HEADER 5 10474 1 0',
         'THP BUS MATRIX b 2 1194 7','THP FRAME','THP BASELINE','THP CONTACT',
         'TRIO 129 s=010 grid=1440/1436/1440 mid=1024/768/1024 diff=0/0/0',
         'TRIO 130 s=232 grid=0/0/0 mid=0/0/0 diff=0/1/0']
output='\n'.join(timeline([recorded(12,x) for x in old]+[recorded(13,x) for x in current]))
a,b=output.split('USB 13，')
assert 'PARENT HID' in a and '9600000 Hz' in a and '旧版未记录失败步骤' in a
assert '已观察到 HID 配对，未采到有效帧或接触点' in a and '中央源帧' not in a
assert '仅 QUP 槽 9' in b and 'PARENT FALLBACK' in b and 'SE DMA 已配置' in b
assert '矩阵类型 11，共 2 块，下一帧 4500 字节' in b
assert '版本读取 3 次，第二布局，帧地址 0x10474，初始 4096 字节' in b
assert '帧头字节和不符，地址 0x10474' in b
assert '未采到 HID 配对，已采到接触点' in b and '中央源帧明暗交替' in b
assert b.count('相邻帧采样无效')==1
for step,expected in [(3,'CB4'),(0x13,'页固定'),(0x20,'固件'),(0x23,'QUP')]:
    assert expected in '\n'.join(timeline([recorded(1,f'THP BUS DOMAIN {step:x} 0 1 e0')]))
assert not list(timeline([recorded(1,'THP BUS DOMAIN 100000000 0 1 e0')]))
print('Goodix transport, matrix and contact evidence, adjacent-frame and USB isolation OK')
