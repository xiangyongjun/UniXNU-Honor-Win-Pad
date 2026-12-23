"""Offline UFSDxe exit callback. Stop at the UIC service, never issue I/O."""
from replay_stock import Uc, UC_ARCH_ARM64, UC_MODE_ARM, UC_HOOK_CODE, data, root, pack, sha256
from unicorn.arm64_const import (UC_ARM64_REG_X0 as X0, UC_ARM64_REG_X1 as X1,
    UC_ARM64_REG_X2 as X2, UC_ARM64_REG_SP as SP, UC_ARM64_REG_LR as LR,
    UC_ARM64_REG_PC as PC)
import sys
from uuid import UUID

def image_check():
    sys.path.insert(0,str(root/'upstream/scripts'))
    from unixnu.boot_template import compressed_volume, fv_files
    img=(root/'private/hes-d129/hes-w00-d129-debug-v4.img').read_bytes()
    assert sha256(img).hexdigest()=='074e4968953e7d4bf5a5ac63e714eddae863777911b25dbeabb1a6c086bf62e7'
    fd=img[8192:0x102000]+b'\xff'*0x200000
    nested=compressed_volume(fd)[4]
    files=fv_files(fd)[2]+fv_files(nested,8)[2]
    assert b'D47 RUN' in nested
    assert all(g!='0d35cd8e-97ea-4f9a-96af-0f0d89f76567' for _,g,_ in files)
    assert data not in nested and data not in fd
    print('D129 verified,',len(files),'outer + nested FFS entries, no stock UFSDxe GUID or exact PE')

def trial(os_name,mode_error,link_flag,busy):
    u=Uc(UC_ARCH_ARM64,UC_MODE_ARM)
    u.mem_map(0x1000,0x60000)
    u.mem_write(0x1000,data[0x1000:])
    assert data[0x24028:0x24038]==UUID('27abf055-b1b8-4c26-8048-748f37baa2df').bytes_le
    u.mem_write(0x24430,bytes(8*0x270))
    u.mem_write(0x267a8,b'\0')
    u.mem_write(0x24430,pack('<Q',0x31000))
    u.mem_write(0x24440,pack('<Q',0x32000))
    u.mem_write(0x25a20,pack('<Q',0x31000))
    u.mem_write(0x31000,pack('<QII',0x33000,0xf0,0x105189ab))
    u.mem_write(0x33008,pack('<Q',0x40000))
    u.mem_write(0x334a9,bytes([link_flag]))
    u.mem_write(0x44058,pack('<I',busy))
    calls=[]
    def hook(cpu,pc,size,arg):
        a,b,c=map(cpu.reg_read,(X0,X1,X2))
        result=0
        if pc==0xd944:
            assert a==0x31000 and b==0 and c==1
            calls.append('sync')
        elif pc==0x76d4:
            assert cpu.mem_read(a,13)==b'OsTypeString\0'
            if os_name is None: result=1
            else: cpu.mem_write(b,os_name)
        elif pc==0xf36c:
            calls.append(('mode',b))
            result=mode_error
        elif pc==0x13168:
            calls.append(('uic',b))
            cpu.emu_stop()
            return
        elif pc not in (0x7bb8,0x12428): return
        cpu.reg_write(X0,result)
        cpu.reg_write(PC,cpu.reg_read(LR))
    u.hook_add(UC_HOOK_CODE,hook)
    u.reg_write(SP,0x58000)
    u.reg_write(LR,0x30000)
    u.emu_start(0x3c70,0x30000,count=3000)
    expected=['sync']
    if os_name!=b'WP':
        expected.append(('mode',3))
        if not mode_error and link_flag==1 and not busy: expected.append(('uic',0x17))
    assert calls==expected,(calls,expected)
    assert u.reg_read(PC)==(0x13168 if len(expected)==3 else 0x30000)

def h8_result(status,completed=True):
    # Start at the H8-enter UIC success branch. No real timer or W1C.
    u=Uc(UC_ARCH_ARM64,UC_MODE_ARM)
    u.mem_map(0x1000,0x60000)
    u.mem_write(0x1000,data[0x1000:])
    from unicorn.arm64_const import UC_ARM64_REG_X19
    u.reg_write(UC_ARM64_REG_X19,0x33000)
    u.mem_write(0x33008,pack('<Q',0x40000))
    u.mem_write(0x334a9,b'\x01')
    u.mem_write(0x44020,pack('<I',0x440 if completed else 0x400))
    u.mem_write(0x44030,pack('<I',status))
    u.mem_write(0x1bddc,bytes.fromhex('c0035fd6'))
    u.emu_start(0x140f8,0x14114,count=20)
    assert u.reg_read(PC)==0x14114
    for pc in (0x14094,0x14188):
        u.hook_add(UC_HOOK_CODE,lambda cpu,*args:cpu.emu_stop(),begin=pc,end=pc)
    u.emu_start(0x14114,0x30000,count=2000000)
    assert u.mem_read(0x334a9,1)==b'\0'
    if completed and (status&0x700)<=0x200:
        assert u.reg_read(PC)==0x14094
    else:
        assert u.reg_read(PC)==0x14188 and u.reg_read(X1)==(0x99 if completed else 0x98)

if __name__=='__main__':
    image_check()
    for i in range(8): h8_result((i<<8)|15)
    h8_result(0x10f,False)
    print('9 synthetic H8 completion checks OK')
    for name in (b'WP',b'AB',None):
        for flags in range(8):
            trial(name,flags&1,(flags>>1)&1,flags>>2)
    print('24 stock exit branch cases OK (synthetic services and flags)')
