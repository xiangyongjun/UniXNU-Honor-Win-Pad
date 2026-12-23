"""Run compiled panic routine with synthetic counter, IMEM and trapped SMC."""
from pathlib import Path
import subprocess, re, struct
from unicorn import Uc, UC_ARCH_ARM64, UC_MODE_ARM, UC_HOOK_CODE, UC_HOOK_MEM_WRITE
from unicorn.arm64_const import UC_ARM64_REG_PC, UC_ARM64_REG_X0

kernel, = Path('upstream/out/hes').glob('*/*/tree/build/xnu/ios-obj/*/mach*.unstripped.noctf')
asm = subprocess.check_output(['llvm-objdump','--disassemble-symbols=_hes_panic_fastboot',kernel],text=True)
rows = re.findall(r'^[a-f0-9]+:\s+([a-f0-9]{8})\s+([^\n]+)',asm,re.M)
code = b''.join(struct.pack('<I',int(word,16)) for word,_ in rows)
assert len(code) and sum('CNTVCT_EL0' in op for _,op in rows)==2
assert sum(op.startswith('smc') for _,op in rows)==1
import sys
pc=int(re.search(r'^([a-f0-9]+):',asm,re.M)[1],16)
if len(sys.argv)>1:
    sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'upstream/kits/XnuPrelink'))
    from kc_image import Image
    # The label's ADRP can itself fall inside the old 44:68 locator.
    # Locate the linked symbol, then compare every instruction, tolerating
    # only the immediate bits of a relocated page address.
    sym=subprocess.check_output(['xcrun','nm','-n',sys.argv[1]],text=True)
    addr,=re.findall(r'(?m)^([0-9a-f]+) [SsTt] _hes_panic_fastboot$',sym)
    assert not (int(addr,16)^pc)&4095
    final=Image(Path(sys.argv[1]).read_bytes()).read(int(addr,16),len(code))
    for n,(_,op) in enumerate(rows):
        delta=struct.unpack_from('<I',final,4*n)[0]^struct.unpack_from('<I',code,4*n)[0]
        assert not delta or (op.startswith('adrp') and not delta & 0x9f00001f)
    code=final
from unicorn.arm64_const import UC_ARM64_REG_SP

# Keep the linked page offset. Shadow global data with zeroes (display off).
base = 0x2000000 + (pc & 4095)
imem,=[(i,int(m[1])) for i,(_,op) in enumerate(rows)
       if (m:=re.match(r'ldp\s+x\d+, x\d+, \[x(\d+), #0x8\]',op))]
assert imem[1]<29
def run(freq, mapped):
    u = Uc(UC_ARCH_ARM64, UC_MODE_ARM)
    u.mem_map(0x1000000, 0x3000000)
    def shadow(uc, access, addr, size, value, data):
        uc.mem_map(addr & ~4095, 4096)
        return True
    from unicorn import UC_HOOK_MEM_READ_UNMAPPED
    u.hook_add(UC_HOOK_MEM_READ_UNMAPPED, shadow)
    u.mem_map(0x20000, 4096)
    u.mem_write(base, code)
    u.reg_write(UC_ARM64_REG_SP, 0x3fff000)
    ticks = [91] + [91 + freq*s + d for s in range(1,11) for d in (-1,0)]
    events = []
    def hook(uc, pc, size, data):
        op = rows[(pc-base)//4][1]
        if op.startswith('mrs'):
            reg = UC_ARM64_REG_X0 + int(re.search(r'x(\d+)', op)[1])
            uc.reg_write(reg, freq if 'CNTFRQ' in op else ticks.pop(0))
            uc.reg_write(UC_ARM64_REG_PC, pc+4)
        elif pc==base+4*imem[0] and mapped:
            uc.mem_write(uc.reg_read(UC_ARM64_REG_X0+imem[1])+8, struct.pack('<Q',0x2065c))
        elif op.startswith('smc'):
            events.append(tuple(uc.reg_read(UC_ARM64_REG_X0+i) for i in range(4)))
            uc.reg_write(UC_ARM64_REG_PC, pc+4)
        elif op.startswith('ret'):
            events.append('return')
            uc.emu_stop()
    def write(uc, access, addr, size, value, data):
        if 0x3ffef00 <= addr < 0x3fff000:
            return
        assert not ticks and (addr,size,value)==(0x2065c,4,0x77665500)
        events.append('marker')
    u.hook_add(UC_HOOK_CODE, hook)
    u.hook_add(UC_HOOK_MEM_WRITE, write)
    u.emu_start(base, base+len(code), count=5000)
    valid = 0 < freq <= 0xffffffff
    assert len(ticks) == (0 if valid else 21)
    expected = ['marker',(0x84000009,0,0,0)] if valid and mapped else []
    assert events == expected + ['return'], events

for frequency in (19200000,100000000,0,1<<32):
    run(frequency, True)
run(19200000, False)
print('D49 ARM64 countdown, IMEM, PSCI return and fallback OK')
