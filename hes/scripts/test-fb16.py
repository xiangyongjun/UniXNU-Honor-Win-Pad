"""Emulate the linked 16 KiB bootstrap mapping including exhausted/collision paths."""
from pathlib import Path
import struct,sys
from unicorn import Uc,UC_ARCH_ARM64,UC_MODE_ARM
from unicorn.arm64_const import UC_ARM64_REG_X25,UC_ARM64_REG_X2,UC_ARM64_REG_PC

def check(b):
    seq=struct.pack('<III',0xd2800011+(0x40f<<5),0xf2a00011+(0xfd40<<5),0xf2e00011+(0x60<<5))
    assert b.count(seq)==1
    start=b.index(seq)-24*4
    end=b.index(seq)+11*4
    code=b[start:end]
    size=((struct.unpack_from('<I',code)[0]>>10)&4095)<<12
    assert size==0x20000,hex(size)
    root=0x20000
    second=root+0x8000
    slot=second+126*8
    last=root+size-16384
    block=0x600000fc000405
    for busy,l1,l2,ok in [(False,second+3,0,True),(False,second+3,block,True),
                           (False,second+3,block+0x2000000,False),(False,second+3,3,False),
                           (True,second+3,0,False),(False,0,0,False)]:
        u=Uc(UC_ARCH_ARM64,UC_MODE_ARM)
        u.mem_map(0x10000,4096)
        u.mem_map(root,size)
        u.mem_write(0x10000,code)
        u.mem_write(root,struct.pack('<Q',l1))
        u.mem_write(slot,struct.pack('<Q',l2))
        u.reg_write(UC_ARM64_REG_X25,root)
        u.reg_write(UC_ARM64_REG_X2,last if busy else root+0xc000)
        # Stop before executing the out-of-line exhaustion handler.
        import unicorn
        def bound(uc,address,length,arg):
            if address<0x10000 or address>=0x10000+len(code):uc.emu_stop()
        u.hook_add(unicorn.UC_HOOK_CODE,bound)
        u.mem_map(0xf000,4096)
        u.emu_start(0x10000,0x10000+len(code),count=13000)
        assert (u.reg_read(UC_ARM64_REG_PC)==0x10000+len(code))==ok
        assert int.from_bytes(u.mem_read(slot,8),'little')==(last+3 if ok else l2)
        assert int.from_bytes(u.mem_read(root,8),'little')==l1
        for i,val in enumerate(struct.unpack('<2048Q',u.mem_read(last,16384))):
            expected=0
            if ok and l2:expected=block+2+i*16384
            if ok and 1280<=i<1408:expected=0x600000fd40040f+(i-1280)*16384
            assert val==expected,(i,hex(val),hex(expected))
    print('16 KiB framebuffer mapping, split, collision and pool limits OK')
if __name__=='__main__':check(Path(sys.argv[1]).read_bytes())
