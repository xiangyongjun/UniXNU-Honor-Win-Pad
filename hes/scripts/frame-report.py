"""Summarize HES frame evidence from live.txt or events.txt, per USB enumeration."""
import re
import sys

event = re.compile(r'^(\d+) tick=\d+ #critical-\d+ MARK (.+)$')
pixel = re.compile(r'PIX (\d+) raw=(\d+) alpha=(\d+) lit=(\d+) peak=(\d+) pitch=(\d+)')
box = re.compile(r'BOX (\d+) xy=(\d+),(\d+)-(\d+),(\d+) rgb=([0-9a-fA-F]{6}) other=(\d+)')
grid = re.compile(r'GOP copy=(\d+) path=2 src=(\d+) dst=(\d+) diff=(\d+) rows=(\d+) bg=(\d+)')
pending = re.compile(r'SRC (\d+) pending f=([0-9a-f]+) target=([0-9a-f]+)/([0-9a-f]+) done=([0-9a-f]+)/([0-9a-f]+)', re.I)
hang = re.compile(r'HANG (?P<sample>\d+) fence=(?P<fence>[0-9a-f]+) reason=[0-9a-f]+ cp=(?P<status>[0-9a-f]+) hook=[01]', re.I)
irq = re.compile(r'IRQ (\d+) n=[0-9a-f]+ seen=[0-9a-f]+ fatal=([0-9a-f]+) cp=[0-9a-f]+ prot=[0-9a-f]+ mask=[0-9a-f]+', re.I)
ring = re.compile(r'RING (\d+) rp=([0-9a-f]+)/([0-9a-f]+) wp=([0-9a-f]+) br=([0-9a-f]+)/([0-9a-f]+) bv=([0-9a-f]+)/([0-9a-f]+)', re.I)
bounds = re.compile(r'BOUNDS (\d+) f=([0-9a-f]+) start=([0-9a-f]+) body=([0-9a-f]+) tail=([0-9a-f]+) end=([0-9a-f]+) flags=([0-9a-f]+)', re.I)

ts = re.compile(r'TS (\d+) f=([0-9a-f]{1,8}) bv=([0-9a-f]{1,8}) final=([0-9a-f]{1,8})', re.I)

def ring_positions(messages):
    # A read pointer is a fetch boundary. It cannot identify the instruction executing.
    active = pointers = stamp = None
    for msg in messages:
        if msg.startswith('HANG '):
            active = hang.fullmatch(msg)
            pointers = stamp = None
        elif active and msg.startswith('TS '):
            stamp = ts.fullmatch(msg)
        elif active and (m := ring.fullmatch(msg)):
            if m[1] == active['sample'] and int(active['status'],16)==0:
                pointers = m
        elif active and pointers and (m := bounds.fullmatch(msg)):
            if m[1] != pointers[1] or m[2] != active['fence']:
                continue
            start,body,tail,end,flags = (int(x,16) for x in m.groups()[2:])
            # In circular order from start, all wrapped offsets follow unwrapped ones.
            def position(value):
                return (value < start, value)
            if max(start,body,tail,end,int(pointers[2],16),int(pointers[3],16)) >= 1<<18:
                continue
            if flags not in (4,5,7) or not position(start)<position(body)<position(tail)<position(end):
                continue
            def region(p):
                offset = position(int(p,16))
                if offset < position(body): return '前导'
                if offset < position(tail): return '任务'
                if offset < position(end): return '收尾'
                if offset == position(end): return '末端'
                return '范围外'
            yield (f'采样 {m[1]} fence {int(m[2],16)}，上下文重置 {flags&1}，CP 切页表 {(flags>>1)&1}，'
                   f'BR 读指针在{region(pointers[2])}，BV 读指针在{region(pointers[3])}。读指针可能预取，不能确定执行位置。')
            # Only a matching framed submission promises a BV write. Do not
            # order values across a reset or wrap, or infer an instruction.
            if stamp and stamp[1]==m[1] and stamp[2]==m[2]:
                target,bv,final = (int(x,16) for x in stamp.groups()[1:])
                if target and max(bv,final)<=target:
                    if final==target:
                        result='最终值已到目标，核对软件回收与源图像'
                    elif bv==target:
                        result='BV 已到目标，最终值未到，检查 BR 等待与最终写回'
                    else:
                        result='两项均未到目标，检查任务执行和 BV 写回'
                    yield f'采样 {m[1]} 写回值（十进制）目标 {target}，BV {bv}，最终 {final}。{result}。'
            active = pointers = stamp = None

