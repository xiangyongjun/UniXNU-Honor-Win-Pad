"""Summarize USB observations without joining separate enumerations or dumping pixels."""
import ast
import re
import sys
from pathlib import Path
from runpy import run_path

frames=run_path(str(Path(__file__).with_name('frame-report.py')))
preemption=run_path(str(Path(__file__).with_name('hes_irq_site.py')))['preemption']
line_re=re.compile(r'(\d+) tick=(\d+) (.*)')
process=re.compile(r'#(?:priority-|critical-)?\d+ (EXEC|EXIT|REASON) (\d+) (WindowServer|loginwindow|Finder|Dock|usermanagerd)(?: (.*))?')
desktop=re.compile(r"DESKTOP .*?'store_check': (\d+), 'persist_state': (\d+), 'write_pages': (\d+), 'syncs': (\d+), 'io_errors': (\d+), 'gpu_submissions': (\d+), .*")
persona=re.compile(r'PERSONA persona_set=(\d{1,3}) persona_read=(\d{1,3}) reads=(\d{1,10}) execs=(\d{1,10}) abort6=(\d{1,10}) nil_assert=(\d{1,10}) dropped=(\d{1,10})')
modes={0:'未观测',256:'未知值 0',257:'未知值 1',258:'非临时',259:'临时'}
names=('WindowServer','loginwindow','Finder','Dock','Setup Assistant')
marker=re.compile(r'#(?:priority-|critical-)?\d+ MARK (.+)')
touch_bus=re.compile(r'THP BUS (DOMAIN|ROUTE|FIFO|SE2|GPI|FAULT|SE_DMA|DMA_FAIL|MATRIX|IDENT|HEADER|REJECT)((?: [a-f0-9]{1,8}){4})')
frame_status=('有效','全零','全 FF','本帧长度异常','下帧长度异常','字节和不符',
              '接收长度不足','正文校验失败','数据块越界','矩阵过短','触点输出参数或数量异常')
touch_sources={1:'中断回调',2:'GPIO 锁存',3:'中断回调和 GPIO 锁存',4:'低电平',8:'短读探测'}
domain_steps={
    0:'旧版未记录失败步骤，无法区分通道和地址域',
    1:'路由快照、页表发布或寄存器绑定',
    2:'原始流匹配或路由已改变，或全局故障未清',
    3:'CB4 未确认空闲或寄存器初始值不符',
    4:'CB4 所有权或属性回读',
    5:'页表寄存器回读或翻译缓存同步',
    6:'CB4 启用、回读或故障检查',
    7:'流匹配发布或启用后回读',
    8:'启用后触控或存储地址域状态已改变',
    0x10:'GPI 寄存器映射',
    0x11:'通道状态冲突或 SE2 正在使用',
    0x12:'DMA 缓冲分配',
    0x13:'DMA 页固定',
    0x14:'物理页跨度不足',
    0x15:'DMA 页表构造',
    0x16:'分配后通道或 SE2 忙',
    0x20:'SMMU 未就绪或固件未确认释放 CB4',
    0x21:'CB4 寄存器映射',
    0x22:'已有接管尝试或 UFS 域不稳定',
    0x23:'找不到可安全使用的 QUP 路由',
}

