"""Exercise the linked XNU VM policy with the HES image's /defaults value."""
import argparse
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

from unicorn import Uc, UC_ARCH_ARM64, UC_MODE_ARM, UC_HOOK_CODE, UC_HOOK_MEM_UNMAPPED
from unicorn.arm64_const import UC_ARM64_REG_SP, UC_ARM64_REG_X0, UC_ARM64_REG_LR, UC_ARM64_REG_PC
import hes_lzma
sys.path.insert(0, str(Path(__file__).resolve().parents[2]/'upstream/kits/XnuPrelink'))
from kc_image import Image

def check(kernel, adt, legacy):
    image = Image(kernel.read_bytes())
    skip = {'_osenvironment_is_diagnostics', '_osenvironment_is_device_recovery',
            '_printf', '__os_log_internal'}
    required = skip | {'_vm_config_init', '_vm_config', '_vm_compressor_mode',
                       '___startup_TUNABLES_dt_name_vm_compressor_mode'}
    names = {}
    for line in subprocess.check_output(['xcrun','nm',kernel],text=True).splitlines():
        fields = line.split()
        if len(fields)==3 and fields[2] in required:
            names[fields[2]] = int(fields[0],16)
    assert names.keys()==required
    key = b'kern.vm_compressor'
    assert image.read(names['___startup_TUNABLES_dt_name_vm_compressor_mode'],len(key)+1)==key+b'\0'
    default, = struct.unpack('<I',image.read(names['_vm_compressor_mode'],4))
    assert default==4
    node = struct.pack('<32sI9s3x',b'name',9,b'defaults\0')
    assert adt.count(node)==1
    pos = adt.index(node)
    count, = struct.unpack_from('<I',adt,pos-8)
    props = {}
    for _ in range(count):
        k,n = struct.unpack_from('<32sI',adt,pos)
        pos += 36
        props[k.rstrip(b'\0')] = adt[pos:pos+n]
        pos += (n+3)&~3
    assert (key not in props) if legacy else props.get(key)==struct.pack('<I',2)
    mode = props.get(key,struct.pack('<I',default))

    # Apply the property as kernel_startup_tunable_dt_init would. Execute
    # vm_config_init in the normal environment with logging calls stubbed.
    mask = (1<<44)-1
    high = names['_vm_config'] & ~mask
    addr = {n:v & mask for n,v in names.items()}
    cpu = Uc(UC_ARCH_ARM64,UC_MODE_ARM)
    def load_page(uc,access,p,size,value,unused):
        page = p & ~4095
        full = high | page
        assert any(lo<=full<hi for lo,hi in image.mapped()), hex(full)
        uc.mem_map(page,4096)
        try:
            data = image.read(full,4096)
        except ValueError:
            assert any(s['va'] + s['filesize'] <= full < s['va'] + s['size'] for s in image.segments)
        else:
            uc.mem_write(page,data)
        return True
    cpu.hook_add(UC_HOOK_MEM_UNMAPPED,load_page)
    load_page(cpu,0,addr['_vm_compressor_mode'],4,0,None)
    cpu.mem_write(addr['_vm_compressor_mode'],mode)
    cpu.mem_map(0x30000000,65536)
    cpu.reg_write(UC_ARM64_REG_SP,0x30008000)
    skipped = {addr[n] for n in skip}
    finished = []
    def step(uc,pc,size,unused):
        if pc in skipped:
            uc.reg_write(UC_ARM64_REG_X0,0)
            uc.reg_write(UC_ARM64_REG_PC,uc.reg_read(UC_ARM64_REG_LR))
        elif bytes(uc.mem_read(pc,4))==bytes.fromhex('ff0f5fd6'):
            finished.append(pc)
            uc.emu_stop()
    cpu.hook_add(UC_HOOK_CODE,step)
    cpu.emu_start(addr['_vm_config_init'],0,count=256)
    assert finished and cpu.reg_read(UC_ARM64_REG_SP)==0x30008000
    config = struct.unpack('<6I',cpu.mem_read(addr['_vm_config'],24))
    assert config==(1,1,1,int(legacy),0,0), config
    print('Linked vm_config_init: mode=%d compressor_active=%d swap_active=%d freezer_swap=%d scavenger_swap=%d' %
          (int.from_bytes(mode,'little'),config[1],*config[3:]))

if __name__=='__main__':
    if not __debug__: raise SystemExit('requires assertions')
    parser=argparse.ArgumentParser()
    parser.add_argument('image',type=Path)
    parser.add_argument('--legacy',action='store_true')
    args=parser.parse_args()
    with tempfile.TemporaryDirectory() as td:
        t=Path(td)
        boot=args.image.read_bytes()
        assert boot.startswith(b'ANDROID!') and len(boot)==0x2702000
        (t/'packed').write_bytes(boot[0x102000:])
        fat=t/'fat.img'
        hes_lzma.decode(t/'packed',fat)
        def get(name):
            return subprocess.check_output(['mtype','-i',fat,'::EFI/UniXNU/'+name])
        kernel=t/'kernel.macho'
        kernel.write_bytes(get('Payloads/kernel.macho'))
        assert b'vm_compressor=' not in get('unixnu.toml')
        check(kernel,get('Payloads/kernel.macho.adt'),args.legacy)