def stalled_frames(messages):
    # Match by USB instance and source fence, never the global queue target.
    # Bit 23 is latched across frames, not a new interrupt on every sample.
    stalls=set()
    pending_writes={}
    detected=set()
    zero=set()
    for msg in messages:
        if m:=hang.fullmatch(msg):
            stalls.add(int(m['fence'],16))
        elif m:=pending.fullmatch(msg):
            flags=int(m[2],16)
            if flags&1:
                continue
            for ring in range(2):
                target,done=int(m[3+ring],16),int(m[5+ring],16)
                if flags&(2<<ring) and 0 < ((target-done)&0xffffffff) < 0x80000000:
                    pending_writes.setdefault((ring,target,done),set()).add(int(m[1]))
        elif m:=irq.fullmatch(msg):
            if int(m[2],16)&0x800000:
                detected.add(int(m[1]))
        elif m:=pixel.fullmatch(msg):
            if not any(map(int,m.groups()[1:5])):
                zero.add(int(m[1]))
    for (ring,target,done),ids in pending_writes.items():
        matches=sorted(ids & detected & zero)
        if target in stalls and matches:
            yield (f'GPU 挂起检测命中 fence {target}，队列 {ring} 完成到 {done}。'
                   f'源缓冲区有待完成写入、RGBA 全零且已记录挂起中断的帧为 {", ".join(map(str,matches))}。')

def secure_context(messages):
    rows=[m[4:] for m in messages if m.startswith('CSW ')]
    if not rows:
        return
    stages=('未知','冷启动条件','分配缓冲区和建表','选择安全域','注册共享元数据',
            '共享只读页表','移交上下文缓冲区','挂接 SID 2','逐页检查地址转换')
    pattern=(r'phase=(\d+) err=(\d+) tables=(\d+) pages=(\d+) domain=(\d+) '
             r'probe=(\d+) q=([01])')
    reports=[m for row in rows if (m:=re.fullmatch(pattern,row))]
    if not reports:
        checkpoints=[int(m[1]) for row in rows if (m:=re.fullmatch(r'phase=([4-8])',row))]
        if checkpoints:
            last=checkpoints[-1]
            yield f'安全上下文最后记录到第 {last} 步（{stages[last]}）开始，未收到完整结果。'
            return
    if len(reports)!=1:
        yield '安全上下文结果缺失或重复，不能确定最后一步是否完成。'
        return
    phase,err,tables,pages,domain,probe,q=map(int,reports[0].groups())
    if err or domain or probe or q:
        stage=stages[phase] if phase<len(stages) else '未知'
        yield f'安全上下文在第 {phase} 步（{stage}）停止，已共享 {tables} 页表页，已检查 {pages} 个数据页。'
        if q:
            yield '相关缓冲区已隔离，本轮启动不可复用。'
    elif (phase,tables,pages)==(8,3,319):
        yield '安全域已检查 319 页地址转换。'
        pos=rows.index(reports[0][0])
        if (all(re.fullmatch(r'phase=[4-8]',row) for row in rows[:pos]) and
                rows[pos+1:]==['bind rc=0 count=1','trusted window verified']):
            yield '固件请求已绑定，GPU 受保护地址范围回读一致。'
    else:
        yield '安全上下文阶段或页数与预期不符。'

