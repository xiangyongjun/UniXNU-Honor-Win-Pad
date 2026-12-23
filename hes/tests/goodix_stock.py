"""Replay HES type-6 detection, split SPI TX and THESCI1500 HAL parsing."""
import hashlib
import struct
from pathlib import Path

from unicorn import Uc, UC_ARCH_ARM64, UC_MODE_ARM, UC_HOOK_CODE
from unicorn.arm64_const import (UC_ARM64_REG_LR, UC_ARM64_REG_SP, UC_ARM64_REG_PC, UC_ARM64_REG_FP,
                                 UC_ARM64_REG_TPIDR_EL0, UC_ARM64_REG_X0)

stock = Path(__file__).resolve().parents[2] / 'private/hes-android/stock-117/tree'
hal = (stock/'vendor/lib64/libafehalTHESCI1500.so').read_bytes()
assert hashlib.sha256(hal).hexdigest() == 'cf8a33ff9d8874dd01766e6a9487cede864411c856ea10d35e5a0ec20079c04c'
csv = (stock/'odm/etc/firmware/ts/THESCI1500_caplimit_default.csv').read_text(encoding='utf-8-sig')
rows, cols = map(int, csv.splitlines()[3].split(',')[:2])
assert (rows,cols) == (44,28)


def module(name, digest, partition='vendor_dlkm'):
    data=(stock/partition/'lib/modules'/name).read_bytes()
    assert hashlib.sha256(data).hexdigest()==digest
    off,=struct.unpack_from('<Q',data,40)
    step,n,strings=struct.unpack_from('<HHH',data,58)
    sections=[struct.unpack_from('<IIQQQQ',data,off+i*step) for i in range(n)]
    base=sections[strings][4]
    return {data[base+key:data.index(b'\0',base+key)].decode(): data[start:start+size]
            for key,_,_,_,start,size in sections}


def replay_detect():
    ko=module('thp.ko','5684ab7a125ab11729e88b363b9d912bae9041aa492e709063e6a3601362b499')
    names=ko['.rodata.str1.1']
    rails=[names[index:names.index(b'\0',index)]
           for offset,_,index in struct.iter_unpack('<QQq',ko['.rela.rodata']) if offset in (0xb0,0xb8)]
    assert rails==[b'thp-iovdd',b'thp-vcc']
    u=Uc(UC_ARCH_ARM64,UC_MODE_ARM)
    u.mem_map(0x20000,0x50000)
    u.mem_write(0x20000,ko['.text'][0x20000:0x24000])
    dev,chip,state,gpio=0x40000,0x50000,0x60000,0x41000
    u.mem_write(dev+0x20,struct.pack('<Q',state))
    u.mem_write(dev+0x70,struct.pack('<QQ',gpio,chip))
    u.mem_write(gpio,struct.pack('<III',158,13,43))
    u.mem_write(state+0x2ab4,struct.pack('<I',6))
    u.mem_write(state+0x2d9c,struct.pack('<I',8192))
    x=UC_ARM64_REG_X0
    u.reg_write(x+19,dev)
    u.reg_write(x+21,state)
    u.reg_write(x+23,chip)
    trace=[]
    def stub(uc,pc,size,arg):
        if pc in (0x218c4,0x218d8,0x21a98):
            trace.append(('gpio',uc.reg_read(x),uc.reg_read(x+1)))
        elif pc in (0x21930,0x21984):
            assert uc.reg_read(x)==state and uc.reg_read(x+2)==1
            trace.append((rails[uc.reg_read(x+1)],uc.reg_read(x+3)))
            uc.reg_write(x,0)
        # gpio_to_desc is an identity mapping in this emulation.
        uc.reg_write(UC_ARM64_REG_PC,pc+4)
    for pc in (0x218bc,0x218c4,0x218d0,0x218d8,0x21930,0x21984,0x21a84,0x21a90,0x21a98):
        u.hook_add(UC_HOOK_CODE,stub,begin=pc,end=pc)
    u.emu_start(0x218b4,0x21a9c,count=100)
    assert trace==[('gpio',43,1),('gpio',13,0),(b'thp-iovdd',7),(b'thp-vcc',12),('gpio',13,1)],trace
    u.reg_write(x+20,chip+0x80)
    u.emu_start(0x21e00,0x21e60,count=25)
    assert [u.reg_read(x+i) for i in range(4)]==[dev,0x10014,chip+0x80,28]
    for variant in (0,1,2,3,255):
        for bad in (False,True):
            data=bytearray(range(26))
            data[6]=variant
            u.mem_write(chip+0x80,bytes(data)+struct.pack('<H',sum(data)^bad))
            u.emu_start(0x21e74,0x21f74,count=56)
            assert u.reg_read(UC_ARM64_REG_PC)==(0x21e3c if bad else 0x21f54)
            if bad:continue
            u.reg_write(x+8,state)
            u.emu_start(0x22450,0x22474 if variant==2 else 0x227b8,count=12)
            u.reg_write(x+8,state)
            u.reg_write(x+20,0x1058c)
            u.emu_start(0x2362c,0x236e0,count=40)
            layout=struct.unpack('<II',u.mem_read(chip+0x9c,8))
            assert layout==((0x10474,4096) if variant==2 else (0x1058c,8192)),layout
    for fill in (0,255):
        u.mem_write(chip+0x80,bytes([fill])*28)
        u.emu_start(0x21e74,0x21f74,count=56)
        assert u.reg_read(UC_ARM64_REG_PC)==0x21e3c
    print('Stock thp.ko: reset, rail indices/delays, version checksum, layout and bounds OK')


