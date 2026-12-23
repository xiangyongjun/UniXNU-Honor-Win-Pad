"""UFSDxe synthetic queue layout and address provenance, offline only."""
from replay_stock import Uc, UC_ARCH_ARM64, UC_MODE_ARM, data, va, raw, off, ctx, req, regs, pack, unpack_from
from unicorn.arm64_const import (UC_ARM64_REG_X0, UC_ARM64_REG_X1, UC_ARM64_REG_X2,
    UC_ARM64_REG_X19, UC_ARM64_REG_X21, UC_ARM64_REG_X24, UC_ARM64_REG_PC)

def replay(base, slot, publish):
    u=Uc(UC_ARCH_ARM64, UC_MODE_ARM)
    u.mem_map(va, (raw+4095)&~4095)
    u.mem_write(va, data[off:off+raw])
    u.mem_map(ctx,0x2000)
    u.mem_map(regs+0x4000,4096)
    def block(start,end):
        u.emu_start(start,end,count=100)
        assert u.reg_read(UC_ARM64_REG_PC)==end
    def read(addr,fmt='Q'):
        return unpack_from('<'+fmt,u.mem_read(addr,8*len(fmt)))
    u.reg_write(UC_ARM64_REG_X19,ctx)
    u.mem_write(ctx+8,pack('<Q',regs))
    u.mem_write(ctx+0x4a,bytes([publish]))
    block(0x14d70,0x14d74)
    size=u.reg_read(UC_ARM64_REG_X0)
    assert size==0x1400
    u.reg_write(UC_ARM64_REG_X1,size)
    u.reg_write(UC_ARM64_REG_X2,64) # synthetic alignment input
    block(0x7b28,0x7828)
    assert (u.reg_read(UC_ARM64_REG_X1),u.reg_read(UC_ARM64_REG_X2))==(2,4096)
    u.reg_write(UC_ARM64_REG_X0,base) # mock page allocator return
    block(0x14d78,0x14ddc if publish else 0x14d24)
    assert read(ctx+16,'QQQQ')==(base,base+4096)*2
    assert read(regs+0x4050)==(base*publish,)
    assert read(regs+0x4070)==((base+4096)*publish,)
    u.reg_write(UC_ARM64_REG_X19,req)
    u.reg_write(UC_ARM64_REG_X21,ctx)
    u.reg_write(UC_ARM64_REG_X24,slot)
    block(0x15474,0x154f8)
    assert read(req+0x18,'QQQQ')==(base+32*slot,)*2+(base+1024,)*2
    assert read(req+0x8c,'I')==(1<<slot,)

if __name__=='__main__':
    for base in (0xc2385000,0xc2386000,0xfffff000,0x100001000):
        for publish in (0,1):
            for slot in range(32):
                replay(base,slot,publish)
    print('256 synthetic UFSDxe queue layouts OK')
