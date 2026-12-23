"""Replay the first busy poll and the stock error snapshot on synthetic memory."""
from replay_stock import Uc, UC_ARCH_ARM64, UC_MODE_ARM, data, va, raw, off, pack, unpack_from, ctx, req, regs
from unicorn import UC_HOOK_CODE
from unicorn.arm64_const import UC_ARM64_REG_X0, UC_ARM64_REG_X1, UC_ARM64_REG_SP, UC_ARM64_REG_PC

def trial(status):
    u=Uc(UC_ARCH_ARM64,UC_MODE_ARM)
    u.mem_map(va,0x60000)
    u.mem_write(va,data[off:off+raw])
    u.mem_write(ctx+8,pack('<Q',regs))
    u.mem_write(ctx+0x4c8,pack('<I',10))
    u.mem_write(req+0x8c,pack('<I',1))
    u.mem_write(regs+0x4058,pack('<I',1))
    samples=[status,11,22,33,44,55,66]
    for offset,value in zip((0x20,0x38,0x3c,0x40,0x44,0x48,0xcc),samples):
        u.mem_write(regs+0x4000+offset,pack('<I',value))
    u.reg_write(UC_ARM64_REG_X0,ctx)
    u.reg_write(UC_ARM64_REG_X1,req)
    u.reg_write(UC_ARM64_REG_SP,0x4f000)
    def stop(cpu,pc,size,arg):
        cpu.emu_stop()
    for pc in (0x14848,0x133a0):
        u.hook_add(UC_HOOK_CODE,stop,begin=pc,end=pc)
    u.emu_start(0x147b4,0,count=160)
    if status&0x71804:
        assert u.reg_read(UC_ARM64_REG_PC)==0x133a0
        assert list(unpack_from('<7I',u.mem_read(ctx+0x3cc,28)))==samples
    else:
        assert u.reg_read(UC_ARM64_REG_PC)==0x14848

if __name__=='__main__':
    for status in [0,0x1400]+[1<<i for i in range(32)]:
        trial(status)
    print('34 synthetic busy-poll and error snapshot cases OK')