def hwsched(messages):
    # The probe runs once per cold boot. Never fill missing fields from a
    # different enumeration or combine two conflicting sets of records.
    rows = [s[4:] for s in messages if s.startswith('HWS ')]
    if not rows:
        return
    for failure in ('maps failed', 'GMU not ready', 'power unavailable'):
        if failure in rows:
            yield 'GMU 启动提前停止，记录为 ' + failure + '。'
            return
    stages = ('性能表初始化', 'HWSCHED', 'KPROF', '核心启动', 'AQE', 'START',
              '电源与寄存器检查', 'CP 初始化', 'ZAP 与模式设置', '上下文注册',
              '队列注册', '单任务执行')
    reasons = {2:'内存请求无法满足', 4:'平台请求未支持', 5:'报文格式错误',
               6:'非预期应答', 7:'请求被拒绝', 8:'传输失败', 9:'硬件状态或寄存器访问异常',
               10:'等待超时', 11:'容量不足', 12:'参数或状态不符', 13:'任务未完整完成'}
    fw = r'FW core=([0-9a-f]{1,8}) hfi=([0-9a-f]{1,8})'
    status = (r'step=(\d+) ack=(\d+) rc=(\d+) tx=[0-9a-f]{1,8} rx=[0-9a-f]{1,8} '
              r'data=[0-9a-f]{1,8} st=[0-9a-f]{1,8}')
    job = r'JOB rd=(\d+) eop=(\d+) result=([0-9a-f]{1,8}) power=(\d+) retire=[01]'
    records = [s for s in rows if not s.startswith('MEM ')]
    burst = None
    if any(s.startswith('BURST ') for s in records):
        pattern=r'BURST n=96 sent=(\d+) ok=(\d+) bad=(\d+) wr=(\d+)'
        if len(records)!=4 or not (b:=re.fullmatch(pattern,records[1])):
            yield 'GMU 连续任务记录不全、重复或乱序。'
            return
        burst=tuple(map(int,b.groups()))
        del records[1]
        job=job.replace('retire=[01]',r'retire=(\d+)')
    steps = [m for s in records if (m := re.fullmatch(status, s, re.I))]
    if len(steps) == 1 and int(steps[0][3]):
        step, _, rc = map(int, steps[0].groups())
        stage = stages[step] if step < len(stages) else '未知阶段'
        if burst and step==11:
            stage='连续任务执行'
            sent,verified,bad,wr=burst
            yield f'已发布 {sent} 个任务，最近完整验证到第 {verified} 个，写指针为 {wr}。'
            if bad:
                yield f'首次检测到写回值不符的任务序号为 {bad}。'
        yield f'GMU 在第 {step} 步（{stage}）停止，RC {rc}，{reasons.get(rc,"未知返回值")}。'
        mem = [s for s in rows if s.startswith('MEM ')]
        if step == 5 and rc == 2 and len(mem) == 1:
            req = re.fullmatch(r'MEM n=(\d+) kind=5 flags=([0-9a-f]{1,8}) bytes=(\d+) align=[0-9a-f]{1,8}', mem[0], re.I)
            if req and int(req[2],16) & 0x1000:
                yield (f'此前已回复 {req[1]} 项服务请求。固件要求 {req[3]} 字节的安全特权上下文记录，'
                       '驱动未提供该映射，测试任务尚未提交。')
        return
    if len(records) != 3 or not (f := re.fullmatch(fw, records[0], re.I)) or not (
            s := re.fullmatch(status, records[1], re.I)) or not (j := re.fullmatch(job, records[2], re.I)):
        yield 'GMU 记录不完整、重复或乱序，无法确认任务结果。'
        return
    if tuple(int(v,16) for v in f.groups()) != (0x50030030,0x20070001):
        yield 'GMU 核心或 HFI 版本与荣耀固件不符，需核对版本。'
    # Five startup ACKs, two CP commands and two context commands.
    elif tuple(map(int,s.groups())) != (11,9,0) or int(j[4]) != 9:
        yield 'GMU 步骤、应答数或电源状态不符，无法确认任务结果。'
    elif burst:
        if burst==(96,96,0,140) and (int(j[1]),int(j[2]),int(j[3],16),int(j[5]))==(140,96,0x5e9a8460,96):
            yield 'GMU 连续 96 个任务通过，已核对回绕位置、完成通知和写回值。未测试桌面渲染。'
        else:
            yield 'GMU 连续任务计数、回绕位置或写回值不符。'
    elif (int(j[1]),int(j[2]),int(j[3],16)) != (12,1,0x5e9a8401):
        yield 'GMU 队列读取、完成值或写回结果与预期不符。'
    elif any(s.startswith('GMU ') for s in messages):
        yield 'GMU 单任务自检通过。桌面渲染需另查提交和像素记录。'
    else:
        yield 'GMU 单任务通过，已核对队列读取、完成值和写回结果。此实验未测试桌面渲染。'

