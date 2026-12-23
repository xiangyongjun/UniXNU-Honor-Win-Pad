"""Offline pinned UFSDxe link checks, synthetic UIC completion only."""
from replay_stock import (Uc, UC_ARCH_ARM64, UC_MODE_ARM, UC_HOOK_CODE,
    UC_HOOK_MEM_WRITE, data, va, raw, off, pack, ctx, regs)
from unicorn.arm64_const import (UC_ARM64_REG_X0 as X0, UC_ARM64_REG_X1 as X1,
    UC_ARM64_REG_X19 as X19, UC_ARM64_REG_SP as SP, UC_ARM64_REG_PC as PC,
    UC_ARM64_REG_LR as LR)

attrs=(0x1586,0x1587,0x156a,0x1520,0x1540,0x15a9,0x15a0)
codes=(0x70,0x75,0x77,0x78,0x7a,0x68,0x69)

def trial(first=False,fail=-1,kind='result',value=0x1234,trace=None,tx_fsm=False,query=None):
    assert not (tx_fsm and first)
    u=Uc(UC_ARCH_ARM64,UC_MODE_ARM)
    u.mem_map(va,0x60000)
    u.mem_write(va,data[off:off+raw])
    u.mem_write(ctx+8,pack('<Q',regs))
    u.mem_write(0x1bddc,bytes.fromhex('c0035fd6')) # delay stub
    seq=(0x41,) if tx_fsm else ((0x1561,) if first else attrs)
    def put(addr,x): u.mem_write(regs+0x4000+addr,pack('<I',x))
    put(0x30,7 if kind=='not_ready' else 15)
    put(0x20,0x400) # stale completion
    for reg,v in [(SP,0x4e000),(LR,0x30000),(X0,ctx),(X19,ctx)]:
        u.reg_write(reg,v)
    writes=[]
    errors=[]
    def record(event,attr=0):
        if trace is None: return
        def get(offset):
            return int.from_bytes(u.mem_read(regs+0x4000+offset,4),'little')
        trace.append((event,attr,get(0x30),get(0x20),get(0x98),get(0x9c)))
    record('begin')
    def store(cpu,access,addr,size,v,arg):
        assert size==4
        if addr==regs+0x4090:
            record('submit',writes[-3][1]>>16)
        writes.append((addr-regs-0x4000,v))
    def event(cpu,pc,size,arg):
        if pc==0x12428:
            if not errors: record('error',cpu.reg_read(X1))
            errors.append(cpu.reg_read(X1))
            cpu.reg_write(PC,cpu.reg_read(LR))
        elif pc==0x13230:
            put(0x20,0) # model write-one-to-clear after the store
        elif pc==0x1326c:
            i=len(writes)//5-1
            if i==fail and kind=='timeout': return
            put(0x98,1 if i==fail else 0)
            put(0x9c,value+i)
            put(0x20,0x400)
        elif pc==0x13320:
            record('success')
    u.hook_add(UC_HOOK_MEM_WRITE,store,begin=regs+0x4000,end=regs+0x4fff)
    for pc in (0x12428,0x13230,0x1326c,0x13320):
        u.hook_add(UC_HOOK_CODE,event,begin=pc,end=pc)
    end=0x15304 if first else 0x30000
    start=0x14344 if tx_fsm else (0x1533c if first else 0x134a4)
    if query is not None:
        assert tx_fsm
        flag,mode=query
        u.mem_write(0x31000,pack('<QBBBBI',ctx,0xf0,0,0,0,0x105189ab))
        u.mem_write(ctx+0x4a9,bytes([flag,3,mode]))
        u.mem_write(ctx+0x4b0,b'\x07')
        u.mem_write(0x32000,b'\xff'*4)
        u.reg_write(X0,0x31000)
        u.reg_write(X1,0x32000)
        start=0xddf8
        if mode!=1: seq=()
    u.emu_start(start,end,count=2000000)
    assert u.reg_read(PC)==end
    expected=[]
    for i,a in enumerate(seq):
        if kind=='not_ready': break
        expected.extend([(0x20,0x400),(0x94,a<<16),(0x98,0),(0x9c,0),(0x90,1)])
        if i==fail: break
    if first and fail<0: expected.append((0x60,1))
    assert writes==expected,(writes,expected)
    if fail>=0 and seq:
        reason={'result':0x11,'timeout':0x10,'not_ready':0x13}[kind]
        outer=0x18 if tx_fsm else (0x23 if first else codes[fail])
        assert errors==[reason,outer],errors
    else:
        assert not errors
        if not first and not tx_fsm:
            assert u.mem_read(ctx+0x30,5)==bytes((value+i)&255 for i in range(5))
            assert u.mem_read(ctx+0x36,4)==pack('<HH',value+5,value+6)

    if query is not None:
        assert u.reg_read(X0)==0
        result=int(fail>=0 or value!=1) if mode==1 else flag
        assert u.mem_read(0x32000,4)==bytes([7,3,result,255])
        return result
    if tx_fsm:
        assert u.reg_read(X0)==int(fail<0 and value==1)

def tx_trials(trace=None):
    for value in (0,1,2,0x101,0xffffffff):
        trial(value=value,trace=trace,tx_fsm=True)
    for fault in ('result','timeout','not_ready'):
        trial(fail=0,kind=fault,value=1,trace=trace,tx_fsm=True)

if __name__=='__main__':
    tx_trials()
    print('8 stock TX FSM cases OK')
    for first in (True,False):
        for value in (0,1,0x1234): trial(first,value=value)
        for i in range(1 if first else 7): trial(first,i)
        for fault in ('timeout','not_ready'): trial(first,0,fault)
    print('18 stock UIC link checks OK (synthetic responses, delay stub)')
