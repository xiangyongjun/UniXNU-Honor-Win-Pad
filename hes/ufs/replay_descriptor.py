"""Run the pinned stock device descriptor builder up to its first controller access."""
from replay_stock import Uc, UC_ARCH_ARM64, UC_MODE_ARM, data, va, raw, off, pack, unpack_from
from unicorn import UC_HOOK_CODE
from unicorn.arm64_const import (UC_ARM64_REG_X21 as X21, UC_ARM64_REG_X0 as X0, UC_ARM64_REG_X1 as X1,
    UC_ARM64_REG_X2 as X2, UC_ARM64_REG_SP as SP, UC_ARM64_REG_LR as LR, UC_ARM64_REG_PC as PC)

def build(base,tag,flag=None,*,activate=False,block=None):
    u=Uc(UC_ARCH_ARM64,UC_MODE_ARM)
    u.mem_map(va,0x60000)
    u.mem_write(va,data[off:off+raw])
    u.mem_map(base,8192)
    ctx=0x40000
    u.mem_write(0x41000,pack('<Q',ctx))
    u.mem_write(ctx+16,pack('<QQQQ',base,base+4096,base,base+4096))
    u.mem_write(ctx+60,pack('<I',tag))
    u.reg_write(X21,0x41000)
    u.reg_write(SP,0x50000)
    u.reg_write(X0,0x41000)
    def step(cpu,pc,length,arg):
        if pc==0xa57c:
            assert cpu.reg_read(X1)==0 and cpu.reg_read(X2)in (200,48,16,104)
            cpu.mem_write(cpu.reg_read(X0),bytes(cpu.reg_read(X2)))
            cpu.reg_write(PC,cpu.reg_read(LR))
    u.hook_add(UC_HOOK_CODE,step)
    if flag is not None:
        assert flag in (0,1,3)
        u.mem_write(0x41009,bytes([2 if flag==3 else 1]))
        u.reg_write(X1,flag)
    if activate:
        assert flag is None
        u.reg_write(X1,1)
    if block is not None:
        n=8 if block<0 else 4096
        u.mem_write(0x41008,bytes([0,64]))
        u.mem_write(0x41010,pack('<I',n))
        u.mem_write(0x41018,pack('<Q',base+4096))
        u.mem_write(0x42000,bytes([0x25]) if block<0 else pack('>BBIBH',0x28,0,block,0,1))
        u.reg_write(X1,0x42000)
    u.emu_start(0x12190 if block is not None else 0xf36c if activate else 0x105c4 if flag is None else 0x12c68 if flag==3 else 0x12a50,0x14704,count=2000)
    assert u.reg_read(PC)==0x14704
    words=unpack_from('<8I',u.mem_read(base,32))
    request=bytes(u.mem_read(base+1024,32))
    if block is not None:return words,request,bytes(u.mem_read(base+1120,16))
    return words,request

if __name__=='__main__':
    for base in (0xbd220000,0xbf510000,0xbfff0000):
        w,q=build(base,0)
        assert w==(0x21000000,0,15,0,base+1024,0,0x8000f,0x180000),w
        assert q==bytes.fromhex('16000000 00010000 00000000 01000000 0000001c')+bytes(12)
    print('Stock first device descriptor read: 28 bytes at 3 bases OK')