def render_status(messages):
    rows=[s[4:] for s in messages if s.startswith('GMU ')]
    if not rows:
        return
    if 'vm probe failed' in rows:
        yield '独立进程页表验证失败，未发布 Metal。'
    elif 'vm probe ok' in rows:
        yield '独立进程页表验证通过，已切回内核页表。'
        if 'private VM write verified' in rows:
            yield '进程独有测试页的 GPU 写回值已核对。'
    # Fence numbers survive a context rebind. Firmware timestamps restart
    # at one, and USB can omit either half of a sampled submission.
    issued={}
    completed=set()
    stopped=False
    for row in rows:
        issue=re.fullmatch(r'issue f=(\d+) ws=([01]) ib=(\d+) dw=(\d+)',row)
        if issue:
            f,ws,count,words=map(int,issue.groups())
            if f in issued or f in completed:
                issued[f]=None
            else:
                issued[f]=(ws,count,words)
            continue
        if row.startswith('ib1 '):
            sample=re.fullmatch(r'ib1 f=(\d+) rc=([0-9a-f]+) st=(\d+) seen=(\d+) ccu=(\d+)/(\d+)/(\d+) tail=[A-Za-z0-9-]{1,16}',row)
            if not sample:
                yield 'IB1 记录不完整。'
                continue
            f,rc,status,seen,a840,a810,other=sample.groups()
            f=int(f)
            job=issued.get(f)
            if not job or not job[0] or f in completed or stopped:
                continue
            if int(rc,16) or int(status) or not 0<int(seen)==job[2]<=1024:
                yield f'围栏 {f} 的 IB1 未完整读取或解码，不能判断缓存配置。'
            elif int(a810) or int(other):
                yield f'围栏 {f} 的 IB1 含非 A840 缓存配置，A810 默认值 {a810} 次，其他值 {other} 次。'
            elif int(a840):
                yield f'围栏 {f} 的 IB1 含 A840 缓存配置 {a840} 次，尚需核对硬件完成记录。'
            else:
                yield f'围栏 {f} 的 IB1 未见直接写入缓存配置。'
            continue
        if row.startswith('edge '):
            edge=re.fullmatch(r'edge f=([34]) pre=(\d+) post=(\d+) wr=(\d+)',row)
            if edge:
                yield f'围栏 {edge[1]} 前标记 {edge[2]}，后标记 {edge[3]}，预期均为 {edge[1]}。标记不代表渲染完成。'
            else:
                yield '前后标记记录不完整。'
        if stopped and row.startswith('late '):
            late=re.fullmatch(r'late n=(\d+) ts=(\d+) wr=(\d+) rd=(\d+) sop=(\d+) eop=(\d+)(?: pre=(\d+) post=(\d+))?',row)
            if late:
                marks=f'，前后标记 {late[7]}/{late[8]}' if late[7] else ''
                yield f'超时复查 n={late[1]}，读写位置 {late[4]}/{late[3]}，SOP/EOP {late[5]}/{late[6]}，目标 {late[2]}{marks}。'
        if row.startswith('stop '):
            stopped=True
            yield 'GMU 已停止提交。' + row
            sop=re.fullmatch(r'stop stage=10 rc=10 .* sop=(\d+)',row)
            if sop:
                yield f'超时时任务开始标记 SOP 为 {sop[1]}，请与同一上下文的时间戳比对。'
        if stopped and row.startswith('fetch '):
            match=re.fullmatch(r'fetch pipe=([12]) part=(pre|draw|post|unknown|moving|untracked|ambiguous) state=([0-9a-f]+)',row)
            if match:
                pipe='BR' if match[1]=='1' else 'BV'
                part={'pre':'前标记','draw':'绘制段','post':'后标记','unknown':'未匹配','moving':'读数变化','untracked':'未跟踪','ambiguous':'地址重合'}[match[2]]
                yield f'{pipe} 管线 IB1 基址比对结果为{part}，状态 0x{match[3]}。地址匹配不能证明执行完成。'
            else:
                yield '管线基址记录不完整。'
        if stopped and row.startswith('bridge='):
            match=re.fullmatch(r'bridge=([0-9a-f]+) context=([0-9a-f]+)',row)
            if match:
                yield f'CP2GMU 状态 0x{match[1]}，上下文切换控制 0x{match[2]}。'
        if stopped and row.startswith('pipe='):
            pipe=re.fullmatch(r'pipe=([12]) left=([0-9a-f]+) init=([0-9a-f]+) inner=([0-9a-f]+) sqe=([0-9a-f]+) hw=([0-9a-f]+)',row)
            if pipe:
                name='BR' if pipe[1]=='1' else 'BV'
                left,initial,inner=(int(pipe[i],16) for i in (2,3,4))
                yield f'{name} 管线 IB1 剩余 {left} 字，初始 {initial} 字，IB2 剩余 {inner} 字。读取进度不能证明执行完成。'
        if not row.startswith('job '):
            continue
        m=re.fullmatch(r'job f=(\d+) ib=(\d+) ts=(\d+) rd=(\d+) eop=(\d+) ret=(\d+) rc=(\d+)',row)
        if not m:
            yield 'GMU 任务记录不完整。'
            continue
        fence,ibs,ts,rd,eop,ret,rc=map(int,m.groups())
        if rc or not (fence and 0<ibs<=160 and 0<ts==eop==ret and rd<1012 and rd%4==0):
            yield f'原生围栏 {fence} 未确认完成，固件时间戳 {ts}，写回 {eop}，通知 {ret}，返回值 {rc}。'
        elif not stopped and fence not in completed and issued.get(fence):
            ws,count,words=issued[fence]
            if ws and count==ibs and words:
                yield f'WindowServer 围栏 {fence} 已完成，首个 IB 长度 {words} 个字，时间戳 {ts}。'
        completed.add(fence)
    for fence,issue in issued.items():
        if issue and issue[0] and fence not in completed:
            yield f'WindowServer 围栏 {fence} 尚无配对的完成记录。'

