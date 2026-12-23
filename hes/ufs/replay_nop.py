"""Run the pinned stock NOP builder up to its first controller access."""
from replay_stock import Uc, UC_ARCH_ARM64, UC_MODE_ARM, data, va, raw, off, pack, unpack_from
from unicorn import UC_HOOK_CODE
from unicorn.arm64_const import (UC_ARM64_REG_X0 as X0, UC_ARM64_REG_X1 as X1,
    UC_ARM64_REG_X2 as X2, UC_ARM64_REG_SP as SP, UC_ARM64_REG_LR as LR, UC_ARM64_REG_PC as PC)

def build(base,tag):
    u=Uc(UC_ARCH_ARM64,UC_MODE_ARM)
    u.mem_map(va,0x60000)
    u.mem_write(va,data[off:off+raw])
    u.mem_map(base,8192)
    ctx=0x40000
    u.mem_write(0x41000,pack('<Q',ctx))
    u.mem_write(ctx+16,pack('<QQQQ',base,base+4096,base,base+4096))
    u.mem_write(ctx+60,pack('<I',tag))
    u.reg_write(SP,0x50000)
    u.reg_write(X0,0x41000)
    def step(cpu,pc,length,arg):
        if pc==0xa57c:
            assert cpu.reg_read(X1)==0 and cpu.reg_read(X2)==200
            cpu.mem_write(cpu.reg_read(X0),bytes(200))
            cpu.reg_write(PC,cpu.reg_read(LR))
    u.hook_add(UC_HOOK_CODE,step)
    u.emu_start(0x1300c,0x14704,count=2000)
    assert u.reg_read(PC)==0x14704
    words=unpack_from('<8I',u.mem_read(base,32))
    request=bytes(u.mem_read(base+1024,32))
    return words,request

if __name__=='__main__':
    for base in (0xc2385000,0xbf510000,0x100001000):
        for tag in (0,1,255,256):
            w,q=build(base,tag)
            assert w==(0x21000000,0,15,0,(base+1024)&0xffffffff,base>>32,0x80008,0x100000),w
            assert q==bytes(3)+bytes([tag&255])+bytes(28),q.hex()
    print('12 stock NOP descriptors and requests OK')

def compare_d129():
    import subprocess, tempfile
    from pathlib import Path
    display=Path(__file__).resolve().parents[1]/'display'
    src=(display/'test-native129.cpp').read_text()
    marker='        ++sends;'
    assert src.count(marker)==1
    src='#include <cstdio>\n'+src.replace(marker,'''
        if(!error && !sends && !read(0x20)) {
            fwrite(buf,1,32,stdout);
            fwrite(q,1,32,stdout);
        }
    '''+marker)
    with tempfile.TemporaryDirectory() as tmp:
        exe=tmp+'/capture'
        subprocess.run(['clang++','-std=c++17','-fsanitize=address,undefined','-I',str(display),
                        '-x','c++','-','-o',exe],input=src.encode(),check=True)
        capture=subprocess.check_output([exe])
    assert len(capture)==64
    old=unpack_from('<8I',capture)
    stock,request=build(0xbf510000,0)
    assert request==capture[32:]
    diff=[i for i in range(8) if old[i]!=stock[i]]
    assert diff==[0,4,6,7],diff
    for i in diff: print('DW%d D129=%08x stock=%08x'%(i,old[i],stock[i]))

if __name__=='__main__':
    compare_d129()
