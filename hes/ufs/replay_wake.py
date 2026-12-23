"""Replay stock UFSDxe ungate wrapper with synthetic clock and UIC calls."""
from replay_stock import Uc, UC_ARCH_ARM64, UC_MODE_ARM, UC_HOOK_CODE, data, pack, ctx, regs
from unicorn.arm64_const import (UC_ARM64_REG_X0 as X0, UC_ARM64_REG_X1 as X1,
    UC_ARM64_REG_LR as LR, UC_ARM64_REG_PC as PC, UC_ARM64_REG_SP as SP)

def trial(flag, failure, hcs=0x10f):
    u=Uc(UC_ARCH_ARM64,UC_MODE_ARM)
    u.mem_map(0x1000,0x60000)
    u.mem_write(0x1000,data[0x1000:])
    u.mem_write(0x31000,pack('<Q',ctx))
    u.mem_write(ctx+8,pack('<Q',regs))
    u.mem_write(ctx+0x4a9,bytes([flag,3]))
    u.mem_write(regs+0x4030,pack('<I',hcs))
    u.mem_write(regs+0x4020,pack('<I',0x400 if failure=='timeout' else 0x420))
    u.mem_write(0x1bddc,bytes.fromhex('c0035fd6'))
    for r,v in [(SP,0x48000),(LR,0x30000),(X0,0x31000)]:
        u.reg_write(r,v)
    calls=[]
    def step(cpu,pc,size,arg):
        calls.append((pc,cpu.reg_read(X1)))
        cpu.reg_write(X0,int(pc==0x13168 and failure=='uic'))
        cpu.reg_write(PC,cpu.reg_read(LR))
    for pc in (0x1b0d8,0x13168,0x12428):
        u.hook_add(UC_HOOK_CODE,step,begin=pc,end=pc)
    u.emu_start(0x11d94,0x30000,count=2000000)
    assert u.reg_read(PC)==0x30000
    expected=[(0x1b0d8,3)]
    if not flag:
        expected.append((0x13168,0x18))
        if failure:
            code={'uic':0x96,'timeout':0x98,'status':0x99}[failure]
            expected.extend([(0x12428,code),(0x12428,0x2b4)])
    assert calls==expected,calls
    assert bool(u.reg_read(X0))==bool(not flag and failure)
    assert u.mem_read(ctx+0x4a9,1)[0]==int(flag or failure!='uic')

    # Repeat on the same emulated controller without any fresh exit event.
    # The second call has a successful UIC stub and a normal HCS.
    calls.clear()
    retry=not flag and failure=='uic'
    failure='timeout'
    u.mem_write(regs+0x4030,pack('<I',0x10f))
    u.mem_write(regs+0x4020,pack('<I',0x400))
    for r,v in [(SP,0x48000),(LR,0x30000),(X0,0x31000)]:
        u.reg_write(r,v)
    u.emu_start(0x11d94,0x30000,count=2000000)
    assert u.reg_read(PC)==0x30000
    second=[(0x1b0d8,3)]
    if retry:
        second.extend([(0x13168,0x18),(0x12428,0x98),(0x12428,0x2b4)])
    assert calls==second,calls
    assert bool(u.reg_read(X0))==retry

if __name__=='__main__':
    for flag in (0,1):
        for fault in ('uic','timeout',None):
            trial(flag,fault)
        for status in range(8):
            trial(flag,'status' if status>2 else None,(status<<8)|15)
    print('22 paired stock ungate/exit cases OK (clock and UIC stubbed)')