def replay_spi():
    # qcom,spi-geni binds spi-msm-geni, not the similarly named spi-geni-qcom.
    ko=module('spi-msm-geni.ko','e9daccd8293156afac9a4bfa14a766fcf4d3b7cad3edf9778703d25858d8464b')
    touch=module('thp.ko','5684ab7a125ab11729e88b363b9d912bae9041aa492e709063e6a3601362b499')
    u=Uc(UC_ARCH_ARM64,UC_MODE_ARM)
    u.mem_map(0x2000,0x80000)
    u.mem_write(0x2000,ko['.text'][0x2000:0x7000])
    for a,b in ((0x1d62c,0x1d83c),(0x2491c,0x24988)):
        u.mem_write(a,touch['.text'][a:b])
    x=UC_ARM64_REG_X0
    dev,buf,data,txn,ring,fp,spi=0x20000,0x30000,0x40000,0x50000,0x60000,0x78000,0x11000
    u.mem_write(dev+0xe8,struct.pack('<I',8))
    u.mem_write(dev+0x130,struct.pack('<Q',ring))
    u.mem_write(dev+0x214,struct.pack('<I',1))
    u.mem_write(dev+0x220,b'\x01')
    u.mem_write(spi+0x500,struct.pack('<Q',txn+0x70))
    # Deliberately use a non-terminal entry. The CS-change flag set in
    # thp.ko must prevent the controller from chaining another transfer.
    u.mem_write(txn+0x70,struct.pack('<Q',txn+0x170))
    u.mem_write(txn+0x38,struct.pack('<Q',0x40002000))
    u.mem_write(txn+0x40,struct.pack('<Q',0x40006000))
    u.mem_write(fp-0x28,struct.pack('<Q',txn))
    u.mem_write(fp-0x30,struct.pack('<Q',spi))
    u.reg_write(UC_ARM64_REG_FP,fp)
    u.reg_write(UC_ARM64_REG_SP,fp-0x200)
    def stub(uc,pc,size,arg):
        if pc==0x6540:
            dst,src,n=(uc.reg_read(x+i) for i in range(3))
            uc.mem_write(dst,bytes(uc.mem_read(src,n)))
        uc.reg_write(UC_ARM64_REG_PC,pc+4)
    for pc in (0x6540,0x659c):
        u.hook_add(UC_HOOK_CODE,stub,begin=pc,end=pc)
    board,state,chip=0x53000,0x54000,0x59000
    u.mem_write(board+0x20,struct.pack('<Q',state))
    u.mem_write(board+0x78,struct.pack('<Q',chip))
    u.mem_write(state+0x2ab4,struct.pack('<I',6))
    # Mode 0, no extra controller_data delays, 8-bit words, 19.2 MHz / 2.
    for i,v in ((20,spi),(24,dev)):
        u.reg_write(x+i,v)
    u.emu_start(0x29fc,0x2e74,count=20)
    for i,v in ((20,0),(21,ring+0x20),(22,2),(25,8),(27,0),(28,0)):
        u.reg_write(x+i,v)
    u.emu_start(0x2f50,0x2fa8,count=32)
    assert struct.unpack('<4I',u.mem_read(ring+0x20,16))==(0x03000004,0,2,0x220001)
    for n in (*range(32,48),4104,4508,8200):
        address={36:0x10014,4104:0x10474}.get(n,0x1058c)
        if n!=36:
            u.mem_write(chip+0x9c,struct.pack('<I',address))
            for i,v in enumerate((board,data+0x4000,n-8)):
                u.reg_write(x+i,v)
            u.emu_start(0x1d62c,0x1d838,count=48)
            assert [u.reg_read(x+i) for i in range(4)]==[board,address,data+0x4000,n-8]
        u.mem_write(txn+0x48,bytes(2))
        u.mem_write(data,bytes(i&255 for i in range(n)))
        u.reg_write(UC_ARM64_REG_SP,txn-0x90)
        u.mem_write(txn-0x90+0x14,struct.pack('<I',n-8))
        for i,v in ((22,data+0x4000),(23,data),(24,address),(26,state)):
            u.reg_write(x+i,v)
        u.emu_start(0x2491c,0x24988,count=40)
        payload=bytes(u.mem_read(data,n))
        assert payload[:8]==b'\xf1'+struct.pack('>I',address)+b'\xff'*3
        assert struct.unpack('<QQI',u.mem_read(txn,20))==(data,data+0x4000,n)
        assert u.mem_read(txn+0x48,2)==b'\x04\x00'
        u.reg_write(UC_ARM64_REG_FP,fp)
        u.reg_write(UC_ARM64_REG_SP,fp-0x200)
        u.mem_write(ring+0x30,bytes(64))
        for i,v in ((13,0),(14,0),(21,ring),(22,txn),(24,dev),(25,buf),(26,txn+0x70),(28,spi)):
            u.reg_write(x+i,v)
        u.emu_start(0x3080,0x3524,count=180)
        assert struct.unpack('<4I',u.mem_read(ring+0x30,16))==(3,0,n,0x200801)
        # Stock requests the TX completion. HES also sets IEOT on RX
        # in order to wait for both completions when polling.
        u.mem_write(fp-0x40,struct.pack('<I',3))
        u.emu_start(0x3678,0x36dc,count=40)
        assert struct.unpack('<4I',u.mem_read(ring+0x70,16))==(0x40006000,0,n,0x100000)
        u.reg_write(x+25,buf)  # scatterlist after RX submission
        u.emu_start(0x381c,0x3b20,count=550)
        assert u.reg_read(UC_ARM64_REG_PC)==0x3b20
        body=n&~15
        expected=struct.pack('<4I',0x40002000,0,body,0x100001 if body<n else 0x100200)
        for i in range(body,n,8):
            expected+=struct.pack('<8sII',payload[i:i+8],min(n-i,8),0x110001 if i+8<n else 0x110200)
        assert u.mem_read(ring+0x40,48)==expected.ljust(48,b'\0'),n
    print('Stock thp.ko to spi-msm-geni.ko: CS, CONFIG0, duplex GO, RX, TX and all 16 tail sizes OK')