def transport(msg, match):
    kind = match[1]
    a,b,c,d = (int(s,16) for s in match[2].split())
    info = None
    if kind=='DOMAIN':
        info=domain_steps.get(a)
    elif kind=='SE2' and a&1:
        info=f'FIFO 禁用，目标时钟 {d} Hz'
    elif kind=='ROUTE' and 4<=b<116 and a!=b:
        if a==116:
            info=f'仅 QUP 槽 {b}，未接管 GPI'
        elif 4<=a<116 and c<5:
            info=f'GPI 槽 {a}，QUP 槽 {b}，候选通道组 {c}'
    elif kind=='GPI' and c<5:
        info={0:'启动前置条件未满足', 1:'事件环分配', 2:'发送通道分配', 3:'接收通道分配',
              4:'发送通道启动', 5:'接收通道启动', 6:'通道启动命令完成，待验证传输'}.get(a)
    elif kind=='SE_DMA':
        info=f'SE DMA 已配置，时钟 {a} Hz'
    elif kind=='IDENT' and 1<=b<=5 and c in (0x1058c,0x10474) and a<=5:
        state=('传输失败','标准布局','第二布局','全零','全 FF','校验不符')[a]
        info=f'版本读取 {b} 次，{state}，帧地址 0x{c:x}，初始 {d} 字节'
    elif kind=='HEADER' and a<=5 and b in (0x1058c,0x10474):
        info=f'短读帧头{frame_status[a]}，地址 0x{b:x}'
    elif (kind=='REJECT' and 0<a<len(frame_status) and b in (0x1058c,0x10474)
          and 20<=c<=8192 and d in touch_sources):
        reason=('帧头' if a<=5 else '')+frame_status[a]
        info=f'{touch_sources[d]}触发整帧读取，地址 0x{b:x}，请求 {c} 字节，{reason}'
    elif kind=='MATRIX' and a in (10,11) and 0<b<=255 and 20<=c<=8192:
        info=f'选中矩阵类型 {a}，共 {b} 块，下一帧 {c} 字节，基线计数 {d}'
    elif kind in ('DMA_FAIL','FAULT') and d:
        info=f'传输失败，SMMU 故障状态 0x{d:x}'
    return msg if not info else f'{msg}（{info}）'

def boot_marker(msg):
    if msg=='THP IRQ':
        return 'THP IRQ（已注册中断处理程序）'
    if msg=='THP EDGE ISR':
        return 'THP EDGE ISR（中断回调确认了 GPIO 状态）'
    if msg=='THP EDGE LATCH':
        return 'THP EDGE LATCH（轮询读到 GPIO 锁存位）'
    if msg=='THP LEVEL LOW':
        return 'THP LEVEL LOW（轮询读到低电平）'
    if msg=='PMIC START FAIL':
        return 'PMIC 看门狗线程启动失败'
    if m:=re.fullmatch(r'PMIC n=(\d{1,10}) rc=(\d{1,5}) retry=([0-2]) peak_ms=(\d{1,10})',msg):
        n,rc,retry,gap=map(int,m.groups())
        if max(n,gap)>0xffffffff or rc>0xffff:
            return
        if rc==0:
            status='成功' if not retry else '重试成功'
        elif rc==0x1109 and retry<2:
            status='读取被丢弃，等待重试'
        else:
            status='停止喂狗'
        return (f'PMIC 看门狗 {status}，累计成功 {n} 次，返回码 0x{rc:x}，'
                f'本轮重试 {retry} 次，距上次成功的最大间隔 {gap} ms')
    if m:=re.fullmatch(r'ROOT begin_ms=(\d{1,10}) published_ms=(\d{1,10}) volumes_ms=(\d{1,10}) gpu_ms=(\d{1,10})',msg):
        start,pub,vol,gpu=map(int,m.groups())
        if start<=pub<=vol<=gpu<0xffffffff:
            return (f'设备计时起点至介质发布前 {start} ms，发布调用 {pub-start} ms，'
                    f'卷轮询阶段 {vol-pub} ms，之后至 GPU 探测前 {gpu-vol} ms，累计 {gpu} ms')
    if m:=re.fullmatch(r'IOWAIT match IOMedia ms=(\d{1,10}) rc=0',msg):
        if int(m[1])<0xffffffff:
            return f'IOMedia 匹配等待 {m[1]} ms，可能与启动阶段重叠'
    if m:=re.fullmatch(r'RAM4K n=(\d{1,10}) trim=(\d{1,10}) zero=(\d{1,10}) upl=(\d{1,10})/(\d{1,10}) vm=(\d{1,10})',msg):
        if max(map(int,m.groups()))<=0xffffffff:
            return (f'临时 Data 驻留 {m[1]} 页，UNMAP 回收 {m[2]} 页，全零写入 {m[3]} 页，'
                    f'内部 UPL 创建/销毁 {m[4]}/{m[5]}，VM 模式 {m[6]}')
    if m:=re.fullmatch(r'Z4K z=(\d{1,10}) n=(\d{1,10}) size=(\d{1,10})(?: upl=(\d{1,10})/(\d{1,10}))?(?: [^=]{1,38})?',msg):
        if max(map(int,m.groups('0')))<=0xffffffff:
            upl=f'，内部 UPL 创建/销毁 {m[4]}/{m[5]}' if m[4] else ''
            return f'内核分配区 {m[1]} 计数 {m[2]}，采样请求 {m[3]} 字节'+upl
    if m:=re.fullmatch(r'WRITER (ready|timeout) n=(\d{1,2}) target=[a-f0-9]{1,8}/[a-f0-9]{1,8} done=[a-f0-9]{1,8}/[a-f0-9]{1,8}',msg):
        return '显示等待 GPU 写入'+('完成' if m[1]=='ready' else '超时，延后换帧')
    if msg in ('THP WAIT','THP DESKTOP WAIT SUBMIT','THP HID BEGIN','THP FAMILY','THP HID',
               'THP WORKER FAIL','THP PRELOAD FAIL','THP PAD FAIL','THP MAP','THP CALIBRATED',
               'THP HEADER SAME','THP HEADER NEW','THP HEADER INVALID','THP BAD FRAME',
               'THP CLOCK FAIL','THP CLOCK RESTORED','THP CONFIG FAIL','THP POWER BEGIN',
               'THP SE2','THP SE2 BEGIN','THP RESET','THP RAIL','THP SPI FAIL','THP POLL'):
        return msg
    if msg in ('THP BUS STOP','THP PARENT HID','THP PARENT FALLBACK'):
        return msg
    if m:=touch_bus.fullmatch(msg):
        return transport(msg,m)
    if re.fullmatch(r'THP PADS capable=[a-f0-9]{1,8} claimed=[a-f0-9]{1,8}',msg):
        return msg

