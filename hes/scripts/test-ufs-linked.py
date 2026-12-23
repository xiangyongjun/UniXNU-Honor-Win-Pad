"""Run the packed ARM64 MCQ queue and DMA range checks on synthetic jobs."""
from pathlib import Path
import re
import struct
import subprocess
import sys

from unicorn import Uc, UC_ARCH_ARM64, UC_MODE_ARM, UC_HOOK_CODE, UC_HOOK_MEM_UNMAPPED
from unicorn.arm64_const import (UC_ARM64_REG_SP, UC_ARM64_REG_LR, UC_ARM64_REG_PC,
                                UC_ARM64_REG_X0, UC_CPU_ARM64_MAX)

sys.path.insert(0, str(Path(__file__).resolve().parents[2]/'upstream/kits/XnuPrelink'))
from kc_image import Image

if not __debug__:
    raise SystemExit('requires assertions')
kernel = Path(sys.argv[1])
image = Image(kernel.read_bytes())
nm = subprocess.check_output(['xcrun','nm','-n',kernel],text=True)
mask = (1<<44)-1
syms = {name:int(a,16) for a,name in re.findall(r'(?m)^([0-9a-f]+) [SsTtDdBb] (\S+)$',nm)}
high = syms['_hesWideClient'] & ~mask

def addr(prefix):
    val, = [x for k,x in syms.items() if k.startswith(prefix)]
    assert val & ~mask == high
    return val & mask

queue = addr('__ZL12hesQueueRead')
wait = addr('__ZL11hesWaitSlot')
release = addr('_hesWideRelease')
direct = addr('__ZNK6hesufs8CanoeMcq11directReady')
pool = addr('__ZL10dispatchIO')
cpu = Uc(UC_ARCH_ARM64,UC_MODE_ARM)
cpu.ctl_set_cpu_model(UC_CPU_ARM64_MAX)

def load_page(uc,access,address,size,value,unused):
    page = address & ~4095
    assert page >= 0x100000000, hex(address)
    data = image.read(page|high,4096)
    uc.mem_map(page,4096)
    uc.mem_write(page,data)
    return True

cpu.hook_add(UC_HOOK_MEM_UNMAPPED, load_page)
start, stack, exit_pc = 0x2000000, 0x2010000, 0x200f000
cpu.mem_map(start,stack-start)
for page in range(pool & ~4095,pool+8192,4096):
    load_page(cpu,None,page,None,None,None)
mcq = start+0x100
base, extra = 0xbf580000, 0x110000000
cpu.mem_write(mcq, struct.pack('<I4xQ',10,extra))

# HES LP64 layout. Check the initial data in the actual image before use.
job_size = struct.calcsize('<5I4x3Q')
jobs = pool+8+16*232
fifo = jobs+64*job_size
head, size, gate, worker = fifo+256, fifo+260, fifo+272, fifo+280
assert job_size==48 and cpu.mem_read(pool,4)==struct.pack('<I',16)
assert all(cpu.mem_read(jobs+n*job_size+12,4)==struct.pack('<I',64) for n in range(64))
assert not any(cpu.mem_read(head,40))
cpu.mem_write(pool,struct.pack('<I',64))
cpu.mem_write(gate,struct.pack('<QQ',start+8,start+16))
calls=[]
locked=False
complete=None

def standin(uc,pc,size,name):
    global locked
    calls.append(name)
    arg=uc.reg_read(UC_ARM64_REG_X0)
    if name=='_lck_mtx_lock':
        assert arg==start+8 and not locked
        locked=True
    elif name=='_lck_mtx_unlock':
        assert arg==start+8 and locked
        locked=False
    elif name=='_thread_call_enter':
        assert arg==start+16 and locked
    elif name=='_IOLockSleep':
        assert locked and arg==start+8 and complete
        assert uc.reg_read(UC_ARM64_REG_X0+1)==complete
        uc.mem_write(complete+8,struct.pack('<I',3))
    uc.reg_write(UC_ARM64_REG_X0,0)
    uc.reg_write(UC_ARM64_REG_PC,uc.reg_read(UC_ARM64_REG_LR))

for k in ('_lck_mtx_lock','_lck_mtx_unlock','_thread_call_enter','_IOLockSleep'):
    pc = syms[k]&mask
    cpu.hook_add(UC_HOOK_CODE,standin,k,begin=pc,end=pc)

def call(fn,*args):
    cpu.reg_write(UC_ARM64_REG_SP,stack)
    cpu.reg_write(UC_ARM64_REG_LR,exit_pc)
    for n,x in enumerate(args):
        cpu.reg_write(UC_ARM64_REG_X0+n,x)
    cpu.emu_start(fn,exit_pc,count=5000)
    assert cpu.reg_read(UC_ARM64_REG_PC)==exit_pc and not locked
    assert cpu.reg_read(UC_ARM64_REG_SP)==stack
    return cpu.reg_read(UC_ARM64_REG_X0) & 0xffffffff

first=57510656
lo, hi=extra+0x8000, extra+0x8000+63*28*4096
for offset in (457,480,510):
    assert call(queue,first+offset,28,0,0,lo,0,hi)==64
assert call(queue,61049088-28,28,0,0,lo,0,hi)==64
assert call(queue,first,28,0,0,lo,0,hi)==63
assert calls.count('_thread_call_enter')==1
assert struct.unpack('<I',cpu.mem_read(size,4))==(1,)
assert struct.unpack('<I',cpu.mem_read(fifo,4))==(63,)
job=jobs+63*job_size
assert struct.unpack('<5I4x3Q',cpu.mem_read(job,job_size))==(first,28,1,64,28,lo,0,hi)
assert call(direct,mcq,job,base)==1
complete=job
assert call(wait,63,1)==1 and calls.count('_IOLockSleep')==1
assert call(wait,63,0)==0
call(release,63)
assert not any(cpu.mem_read(job+8,4))

# Test every possible page offset in all three root extents. Only full
# 56-page ranges within one verification group are valid as a direct pair.
for origin in (57510656,61049088,61761280):
    for offset in range(512):
        cpu.mem_write(job,struct.pack('<I',origin+offset))
        assert call(direct,mcq,job,base)==int(offset<=456)
cpu.mem_write(job,struct.pack('<I',first))
for a,b,ok in ((hi,lo,1),(lo,lo,0),(lo,lo+27*4096,0),(hi,hi-27*4096,0),
               (lo,hi+1,0),(extra,hi,0),(lo,extra,0),(lo,base-4096,0),
               (lo,(1<<36)-28*4096,1),(lo,(1<<36)-27*4096,0)):
    cpu.mem_write(job+24,struct.pack('<QQQ',a,0,b))
    assert call(direct,mcq,job,base)==ok
print('Linked ARM64 UFS: single tag, dual PRDs, one wait, release, 1536 offsets and DMA exclusions OK')