def replay_events():
    # Feed *synthetic* completion records to the actual stock event consumer.
    # This exercises the ABI, not which length a particular controller emits.
    ko=module('msm_gpi.ko','a5c12b75d383684f1cf0712faa9f65d41ed4444bc942c98815e53c76d367bf16',
              'vendor_boot_a')
    u=Uc(UC_ARCH_ARM64,UC_MODE_ARM)
    u.mem_map(0x8000,0x20000)
    u.mem_write(0x8000,ko['.text'][0x8000:0x9800])
    x=UC_ARM64_REG_X0
    channels,dev,desc,ring,entry,cb=0x10000,0x11000,0x12200,0x13000,0x14000,0x15000
    dma,mapped=0x40000000,0x18000
    for pc in (0x867c,0x8690,0x8838,0x884c):
        u.hook_add(UC_HOOK_CODE,lambda cpu,pc,*_: cpu.reg_write(UC_ARM64_REG_PC,pc+4),
                   begin=pc,end=pc)
    u.reg_write(UC_ARM64_REG_SP,0x22000)
    for slot in (0,3,15):
        for channel in (0,1):
            context=channels+channel*0x188
            for address,value in ((context+0x118,dev),(context+0x160,ring),(context+0xc8,desc),
                                  (desc-0x70,0x1a000),(desc-0x60,cb),(ring+0x10,dma),(ring+0x20,mapped)):
                u.mem_write(address,struct.pack('<Q',value))
            u.mem_write(context+0x124,struct.pack('<I',3))
            u.mem_write(ring+0x38,struct.pack('<II',256,16))
            for kind,n in ((0x22,4508),(0x22,4),(0x30,4)):
                # 0x30 contains inline data and a TRE index in bytes 9..10.
                # A TX immediate *descriptor* is not this event format.
                pointer=dma+16*slot if kind==0x22 else 0x04030201
                length=n if kind==0x22 else n|(slot<<8)
                record=struct.pack('<QI HBB',pointer,length|(2<<24),0,kind,channel)
                u.mem_write(entry,record)
                u.mem_write(cb,bytes(48))
                u.mem_write(ring+0x30,bytes(8))
                u.reg_write(x+22,channels)
                u.reg_write(x+28,entry)
                u.emu_start(0x84fc,0x8d0c,count=128)
                assert u.reg_read(UC_ARM64_REG_PC)==0x8d0c
                assert struct.unpack('<Q',u.mem_read(ring+0x30,8))==(mapped+((slot+1)%16)*16,)
                assert struct.unpack('<III',u.mem_read(cb,12))==(n,2,0)
                if kind==0x22:
                    assert struct.unpack('<I',u.mem_read(cb+0x28,4))==(kind,)
                else:
                    assert u.mem_read(cb+12,16)==record
    print('Stock msm_gpi.ko: transfer vs inline event format, byte count, both channels and wrap OK')


