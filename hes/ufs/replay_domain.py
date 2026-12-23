"""Trace stock UFS domain calls with simulated firmware services only."""
from replay_stock import Uc, UC_ARCH_ARM64, UC_MODE_ARM, data, va, raw, off, pack, unpack_from
from unicorn.arm64_const import (UC_ARM64_REG_X0 as X0, UC_ARM64_REG_X1 as X1,
    UC_ARM64_REG_X2 as X2, UC_ARM64_REG_X3 as X3, UC_ARM64_REG_SP as SP,
    UC_ARM64_REG_LR as LR, UC_ARM64_REG_PC as PC)
from unicorn import UC_HOOK_CODE

def trial(option, failure=None, done=False):
    u=Uc(UC_ARCH_ARM64, UC_MODE_ARM)
    u.mem_map(va,0x50000)
    u.mem_write(va,data[off:off+raw])
    u.reg_write(SP,0x48000)
    u.mem_write(0x27ec0,bytes([done]))
    u.mem_write(0x27ec8,pack('<Q',0x30000))
    assert data[0x25d38:0x25d3c]==pack('<I',2)
    u.mem_write(0x25d38,data[0x25d38:0x25d3c])
    calls=[]
    services={0x31000:'create',0x31004:'configure',0x31008:'attach'}
    for offset,pc in zip((0,64,16),services):
        u.mem_write(0x30000+offset,pack('<Q',pc))
    def step(cpu,pc,size,arg):
        if pc in (0x6f60,0x7028,0x6fc4,0x1bd94):
            cpu.emu_stop()
            return
        if pc==0x1df14:
            cpu.emu_stop()
            return
        if pc not in services and pc not in (0x7740,0x7bb8): return
        a,b,c,d=map(cpu.reg_read,(X0,X1,X2,X3))
        rc=0
        if pc==0x7740:
            assert cpu.mem_read(a,13)==b'EnableUfsIOC\0'
            if option is None: rc=1
            else: cpu.mem_write(b,pack('<I',option))
        elif pc in services:
            fn=services[pc]
            calls.append(fn)
            rc=int(fn==failure)
            if fn=='create': cpu.mem_write(a,pack('<Q',0x32000))
            else:
                assert a==0x32000
                if fn=='configure': assert b==(option or 0)
                else: assert cpu.mem_read(b,8)==b'UFS_MEM\0' and c==d==0
        cpu.reg_write(X0,rc)
        cpu.reg_write(PC,cpu.reg_read(LR))
    u.hook_add(UC_HOOK_CODE,step)
    u.emu_start(0x1de4c,0,count=150)
    assert u.reg_read(PC)==0x1df14
    sequence=list(services.values())
    if failure: sequence=sequence[:sequence.index(failure)+1]
    assert calls==([] if done else sequence)
    assert bool(u.mem_read(0x27ec0,1)[0])==(done or not failure)
    assert (u.reg_read(X0)==0)==(done or not failure)

    if not failure and not done:
        for mode,target in [(1,0x6f60),(2,0x7028),(4,0x6fc4)]:
            u.reg_write(SP,0x48000)
            u.reg_write(X2,mode)
            u.emu_start(0x1bd30,0,count=60)
            assert u.reg_read(PC)==(0x1bd94 if option==1 else target)

if __name__=='__main__':
    for opt in (None,0,1):
        for fail in (None,'create','configure','attach'):
            trial(opt,fail)
        trial(opt,done=True)
    print('15 UFSDxe domain paths OK (simulated services, initial option 2)')
