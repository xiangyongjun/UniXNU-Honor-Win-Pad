"""Offline HES UFSDxe control flow checks. No device or physical memory access."""
from pathlib import Path
from hashlib import sha256
from struct import unpack_from, pack
from unicorn import Uc, UC_ARCH_ARM64, UC_MODE_ARM, UC_HOOK_CODE, UC_HOOK_MEM_WRITE
from unicorn.arm64_const import (UC_ARM64_REG_X0, UC_ARM64_REG_X1, UC_ARM64_REG_X19,
    UC_ARM64_REG_X20, UC_ARM64_REG_SP, UC_ARM64_REG_PC, UC_ARM64_REG_LR)

root = Path(__file__).resolve().parents[2]
data = (root/'private/boot-input/modules/0d35cd8e-97ea-4f9a-96af-0f0d89f76567.efi').read_bytes()
if sha256(data).hexdigest() != '9086ddc7437540a0774d33776a6aea427a00b385d814aaf69a137eb48955f04b':
    raise ValueError('unexpected UFSDxe')
pe, = unpack_from('<I', data, 60)
opt, = unpack_from('<H', data, pe+20)
name, size, va, raw, off = unpack_from('<8s4I', data, pe+24+opt)
assert name.rstrip(b'\0') == b'.text' and va == 4096
ctx, req, regs = 0x40000, 0x41000, 0x50000

def run(start, stops, slot, door=0, notification=0, running=1):
    u = Uc(UC_ARCH_ARM64, UC_MODE_ARM)
    u.mem_map(va, (raw+4095)&~4095)
    u.mem_write(va, data[off:off+raw])
    u.mem_map(ctx, 0x20000)
    u.mem_write(ctx+8, pack('<Q', regs))
    u.mem_write(ctx+0x4c8, pack('<I', 10))
    u.mem_write(req+0x8c, pack('<I', slot))
    for offset, value in [(0x4058,door),(0x4060,running),(0x4064,notification)]:
        u.mem_write(regs+offset, pack('<I',value))
    for r,v in [(UC_ARM64_REG_X0,ctx),(UC_ARM64_REG_X1,req),
                (UC_ARM64_REG_X19,ctx),(UC_ARM64_REG_X20,req),(UC_ARM64_REG_SP,regs)]:
        u.reg_write(r,v)
    events=[]
    def step(cpu, pc, length, arg):
        if pc in stops:
            cpu.emu_stop()
        elif pc == 0x1bd30:  # stub buffer maintenance, no real DMA
            cpu.reg_write(UC_ARM64_REG_PC,cpu.reg_read(UC_ARM64_REG_LR))
        elif pc == 0x7668:
            events.append('dmb')
    def write(cpu, access, addr, length, value, arg):
        events.append((addr-regs,length,value))
    u.hook_add(UC_HOOK_CODE,step)
    u.hook_add(UC_HOOK_MEM_WRITE,write,begin=regs,end=regs+0x4fff)
    u.emu_start(start,0,count=120)
    pc=u.reg_read(UC_ARM64_REG_PC)
    assert pc in stops
    return pc,events

if __name__=='__main__':
    for slot in (1,2,128,1<<31):
        for enabled in (0,1):
            pc,events=run(0x14704,{0x14770,0x147ac},slot,running=enabled)
            assert pc==(0x147ac if enabled else 0x14770)
            assert events==[(0x4020,4,5)]+(['dmb',(0x4058,4,slot),'dmb'] if enabled else [])
        for door in (0,slot,slot^0xffffffff):
            for note in (0,slot,slot^0xffffffff):
                pc,_=run(0x147b4,{0x14814,0x1486c},slot,door,note)
                assert pc==(0x1486c if not (door&slot) and (note&slot) else 0x14814)
    print('UFSDxe 8 submit and 36 first-poll branches OK (synthetic registers)')
