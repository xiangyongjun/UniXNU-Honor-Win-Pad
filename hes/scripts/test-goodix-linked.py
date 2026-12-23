"""Execute the shipping ARM64 Goodix decoder. Only SPI I/O and HID publication are mocked."""
from pathlib import Path
import re
import struct
import subprocess
import sys

from unicorn import Uc, UC_ARCH_ARM64, UC_MODE_ARM, UC_HOOK_CODE, UC_HOOK_MEM_UNMAPPED
from unicorn.arm64_const import (UC_ARM64_REG_SP, UC_ARM64_REG_LR, UC_ARM64_REG_PC,
                                 UC_ARM64_REG_X0, UC_CPU_ARM64_MAX)

if not __debug__:
    raise SystemExit('requires assertions')
sys.path.insert(0, str(Path(__file__).resolve().parents[2]/'upstream/kits/XnuPrelink'))
from kc_image import Image

kernel = Path(sys.argv[1])
image = Image(kernel.read_bytes())
nm = subprocess.check_output(['xcrun','nm',kernel], text=True)
symbols = {name:int(a,16) for a,name in re.findall(r'(?m)^([0-9a-f]+) [SsTtDdBb] (\S+)$',nm)}
mask = (1 << 44)-1
high = symbols['_hes_goodix_irq'] & ~mask
cpu = Uc(UC_ARCH_ARM64, UC_MODE_ARM)
cpu.ctl_set_cpu_model(UC_CPU_ARM64_MAX)


def fault(uc,access,p,size,value,unused):
    page = p & ~4095
    assert 0x100000000 <= page <= mask, (hex(p), hex(uc.reg_read(UC_ARM64_REG_PC)))
    uc.mem_map(page,4096)
    uc.mem_write(page,image.read(high|page,4096))
    return True


cpu.hook_add(UC_HOOK_MEM_UNMAPPED,fault)
panel,spi,stop,stack = 0x2000000,0x2009000,0x200a000,0x2020000
cpu.mem_map(panel,stack-panel)
published,requests = [],[]
x = UC_ARM64_REG_X0


def stub(uc,pc,size,name):
    args = [uc.reg_read(x+i) for i in range(5)]
    rc = 0
    if name=='_geni_spi_transfer':
        dev,tx,rx,n,keep = args
        assert dev==spi and keep==0 and 8<n<=8200
        addr,data,rc = requests.pop(0)
        command = b'\xf1'+struct.pack('>I',addr)+b'\xff'*(n-5)
        assert uc.mem_read(tx,n)==command and len(data)==n-8
        uc.mem_write(rx,b'\x55'*8+data)
    elif name=='_hes_touch_frame':
        ptr,n = args[:2]
        assert n<=10
        published.append(list(struct.iter_unpack('<III',uc.mem_read(ptr,n*12))))
        rc = 1
    else:
        assert name=='_hes_touch_cancel'
        published.append(None)
    uc.reg_write(x,rc&0xffffffff)
    uc.reg_write(UC_ARM64_REG_PC,uc.reg_read(UC_ARM64_REG_LR))


for name in ('_hes_touch_cancel','_hes_touch_frame','_geni_spi_transfer'):
    addr=symbols[name]&mask
    cpu.hook_add(UC_HOOK_CODE,stub,name,begin=addr,end=addr)


def invoke(name,*args):
    for i,v in enumerate((panel,*args)):
        cpu.reg_write(x+i,v)
    cpu.reg_write(UC_ARM64_REG_SP,stack)
    cpu.reg_write(UC_ARM64_REG_LR,stop)
    cpu.emu_start(symbols[name]&mask,stop,count=400000)
    assert cpu.reg_read(UC_ARM64_REG_PC)==stop and cpu.reg_read(UC_ARM64_REG_SP)==stack
    assert not requests
    return cpu.reg_read(x)&0xffffffff


def matrix(on):
    values = [3000]*(44*28)
    if on:
        for col in (16,17):
            values[col*44+21]+=900
    frame = bytearray(28)+struct.pack('<1232H',*values)
    n = len(frame)+4
    struct.pack_into('<HH',frame,3,n,n)
    frame[10] = 1
    struct.pack_into('<HHH',frame,14,sum(frame[:14]),n-20,10)
    return bytes(frame)+struct.pack('<I',sum(v for v, in struct.iter_unpack('<H',frame)))


def layout():
    return struct.unpack('<II',cpu.mem_read(panel+8,8))


# HES LP64 offsets. The actual command bytes and reported points must agree.
cpu.mem_write(spi+0x6c,struct.pack('<4I',8,9600000,0,0))
for variant,address,initial in ((0,0x1058c,4500),(2,0x10474,4096)):
    cpu.mem_write(panel,bytes(0x8000))
    cpu.mem_write(panel+0x7aac,struct.pack('<IB',500,1))
    assert invoke('__ZN3hes6Goodix9configureEP8geni_spi',spi)==1
    assert layout()==(0x1058c,4500)
    version=bytearray(range(26))
    version[6]=variant
    version=bytes(version)+struct.pack('<H',sum(version))
    for record,rc,result in ((bytes(28),0,3),(b'\xff'*28,0,4),(version[:-1]+b'\x80',0,5),
                             (version,-7,0),(version,0,2 if variant==2 else 1)):
        requests.append((0x10014,record,rc))
        assert invoke('__ZN3hes6Goodix8identifyEv')==result
        assert layout()==((address,initial) if result in (1,2) else (0x1058c,4500))
    quiet,contact=matrix(False),matrix(True)
    for blob,result in ((bytes(32),1),(quiet[:32],3)):
        requests.append((address,blob,0))
        assert invoke('__ZN3hes6Goodix5probeEv')==result
    assert layout()==(address,len(quiet))
    for frame in [quiet]*8+[contact,quiet]:
        requests.append((address,frame,0))
        assert invoke('_hes_goodix_irq')==1
    assert published==[[]]*8+[[(0,17*23040//28,43*36864//88)],[]],published
    for bad,reason in ((bytes(len(quiet)),1),(quiet[:-4]+bytes(4),7)):
        requested=layout()[1]
        requests.append((address,bad.ljust(requested,b'\0'),0))
        assert not invoke('_hes_goodix_irq') and published[-1] is None
        assert struct.unpack('<I',cpu.mem_read(panel+0x7ae0,4))==(reason,)
        assert layout()==(address,initial)
    published.clear()
print('Linked Goodix: two layouts, wire commands, version rejection, matrix warmup, contact and cancel OK')