replay_detect()
replay_spi()
replay_events()


def replay(kinds, width, stride):
    # Model fw_info from the caplimit geometry in both possible axis orders.
    # The parser is invoked directly. No module constructors or hardware calls.
    u = Uc(UC_ARCH_ARM64, UC_MODE_ARM)
    base = 0x1000000
    u.mem_map(base, 0xb0000)
    phoff, = struct.unpack_from('<Q',hal,32)
    step,num = struct.unpack_from('<HH',hal,54)
    for i in range(num):
        p,_,off,va,_,sz,mem = struct.unpack_from('<IIQQQQQ',hal,phoff+i*step)
        if p==1:
            assert va+mem<=0xb0000 and sz<=mem
            u.mem_write(base+va,hal[off:off+sz])
    # The GOT entries are fw_info, g_frame_len, checksum_cmp,
    # gdix_is_hpp3_0_stylus_enabled, and bionic __memcpy_chk.
    for slot,addr in ((0x2e200,0xa3216),(0x2e238,0x8ea10),(0x2e688,0x19cf4),
                      (0x2e788,0x1f530),(0x2e6e0,0xaf000)):
        u.mem_write(base+slot,struct.pack('<Q',base+addr))
    u.mem_write(base+0xa3216+0x1c,bytes((width,stride)))
    u.mem_write(base+0xa3216+0x31,b'\1')
    u.mem_write(base+0xaf000,struct.pack('<I',0xd65f03c0))  # ret
    ctx=0x2000000
    u.mem_map(ctx,0x10000)
    data, result = ctx+0x1000, ctx+0x4000
    u.mem_write(ctx,struct.pack('<Q',data))
    u.reg_write(UC_ARM64_REG_TPIDR_EL0,ctx+0x5000)
    u.reg_write(UC_ARM64_REG_SP,ctx+0xf000)
    stop=ctx+0x6000
    u.reg_write(UC_ARM64_REG_LR,stop)
    u.reg_write(UC_ARM64_REG_X0,ctx)
    u.reg_write(UC_ARM64_REG_X0+1,result)
    n=width*stride
    frame=bytearray(16)
    frame[10]=len(kinds)
    matrices=[]
    for kind in kinds:
        samples=[kind*2000+i for i in range(n)]
        matrices.append(samples)
        frame+=struct.pack('<HH8x',12+2*n,kind)+struct.pack(f'<{n}H',*samples)
    struct.pack_into('<HH',frame,3,len(frame)+4,4500)
    struct.pack_into('<H',frame,14,sum(frame[:14]))
    frame+=struct.pack('<I',sum(v for v, in struct.iter_unpack('<H',frame)))
    assert len(frame)<=8192
    u.mem_write(data,bytes(frame))
    copies=[]

    def copy(uc,pc,size,arg):
        dst,src,length,cap=(uc.reg_read(UC_ARM64_REG_X0+i) for i in range(4))
        assert dst==base+0x9c046 and length==2*n and length<=cap
        assert src==base+0x9a074 or data<=src<=data+len(frame)-length
        uc.mem_write(dst,bytes(uc.mem_read(src,length)))
        copies.append(src)

    u.hook_add(UC_HOOK_CODE,copy,begin=base+0xaf000,end=base+0xaf000)
    u.emu_start(base+0x203a4,stop,count=200000)
    assert u.reg_read(UC_ARM64_REG_PC)==stop and u.reg_read(UC_ARM64_REG_X0)==1
    assert struct.unpack('<I',u.mem_read(base+0x8ea10,4))==(4500,)
    assert len(copies)==2*len(kinds)
    out, = struct.unpack('<Q',u.mem_read(result+0x18,8))
    assert out==base+0x9c046
    actual=struct.unpack(f'<{n}H',u.mem_read(out,n*2))
    assert actual==tuple(matrices[-1][x*stride+y] for y in range(stride) for x in range(width))


for dimensions in ((cols,rows),(rows,cols)):
    for ids in ((10,),(11,),(10,11),(11,10)):
        replay(ids,*dimensions)
print('Stock THESCI1500 ARM64 parser: both matrix orders, last block, transpose and next length OK')