def pixel_transitions(messages):
    previous = None
    for msg in messages:
        if not msg.startswith('PIX '):
            continue
        match = pixel.fullmatch(msg)
        if not match:
            previous = None
            continue
        n, raw, alpha, lit, peak, pitch = map(int, match.groups())
        if not (n and lit <= raw <= 1440*2304 and alpha <= 1440*2304 and
                peak <= 255 and bool(peak) == bool(lit) and pitch >= 1440*8):
            previous = None
            continue
        if previous and previous[0] < n and bool(previous[1]) != bool(lit):
            a, count = previous
            gap = '，中间复制未完整采样' if n != a+1 else ''
            yield f'复制 {a} → {n} 非黑像素 {count} → {lit}，原始 RGB 非零像素 {raw}{gap}。'
        previous = (n, lit)

def matched_scanout(messages):
    # The decimal copy number links CPU audit and PRESENT. Flip indices
    # in register logs are hex and need not have the same value.
    records={}
    for pos,msg in enumerate(messages):
        kind=msg.split(' ',1)[0]
        if kind=='PIX':
            m=pixel.fullmatch(msg)
        elif kind=='GEN':
            m=re.fullmatch(r'GEN (\d+) epoch=[\da-f]+ gen=[\da-f]+ sub=([\da-f]{1,8}) hw=([\da-f]{1,8}) sw=[\da-f]+ reset=([\da-f]{1,8})',msg)
        elif kind=='IRQ':
            m=re.fullmatch(r'IRQ (\d+) n=[\da-f]+ seen=[\da-f]+ fatal=([\da-f]{1,8}) cp=[\da-f]+ prot=[\da-f]+ mask=[\da-f]+',msg)
        elif kind=='DPU':
            m=re.fullmatch(r'DPU PRESENT (\d+) ok=([01]) us=(\d{1,17})',msg)
        else:
            continue
        if not m or len(m[1])>10 or not 0<int(m[1])<=256:
            continue
        record=records.setdefault(m[1],{})
        record[kind]=None if kind in record else (pos,m)
    for n,record in records.items():
        keys=('GEN','IRQ','PIX','DPU')
        if not all(record.get(k) for k in keys):
            continue
        entries=[record[k] for k in keys]
        if entries!=sorted(entries,key=lambda item:item[0]):
            continue
        gen,irq,pix,present=[m for _,m in entries]
        submitted,done,reset=(int(v,16) for v in gen.groups()[1:])
        if not submitted or submitted!=done or reset or int(irq[2],16) or present[2]!='1':
            continue
        raw,alpha,lit,peak,pitch=map(int,pix.groups()[1:])
        if not (lit<=raw<=1440*2304 and alpha<=1440*2304 and peak<=255 and bool(lit)==bool(peak) and pitch>=11520):
            continue
        yield (f'第 {n} 次复制时 GPU 提交和完成序号均为 {done}，采样未报致命中断或复位。'
               f'送显前非黑 {lit}/3317760，DPU 提交成功，耗时 {present[3]} 微秒。')

