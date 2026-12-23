"""Synthetic completion only. No transfer acceptance or timeout model."""
from replay_nop import build
from replay_stock import Uc, UC_ARCH_ARM64, UC_MODE_ARM, data, va, raw, off, pack
from unicorn.arm64_const import UC_ARM64_REG_X21, UC_ARM64_REG_SP, UC_ARM64_REG_PC
from itertools import product
from unicorn import UC_HOOK_CODE

base=0xbf510000
stock,_=build(base,0)
def parse(words,reader,reply):
    u=Uc(UC_ARCH_ARM64,UC_MODE_ARM)
    u.mem_map(va,0x60000)
    u.mem_write(va,data[off:off+raw])
    u.mem_map(base,8192)
    stack=0x50000
    u.reg_write(UC_ARM64_REG_SP,stack)
    u.reg_write(UC_ARM64_REG_X21,stack)
    u.mem_write(base,pack('<8I',*words))
    dest=words[4]+(words[6]>>16)*4
    assert dest+4*(words[6]&65535)<=base+8192
    u.mem_write(dest,bytes([reply]))
    u.mem_write(stack+0x28,pack('<Q',reader[4]))
    u.mem_write(stack+0x38,pack('<I',(reader[6]>>16)*4))
    u.hook_add(UC_HOOK_CODE,lambda cpu,*args: cpu.emu_stop(),begin=0x1312c,end=0x1312c)
    u.emu_start(0x130b4,0x130d8,count=500)
    pc=u.reg_read(UC_ARM64_REG_PC)
    assert pc in (0x130d8,0x1312c),hex(pc)
    return pc==0x1312c

if __name__=='__main__':
    old=(0x11000000,0,15,0,base+4096,0,0x00800080,0)
    for cmd,ucd,layout,reader,reply in product((old,stock),repeat=5):
        w=list(layout)
        w[0]=cmd[0]
        w[4]=ucd[4]
        w[2]=0 # successful synthetic completion
        typ=0x20 if reply==stock else 0x36
        expected=typ==0x20 and reader[4]==w[4] and reader[6]==w[6]
        assert parse(w,reader,typ)==expected
    print('32 stock NOP response branch cases OK (synthetic completion)')
