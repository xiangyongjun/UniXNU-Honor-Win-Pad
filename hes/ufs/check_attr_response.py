"""Replay the stock READ ATTR response parser through its value stores."""
from replay_stock import Uc, UC_ARCH_ARM64, UC_MODE_ARM, data, va, raw, off, pack
from unicorn.arm64_const import (UC_ARM64_REG_SP as SP, UC_ARM64_REG_X20 as X20,
    UC_ARM64_REG_X22 as X22, UC_ARM64_REG_PC as PC)

for value in (0,1,2,3,4,0x11,0x01020304,0xffffffff):
    u=Uc(UC_ARCH_ARM64,UC_MODE_ARM)
    u.mem_map(va,0x60000)
    u.mem_write(va,data[off:off+raw])
    sp=0x50000
    u.reg_write(SP,sp)
    u.reg_write(X22,sp)
    u.reg_write(X20,0x40000)
    u.mem_write(sp+0x28,pack('<Q',0x41000))
    u.mem_write(sp+0x38,pack('<I',32))
    msg=bytes.fromhex('36000000 00010000 00000000 03020000 00000000')
    u.mem_write(0x41020,msg[:-4]+pack('>III',0x12345678,value,0x87654321)+bytes(4))
    u.emu_start(0x12d34,0x12d7c,count=500)
    assert u.reg_read(PC)==0x12d7c
    assert u.mem_read(0x4000c,8)==pack('<II',0x12345678,value)
print('8 synthetic UFSDxe READ ATTR value extractions OK')