def timeline(lines):
    sessions={}
    for line in lines:
        line=line.strip()
        gap=re.fullmatch(r'(\d+) GAP (\d+) -> (\d+)',line)
        match=line_re.fullmatch(line)
        amfi=re.fullmatch(r'(\d+) PANIC "?AMFI: failed to create OSDictionary copy: (\d{1,10})\b(.*)',line)
        masked=re.fullmatch(r'(\d+) PANIC "?Interrupts held disabled timed out: (\d{1,10}) us >= (\d{1,10}) us(?: .*)?',line)
        timeout=re.fullmatch(r'(\d+) PANIC "?preemption disable timeout exceeded: '
            r'(?:gross \d{1,10}\.\d{1,3} ms, net )?(\d{1,10})\.(\d{1,3}) ms >= '
            r'(\d{1,10})\.(\d{1,3}) ms(?: .*)?',line,re.I)
        stack=re.fullmatch(r'(\d+) PANIC "?Invalid kernel stack pointer \(probable overflow\)\. at pc 0x[0-9a-fA-F]{16}, lr 0x[0-9a-fA-F]{16} .*',line)
        event=gap or match or amfi or masked or stack or timeout
        if not event:continue
        key=event[1]
        state=sessions.setdefault(key,dict(rows=[],sub=[],seen=set(),last=0,store=None))
        rows=state['rows']
        if stack:
            rows.append('内核崩溃，线程栈指针落入下保护页，疑似栈溢出')
            continue
        if masked:
            rows.append(f'内核崩溃，普通中断屏蔽 {masked[2]} 微秒，阈值 {masked[3]} 微秒')
            continue
        if timeout:
            # timeout.c prints the microsecond remainder without left padding.
            ms,us,limit,tail=map(int,timeout.groups()[1:])
            rows.append(f'内核崩溃，禁止抢占净时长 {ms}.{us:03} 毫秒，阈值 {limit}.{tail:03} 毫秒')
            continue
        if amfi:
            detail=re.search(r'\bAMFI-COPY proc=([A-Za-z0-9._-]{1,63}) D58 (?:CD [0-9a-fA-F]{12} (PROC|VNODE|BLOB)\b|NO ACTIVE COPY\b)',amfi[3])
            suffix=f'，进程 {detail[1]}，路径 '+(detail[2] or '未捕获') if detail else ''
            rows.append(f'内核崩溃，AMFI 复制权限字典失败，返回 {amfi[2]}'+suffix)
            continue
        if gap:
            rows.append(f'采集序号跳变 {gap[2]} → {gap[3]}')
            continue
        _,tick,body=match.groups()
        tick=int(tick)
        state['last']=tick
        prefix=f'{tick}  '
        if record:=preemption(body):
            count,net,gross,pcs=record
            old=state.get('preempt')
            if old and (count<=old[0] or old[1:]!=record[1:]):continue
            state['preempt']=record
            where=f'，恢复点 0x{pcs[-1]:08x}' if pcs[-1] else ''
            rows.append(prefix+f'禁止抢占超限 {count} 次，首次净时长 {net/24000:.3f} 毫秒，总时长 {gross/24000:.3f} 毫秒'+where)
            continue
        if body.startswith('MCQ LANES ') and (m:=re.search(
                r' its_cpu=([45]) its_write=([01]) its_before=([0189]) its_after=([0189]) its_seen=([0189]) its_polls=(\d{1,4})$',body)):
            cpu,write,before,after,seen,polls=map(int,m.groups())
            if polls>1000 or m.groups()==state.get('its'):continue
            state['its']=m.groups()
            if not write:
                why='写入前已启用' if (before|after)&1 else '写入前等待超时'
            elif after&8:
                why='写入后仍有挂起操作'
            elif seen&1:
                why='启用位曾置位，最终未保持'
            else:
                why='写入后未观察到启用位'
            rows.append(prefix+f'ITS 目标 CPU{cpu}，{why}，CTLR 位 0/3 由 {before} 变为 {after}，轮询 {polls} 次')
            continue
        if m:=re.fullmatch(r'IRQ DMA irq_slow=(\d+) irq_peak_ticks=(\d+) irq_site=(\d+) md_setup_ms=(\d+) s1_wait_ms=(\d+) s1_install_ms=(\d+) s1_revoke_ms=(\d+)',body):
            count,peak,site,*costs=map(int,m.groups())
            if max(count,peak,site,*costs)>0xffffffff:continue
            if count and (count,peak,site)!=state.get('irq'):
                state['irq']=count,peak,site
                where=f'，恢复点 0x{site:08x}' if site else ''
                rows.append(prefix+f'普通中断屏蔽超限 {count} 次，峰值 {peak/24:.1f} 微秒'+where)
            if max(costs)<0xffffffff:state['dma']=costs
            continue
        if m:=marker.fullmatch(body):
            if m[1] in ('THP PAIRED','THP FRAME','THP CONTACT','THP BASELINE',
                        'THP SPI FAIL','THP SE2','THP HID BEGIN','THP CALIBRATED'):
                state.setdefault('touch',set()).add(m[1])
            if summary:=boot_marker(m[1]):
                rows.append(prefix+summary)
                continue
        if (m:=re.fullmatch(r'DOCK dock_pid=(\d{1,10}) pid_changes=(\d{1,10}) calls=(\d{1,10}) last_call=(\d{1,10}) opens=(\d{1,10}) errors=(\d{1,10}) last_error=(\d{1,10})',body)):
            vals=tuple(map(int,m.groups()))
            if max(vals)>0xffffffff or not vals[0]:continue
            pid,changes,calls,last,opens,errors,err=vals
            state['seen'].add('Dock')
            if vals!=state.get('dock'):
                rows.append(prefix+f'Dock PID {pid}，PID 观测变化 {changes}，系统调用 {calls}，最近调用 {last}，成功打开 {opens}，筛选后错误 {errors}，最近错误调用 {err>>16} errno {err&65535}')
                state['dock']=vals
            continue
        if (m:=persona.fullmatch(body)):
            written,read,count,started,abort,nil,drops=map(int,m.groups())
            if written not in modes or read not in modes or max(count,started,abort,nil,drops)>0xffffffff:continue
            state['drops']=max(state.get('drops',0),drops)
            current=(written,read,count,started,abort,nil)
            if state.get('persona')!=current:
                rows.append(prefix+f'缓存写入 {modes[written]}，usermanagerd 读取 {modes[read]}，累计读取 {count}，启动 {started}，信号 6 退出 {abort}，空值断言 {nil}')
                state['persona']=current
            continue
        if body.startswith(("MOUNT {","{'seq':")) and len(body)<2048:
            try: data=ast.literal_eval(body[6:] if body.startswith("MOUNT ") else body)
            except (SyntaxError,TypeError,ValueError,RecursionError):continue
            if not isinstance(data,dict):continue
            if data.get('blank_fill') is True and not state.get('blank'):
                rows.append(prefix+'首次观测到清屏标志，曾收到全部图层关闭请求')
                state['blank']=True
            drops=data.get('dropped')
            if type(drops) is int and 0<=drops<=0xffffffff:
                state['drops']=max(state.get('drops',0),drops)
            if all(isinstance(data.get(k),list) for k in ('exec_seen','exit_seen')):
                started,exited=([n for n in names if n in data[k]] for k in ('exec_seen','exit_seen'))
                state['seen'].update(started)
                if state.get('flags')!=(started,exited):
                    rows.append(prefix+'累计启动标志 '+('、'.join(started) or '无')+'，退出标志 '+('、'.join(exited) or '无'))
                    state['flags']=(started,exited)
            continue
        if m:=re.fullmatch(r'#(?:priority-|critical-)?\d+ MARK (WS (?:FIRST METHOD|SUBMIT BEGIN|submit rc=[0-9a-f]+)|DEXT COPY (?:BEGIN|OK|NULL)|THP (?:DEXT (?:BEGIN|SERVER|FAIL)|FAIL phase=\d+ spi=-?\d+|PAIRED|FRAME|CONTACT|RESIZED|BASELINE)|DPU STABLE [0-9a-f ]+)',body):
            rows.append(prefix+m[1])
            continue
        if m:=re.fullmatch(r'BOOT CLOCK ws_ok_ms=(\d{1,10}) ws_error_ms=(?:NA|\d+) surface_ms=(\d{1,10}) .*',body):
            submit,surface=map(int,m.groups())
            if 0<submit<=surface<0xffffffff and not state.get('first_surface'):
                rows.append(prefix+f'设备端 WS 首次成功提交至首帧传输 {surface-submit} ms')
                state['first_surface']=True
            continue
        proc=process.fullmatch(body)
        if proc:
            kind,pid,name,detail=proc.groups()
            if kind=='EXEC':
                state['seen'].add(name)
                rows.append(prefix+f'{name} 启动 PID {pid}')
            elif kind=='REASON' and '_gPersonaManager != nil' in (detail or ''):
                rows.append(prefix+f'{name} PID {pid} Persona 管理器空值断言')
            elif kind=='EXIT' and (sig:=re.search(r'\bsig=(\d+)\b',detail or '')):
                rows.append(prefix+f'{name} PID {pid} 退出，信号 {sig[1]}')
            continue
        if (snap:=desktop.fullmatch(body)):
            status,mode,writes,syncs,errors,submitted=map(int,snap.groups())
            if status>65535 or mode>65535 or max(writes,syncs,errors,submitted)>0xffffffff:
                rows.append(prefix+'存储快照数值越界')
                continue
            state['sub'].append((tick,submitted))
            current=(status,mode,bool(writes),bool(syncs),errors)
            if state['store']!=current:
                state['store']=current
                check={255:'无探测结果',0:'卷头匹配',1:'签名未识别',2:'卷头校验失败',
                       3:'页数或种子不匹配',4:'读取失败',5:'首块全零，区域占用情况未知',
                       6:'未就绪'}.get(status,'未知状态')
                rows.append(prefix+f'存储检查 {status}（{check}），持久化状态 {mode}，写入页 {writes}，同步 {syncs}，错误 {errors}')
            state['counters']=tuple(max(x,y) for x,y in zip(state.get('counters',(0,0,0)),(writes,syncs,errors)))
            continue
        mark=frames['event'].fullmatch(line)
        if not mark:continue
        msg=mark[2]
        if msg=='initial blank fill':
            rows.append(prefix+'显示驱动完成全图层关闭后的黑色填充，触发原因未知')
            state['blank']=True
        elif (pix:=frames['pixel'].fullmatch(msg)):
            n,raw,alpha,lit,peak,pitch=map(int,pix.groups())
            if n and 0<=lit<=raw<=1440*2304 and alpha<=1440*2304 and peak<=255 and pitch==11520:
                rows.append(prefix+f'转换帧 {n} 非黑 {lit}/3317760')
        elif msg.startswith(('DPU ','SCAN ','STORE ','TRIO ')):
            # Keep the existing validated decoder and omit generic footer lines.
            for row in frames['report']([line]):
                if row.startswith(('直扫源帧','DPU ','Data ','垂直同步','面板时间戳','硬件同步','已确认退回','未确认回退','图层归属','FP16 ','相邻帧采样无效')) or (
                    msg.startswith('TRIO ') and row.startswith('第 ') and '，槽 ' in row):
                    rows.append(prefix+row)
    for key,state in sessions.items():
        if not state['rows'] and 'drops' not in state:continue
        yield f'USB {key}，按主机接收顺序，末条 tick {state["last"]}'
        if 'dma' in state:
            setup,wait,install,revoke=state['dma']
            yield (f'DMA 跨线程累计毫秒，准备 {setup}，等待 S1 锁 {wait}，'
                   f'映射 {install}，解除 {revoke}，并发时段可重叠')
        yield from state['rows']
        if touch:=state.get('touch'):
            paired='已观察到 HID 配对' if 'THP PAIRED' in touch else '未采到 HID 配对'
            if 'THP CONTACT' in touch:
                progress='已采到接触点，仍需确认桌面响应'
            elif 'THP BASELINE' in touch or 'THP FRAME' in touch:
                progress='已采到基线' if 'THP BASELINE' in touch else '已采到有效帧'
                progress+='，未采到接触点'
            else:
                progress='未采到有效帧或接触点'
            yield f'触控汇总，{paired}，{progress}'
        if 'drops' in state:yield f'内核诊断队列累计丢弃峰值 {state["drops"]}'
        if 'counters' in state:
            writes,syncs,errors=state['counters']
            yield f'Data 计数峰值 写入页 {writes}，同步 {syncs}，错误 {errors}'
        if state['sub']:
            yield '非 WindowServer GPU 提交计数峰值 '+str(max(v for _,v in state['sub']))
        missing=[name for name in ('Finder','Dock') if name not in state['seen']]
        if missing:yield '未采到 '+'、'.join(missing)+' 的启动事件'
        yield '接收时序可能受队列延迟影响。源帧统计不能证明面板已显示，缺失事件不能证明进程未运行。'
if __name__=='__main__':
    for row in timeline(sys.stdin):print(row)
