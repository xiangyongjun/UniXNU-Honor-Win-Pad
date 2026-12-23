"""Offline HALIOMMU domain configuration and isolated attach write fragment."""
from replay_stock import root, data, sha256, pack, unpack_from, Uc, UC_ARCH_ARM64, UC_MODE_ARM
from unicorn.arm64_const import (UC_ARM64_REG_X0 as X0, UC_ARM64_REG_X1 as X1,
    UC_ARM64_REG_X20 as X20, UC_ARM64_REG_X24 as X24, UC_ARM64_REG_X25 as X25,
    UC_ARM64_REG_LR as LR, UC_ARM64_REG_SP as SP, UC_ARM64_REG_PC as PC)

hal=(root/'private/boot-input/modules/9a00771f-36d4-4dd5-8916-c48ed9b16b86.efi').read_bytes()
assert sha256(hal).hexdigest()=='7ab497042556d22011854122908068911cf5fb98366af47997fa57f15cebba61'
assert hal[0xb068:0xb078]==data[0x24258:0x24268]
def trial(option,bank):
    u=Uc(UC_ARCH_ARM64,UC_MODE_ARM)
    u.mem_map(0x1000,0x40000)
    u.mem_write(0x1000,hal[0x1000:])
    def run(pc,end=0x10000):
        u.reg_write(LR,end)
        u.emu_start(pc,end,count=150)
        assert u.reg_read(PC)==end
    def read(addr,fmt='I'):
        return unpack_from('<'+fmt,u.mem_read(addr,8))[0]
    dom=0x11000
    u.reg_write(SP,0x18000)
    u.reg_write(X0,0x10800)
    run(read(0xb0c0,'Q'))
    table=read(0x10800,'Q')
    assert table==0xb0d0 and read(table+16,'Q')==0x1738
    u.reg_write(X0,dom)
    u.reg_write(X1,option)
    u.mem_write(dom+32,pack('<I',0xffffffff))
    run(read(table+64,'Q'))
    if option>1:
        assert u.reg_read(X0)==2 and read(dom+32)==0xffffffff
        return
    expected=(0xe0,0xa9f00e0)[option]
    assert u.reg_read(X0)==0 and read(dom+32)==expected
    # Synthetic geometry, not the live device. Skip client lookup and selection.
    base=0x20000
    u.mem_write(base+0x24,pack('<I',0x10000000))
    u.mem_write(0x12000,pack('<I',base))
    u.reg_write(X24,0x12000)
    u.reg_write(X25,bank)
    u.reg_write(X20,dom)
    run(0x1a9c,0x1ab0)
    assert read(base+0x4000+bank*4096)==expected

if __name__=='__main__':
    for option in (0,1,2,0xffffffff):
        for bank in (0,1,3):
            trial(option,bank)
    print('12 HALIOMMU config cases OK, 6 synthetic context writes')
