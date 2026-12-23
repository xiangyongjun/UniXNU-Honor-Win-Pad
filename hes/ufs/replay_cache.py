"""Observe UFSDxe cache operation addresses without executing DC instructions."""
from replay_stock import Uc, UC_ARCH_ARM64, UC_MODE_ARM, data, va, raw, off, pack
from unicorn.arm64_const import (UC_ARM64_REG_X0 as X0, UC_ARM64_REG_X1 as X1,
    UC_ARM64_REG_X2 as X2, UC_ARM64_REG_SP as SP, UC_ARM64_REG_LR as LR, UC_ARM64_REG_PC as PC)
from unicorn import UC_HOOK_CODE

def replay(option, mode, line, addr, size):
    u=Uc(UC_ARCH_ARM64,UC_MODE_ARM)
    u.mem_map(va,0x50000)
    u.mem_write(va,data[off:off+raw])
    u.mem_write(0x25d38,pack('<I',option))
    for r,v in [(X0,addr),(X1,size),(X2,mode),(SP,0x48000),(LR,0x40000)]:
        u.reg_write(r,v)
    ops=[]
    def step(cpu,pc,length,arg):
        if pc==0x74e8:
            cpu.reg_write(X0,line)
            cpu.reg_write(PC,cpu.reg_read(LR))
        elif pc in (0x761c,0x7624,0x762c):
            ops.append((pc,cpu.reg_read(X0)))
            cpu.reg_write(PC,pc+4)
        elif pc in (0x7670,0x7678):
            ops.append(pc)
    u.hook_add(UC_HOOK_CODE,step)
    u.emu_start(0x1bd30,0x40000,count=5000)
    assert u.reg_read(PC)==0x40000
    target={1:0x762c,2:0x761c,4:0x7624}[mode]
    expected=[(target,p) for p in range(addr&-line,addr+size,line)]
    assert ops==([] if option else expected+[0x7670,0x7678])

if __name__=='__main__':
    for line in (32,64,128):
        for mode in (1,2,4):
            for opt in (0,1):
                for addr,size in [(0x30000,256),(0x30400,64),(0x30403,129),(0x31000,1024)]:
                    replay(opt,mode,line,addr,size)
    print('72 UFSDxe synthetic cache ranges OK')