def report(lines):
    sessions = {}
    evidence = {}
    for line in lines:
        m = event.fullmatch(line.rstrip())
        if not m:
            continue
        entry, msg = m.groups()
        if not msg.startswith(('TRIO ', 'BAND ', 'SCAN ', 'STORE ', 'DPU ', 'DIRTY ', 'PRESENT ', 'ROWS ', 'TILE ', 'GMU ', 'HWS ', 'CSW ', 'GOP ', 'SRC ', 'GEN ', 'IRQ ', 'HANG ', 'CP ', 'TS ', 'IB ', 'IBREAD ', 'INIT ', 'RING ', 'BOUNDS ', 'MMU ', 'PIX ', 'BOX ', 'WS submit ', 'USB REARM ', 'surface transfer', 'swap retired')):
            continue
        evidence.setdefault(entry,[]).append(msg)
        log = sessions.setdefault(entry, [])
        if msg.startswith('TRIO '):
            t=re.fullmatch(r'TRIO ([1-9][0-9]{0,9}) s=([0-3]{3}) grid=([0-9]{1,4}/[0-9]{1,4}/[0-9]{1,4}) mid=([0-9]{1,4}/[0-9]{1,4}/[0-9]{1,4}) diff=([0-9]{1,4}/[0-9]{1,4}/[0-9]{1,4})',msg)
            if t:
                trio_end,trio_slots=int(t[1]),t[2]
                trio_grid,trio_mid,trio_diff=([int(x) for x in s.split('/')] for s in t.groups()[2:])
            if (not t or not 3<=trio_end<=0xffffffff or max(trio_grid)>1440 or max(trio_mid)>1024 or
                    max(trio_diff)>2464 or any(s in '23' and d for s,d in zip(trio_slots,trio_diff))):
                log.append('相邻帧采样无效')
                continue
            result=f'第 {trio_end-2}–{trio_end} 帧，槽 {trio_slots}，全屏非黑 {t[3]}（各 1440 点），中央 {t[4]}（各 1024 点）'
            if any(trio_diff):
                result+=f'，复制差异 {t[5]}'
            elif set(trio_slots)<=set('01'):
                result+='，三帧采样与副本一致'
            if trio_slots[0]==trio_slots[2]!=trio_slots[1]:
                for label,counts,limit in [('全屏',trio_grid,144),('中央',trio_mid,32)]:
                    a,b,c=counts
                    if abs(a-c)<=limit//4 and abs(b-a)>=limit and abs(b-c)>=limit:
                        result+=f'，{label}源帧明暗交替'
            log.append(result)
            continue
        if msg.startswith('BAND '):
            t=re.fullmatch(r'BAND ([1-9]\d{0,9}) (COPY|DIRECT) lit=(\d{1,4})/(\d{1,4})/(\d{1,4}) edge=(\d{1,4})/(\d{1,4})/(\d{1,4}) diff=(\d{1,4})',msg)
            if (not t or int(t[1])>0xffffffff or (t[2]=='DIRECT' and int(t[9])) or
                    any(int(v)>limit for v,limit in zip(t.groups()[2:],(2560,2560,3200,2544,2544,3180,8320)))):
                log.append('分区采样无效')
                continue
            result='直扫' if t[2]=='DIRECT' else f'源帧与送显副本差异 {t[9]}/8320'
            log.append(f'第 {t[1]} 帧左上、右上、底部非黑点 {t[3]}/{t[4]}/{t[5]}，'
                       f'亮度跳变 {t[6]}/{t[7]}/{t[8]}，{result}')
            continue
        if msg.startswith('SCAN '):
            t=re.fullmatch(r'SCAN ([1-9][0-9]{0,9}) (RGhA|BGRA) corner=([0-9]{1,4}) grid=([0-9]{1,4})',msg)
            if not t or int(t[1])>0xffffffff or int(t[3])>4096 or int(t[4])>3236:
                log.append('直扫源帧抽样无效')
            else:
                log.append(f'直扫源帧 {t[1]} {t[2]} 正 RGB 样点，左上角 {t[3]}/4096，其他区域 {t[4]}/3236')
            continue
        if msg.startswith('STORE '):
            t=re.fullmatch(r'STORE RO status=([0-6])',msg)
            states=('头部与当前种子匹配，未挂载','未识别 SHNGDATA 签名，保留现有内容',
                    '版本、长度或校验失败','数据区页数或种子不匹配','读取失败',
                    '首块全零，区域占用情况未知','设备或种子未就绪')
            log.append('Data 只读探测  '+states[int(t[1])] if t else 'Data 探测记录无效')
            continue
        if msg.startswith('DPU '):
            t=re.fullmatch(r'DPU ([A-Z0-9_]+) ([0-9a-f]{1,8}) ([0-9a-f]{1,8}) ([0-9a-f]{1,8})',msg)
            if t:
                name=t[1]
                a,b,c=(int(x,16) for x in t.groups()[1:])
                if name=='START':
                    log.append(f'DPU 模式 {a} 布局及计数器通过 {b} 地址转换就绪 {c}')
                elif name=='VSYNC' and b in (1,2):
                    clock='面板时间戳' if b==1 else '接口帧计数器'
                    log.append(f'垂直同步通知 {a} 来源为{clock}，采样值 {c:#x}')
                elif name=='HALF' and a in (0,1):
                    log.append(f'FP16 直扫允许 {a} 格式 {b:#x} 通道 {c:#010x}')
                elif name=='INPUT' and a in (0,1):
                    log.append(f'FP16 全屏布局 {a} 行距 {b} 分配 {c} 字节')
                elif name=='RGBA16' and a and b in (2,3):
                    log.append(f'DPU 换帧 {a} FP16 原页零拷贝，槽 {b} 帧计数 {c}')
                elif name=='ZERO' and a and b in (2,3):
                    log.append(f'DPU 换帧 {a} BGRA 零拷贝，槽 {b} 帧计数 {c}')
                elif name=='FP16' and a and b in (0,1):
                    # Firmware uses the legacy FP16 tag for both owned CPU slots,
                    # including plain BGRA copies and scaled swaps.
                    log.append(f'DPU 换帧 {a} CPU 缓冲区 BGRA 直扫，槽 {b} 帧计数 {c}')
                elif name=='REUSE' and b in (2,3):
                    log.append(f'第 {a} 次换帧后重复提交当前扫描槽 {b}，转到 BGRA 双缓冲')
                elif name=='STABLE' and b>a:
                    log.append(f'第 {a} 和 {b} 次换帧均回到 BGRA，本次启动停用 FP16 直扫')
                elif name=='ROLLBACK':
                    log.append('已确认退回启动帧缓冲' if a==1 else '未确认回退，保留扫描页')
                elif name=='TE_FAIL':
                    log.append('面板时间戳停滞，尝试接口帧计数器')
                elif name=='TIMER':
                    log.append('硬件同步停止，回退软件定时器')
                elif name=='LOST':
                    log.append('图层归属或硬件状态异常，停止切换并保留扫描页')
                else:
                    log.append(msg)
            else:
                log.append(msg)
            continue
        if msg.startswith('DIRTY '):
            t = re.fullmatch(r'DIRTY ([0-9]{1,3}) bytes=([0-9]{1,8})',msg)
            area = 1440*2304*4
            if t and int(t[2]) <= area and int(t[2])%64 == 0:
                log.append(f'复制 {t[1]} 写入显存 {t[2]} 字节，占整帧 {int(t[2])*100/area:.5f}%')
            else:
                log.append('显存写入量记录无效')
            continue
        if msg.startswith('GMU clip '):
            t = re.fullmatch(r'GMU clip f=([0-9]+) mask=([a-f0-9]) sc=([a-f0-9]{1,8})/([a-f0-9]{1,8}) vp=([a-f0-9]{1,8})/([a-f0-9]{1,8})',msg)
            if not t:
                log.append('裁剪记录不完整')
                continue
            mask,tl,br,vt,vb = (int(x,16) for x in t.groups()[1:])
            def rect(a,b,flag):
                if mask&flag!=flag:return '未知'
                x,y=a&65535,a>>16
                w,h=(b&65535)-x+1,(b>>16)-y+1
                if w<=0 or h<=0:return '空或无效'
                return f'({x},{y}) {w}×{h}'
            log.append(f'GMU 首次绘制前 f={t[1]} 屏幕裁剪 {rect(tl,br,3)} 视口裁剪 {rect(vt,vb,12)}')
            continue
        if msg.startswith('PRESENT '):
            t = re.fullmatch(r'PRESENT ([0-9]{1,3}) staged=([01]) us=([0-9]{1,17})',msg)
            if not t:
                log.append('显存写入计时不完整')
            elif t[2]=='1':
                log.append(f'复制 {t[1]} 暂存帧写入显存及屏障 {t[3]} µs（不含面板刷新）')
            else:
                log.append(f'复制 {t[1]} 直接写入，写入耗时已包含在转换中，末尾屏障 {t[3]} µs')
            continue
        if msg.startswith('ROWS '):
            t = re.fullmatch(r'ROWS ([0-9]{1,3}) audit=([01]) us=([0-9]{1,17})/([0-9]{1,17})',msg)
            if t:
                n,a,u,v = map(int,t.groups())
                mode = '带统计' if a else '常规'
                log.append(f'复制 {n} {mode}转换 上半屏 {u} µs 下半屏 {v} µs 合计 {u+v} µs（不含写屏障和面板刷新）')
            else:
                log.append('分段计时记录不完整')
            continue
        if msg.startswith('TILE '):
            t = re.fullmatch(r'TILE ([0-9]{1,3}) src=([0-9a-f]{24}) dst=([0-9a-f]{24})',msg)
            if t:
                n,source,dest = t.groups()
                diff = sum(x!=y for x,y in zip(source,dest))
                log.append(f'复制 {n} 分区亮度抽样（左源图 右显存，0 暗至 f 亮）有 {diff}/24 区不同')
                for i in range(0,24,4):
                    log.append(f'  {source[i:i+4]}  {dest[i:i+4]}')
            else:
                log.append('分区亮度记录不完整')
            continue
        p = pixel.fullmatch(msg)
        if p:
            frame, raw, alpha, lit, peak, pitch = map(int, p.groups())
            # HES-W00 full-frame half-float copy. Pitch includes any padding.
            area = 1440 * 2304
            if max(raw, alpha, lit) > area:
                state = '像素计数超过面板面积，跳过判断'
            elif lit:
                state = f'转换时非黑占比 {lit / area:.4%}（1440×2304）'
            elif raw:
                state = '原始 RGB 有非零位，转换后全黑'
            elif alpha:
                state = 'RGB 全黑，Alpha 有非零位'
            else:
                state = 'RGBA 均为零'
            log.append(f'帧 {frame}  {state}  非黑 {lit}  峰值 {peak}  原始 RGB {raw}  Alpha {alpha}  行字节 {pitch}')
        elif msg.startswith('PIX '):
            log.append('像素记录不完整，跳过判断')
        elif msg.startswith('BOX '):
            bounds = box.fullmatch(msg)
            if not bounds:
                log.append('非黑区域记录不完整，跳过判断')
                continue
            frame, x0, y0, x1, y1 = map(int, bounds.groups()[:5])
            rgb, other = bounds.groups()[5:]
            w, h = x1 - x0 + 1, y1 - y0 + 1
            if not (0 <= x0 <= x1 < 1440 and 0 <= y0 <= y1 < 2304 and
                    int(rgb,16) and int(other) < w*h):
                log.append(f'复制 {frame} 非黑区域数据异常，跳过判断')
                continue
            log.append(f'复制 {frame} 非黑区域 ({x0},{y0}) 至 ({x1},{y1})，范围 {w}×{h}，首个非黑像素 #{rgb}，另有 {other} 个非黑像素颜色不同')
        elif grid.fullmatch(msg):
            log.append('384 点抽样  '+msg)
        elif msg.startswith('GOP copy=0 '):
            log.append('启动画面  '+msg)
        else:
            log.append(msg)
    for entry, log in sessions.items():
        yield 'USB '+entry
        if any(s.startswith('直扫源帧 ') and '/4096' in s for s in log):
            yield '直扫统计只读左上角 64×64 及其余网格点。零命中不能证明全屏为黑，非零也不能证明面板出图。'
        yield from matched_scanout(evidence[entry])
        yield from pixel_transitions(evidence[entry])
        yield from secure_context(evidence[entry])
        yield from hwsched(evidence[entry])
        yield from render_status(evidence[entry])
        yield from stalled_frames(evidence[entry])
        yield from ring_positions(evidence[entry])
        yield from log
        if not any(s.startswith(('帧 ', 'HWS ', 'CSW ')) for s in log):
            yield '没有完整的整帧像素记录，无法判断整帧是否全黑。'
    if not sessions:
        yield '未收到画面记录。'
    else:
        yield '整帧统计只覆盖指定复制帧。转换结果不代表面板已经显示。'
        yield 'GEN 为写入记录，sub、hw、sw 为全局提交、硬件完成和软件回收序号，均用十六进制。'
        yield '未启用抢占时，全局软件序号可能保持为零。仅凭 sw=0 无法判定回收停滞。'
        yield 'no-match 仅表示没有匹配到仍在写入的任务。缺失记录不按零处理。'

if __name__ == '__main__':
    for row in report(sys.stdin):
        print(row)
