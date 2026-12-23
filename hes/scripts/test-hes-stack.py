"""Execute the HES stack initializer from the linked fileset and check its AMFI binding."""
import argparse, hashlib, json, re, subprocess, sys, tempfile
from pathlib import Path
from unicorn import Uc, UC_ARCH_ARM64, UC_MODE_ARM, UC_HOOK_CODE
from unicorn.arm64_const import UC_ARM64_REG_PC, UC_ARM64_REG_SP, UC_ARM64_REG_X0, UC_ARM64_REG_X1, UC_ARM64_REG_X2, UC_ARM64_REG_LR

if not __debug__: raise SystemExit('requires assertions')
root=Path(__file__).resolve().parents[2]
kit=root/'upstream/kits/XnuPrelink'
sys.path.insert(0,str(kit))
from kc_image import Image
from fileset_emit import decode

def run(work, legacy, previous=False):
    kernel=work/'kernel.macho'
    source=json.loads((kit/'fixtures/fileset-26C5035r-symbols.json').read_text())
    data=kernel.read_bytes()
    image=Image(data)
    if (work/'kernel.json').exists():
        report=json.loads((work/'kernel.json').read_text())
        assert report['inputs']['kernelcache_sha256']==source['inputs']['kernelcache_sha256']
        assert report['page_size']==4096
        assert report['candidate_sha256']==hashlib.sha256(data).hexdigest()
        slide=int(report['collection_slide'],16)
    else:
        # Older release images have no build directory. Derive the slide
        # from the matching stock fileset and cross-check its AMFI entry.
        stock=Image((root/'private/d12-work/mac17j').read_bytes())
        assert hashlib.sha256(stock.data).hexdigest()==source['inputs']['kernelcache_sha256']
        slide=image.base-stock.base
        amfi='com.apple.driver.AppleMobileFileIntegrity'
        assert image.entries[amfi][0]-stock.entries[amfi][0]==slide
    names=dict((name,int(addr,16)) for addr,name in re.findall(
        r'^([a-f0-9]+) [SsTt] _(\w+)$',subprocess.check_output(['xcrun','nm',kernel],text=True),re.M))
    entry,=[e for e in source['sites'] if e['native_symbol']=='_unixnu_kernel_stack_shift']
    site=(int(entry['site'],16)+slide)%(1<<64)
    target=image.base+decode(int.from_bytes(image.read(site,8),'little'))[0]
    assert target==names['unixnu_kernel_stack_shift'] and target!=names['PAGE_SHIFT_CONST']
    default=16384 if previous or legacy else 32768
    # The two SUB X3,X2,#imm,LSL #12 at the entry to CHECK_KERNEL_STACK
    # use generated assembler constants. A stale genassym cannot be caught
    # by exercising the allocation path alone.
    native=Image(data,image.entries['com.apple.kernel'][1])
    vector,=[p for p,aliases in native.symbols().items() if 'el1_sp0_synchronous_vector_long' in aliases]
    ops=[int.from_bytes(image.read(vector+i,4),'little') for i in range(0,240,4)]
    bounds=[((op>>10)&4095)<<12 for op in ops if op&0xffc003ff==0xd1400043]
    assert bounds==[default,16384],bounds
    # Execute the actual SUB, CMP and B.cond sequence for both bounds.
    # The two paths share Lvalid_stack and have distinct fall-throughs.
    check=Uc(UC_ARCH_ARM64,UC_MODE_ARM)
    code=0x10000
    check.mem_map(code,4096)
    check.mem_write(code,image.read(vector,512))
    targets=set()
    for index,size in zip([j for j,op in enumerate(ops) if op&0xffc003ff==0xd1400043],bounds):
        block=code+4*index
        assert ops[index+1]==0xeb02001f and ops[index+3]==0xeb03001f
        branch=ops[index+4]
        assert branch&0xff00001f==0x5400000c
        accepted=block+16+4*((branch>>5)&0x7ffff)
        assert block+20<accepted<code+512
        targets.add(accepted)
        sp_top=0xfffffff8c0890000
        for depth in [16,16384,size-16,size,size+16,*range(16400,20481,16)]:
            check.reg_write(UC_ARM64_REG_X0,sp_top-depth)
            check.reg_write(UC_ARM64_REG_X2,sp_top)
            check.emu_start(block,0,count=5)
            assert check.reg_read(UC_ARM64_REG_PC)==(accepted if depth<size else block+20)
    assert len(targets)==1
    print(f'Exception vector bounds checked, thread={default} interrupt={bounds[1]}')
    # Preserve PC relative addressing in an isolated, low-address VM.
    low=lambda address:address & 0xffffffff
    for page,pages in [(4096,None),(4096,5),(4096,8),(16384,None)]:
        if legacy and (pages or page!=4096): continue
        cpu=Uc(UC_ARCH_ARM64,UC_MODE_ARM)
        mapped=set()
        for name in ['stack_init','flsll','PE_parse_boot_argn','PAGE_SHIFT_CONST',
                     'unixnu_kernel_stack_shift','kernel_stack_size','stack_addr_mask','kernel_stack_mask']:
            address=names[name]
            for p in {address&~4095,(address+(512 if name=='stack_init' else 32))&~4095}:
                if p in mapped:continue
                cpu.mem_map(low(p),4096)
                cpu.mem_write(low(p),image.read(p,4096))
                mapped.add(p)
        cpu.mem_map(0x30000000,65536)
        cpu.reg_write(UC_ARM64_REG_SP,0x30008000)
        def read(name,n=8):
            return int.from_bytes(cpu.mem_read(low(names[name]),n),'little')
        cpu.mem_write(low(names['PAGE_SHIFT_CONST']),(page.bit_length()-1).to_bytes(4,'little'))
        finished=[]
        def step(uc,pc,size,ctx):
            if pc==low(names['PE_parse_boot_argn']):
                # Model the optional kernel_stack_pages boot argument.
                if pages:uc.mem_write(uc.reg_read(UC_ARM64_REG_X1),pages.to_bytes(4,'little'))
                uc.reg_write(UC_ARM64_REG_X0,int(bool(pages)))
                uc.reg_write(UC_ARM64_REG_PC,uc.reg_read(UC_ARM64_REG_LR))
            elif int.from_bytes(uc.mem_read(pc,4),'little')==0xd65f0fff:
                finished.append(pc)
                uc.emu_stop()
        cpu.hook_add(UC_HOOK_CODE,step)
        cpu.emu_start(low(names['stack_init']),0,count=200)
        assert finished and cpu.reg_read(UC_ARM64_REG_SP)==0x30008000
        size=read('kernel_stack_size')
        assert size==(pages*page if pages else default)
        mask=read('stack_addr_mask')
        shift=read('unixnu_kernel_stack_shift',4)
        assert mask+1==1<<shift and read('kernel_stack_mask')==((1<<64)-1)^mask
        assert read('PAGE_SHIFT_CONST',4)==page.bit_length()-1
        if page==4096:
            # XNU aligns after the first lower guard in vm_map_store.c.
            # stack_alloc_internal() skips two. Also test alignment at the reservation base.
            for offset in (page,2*page):
                wraps=sum((sp&mask)<128 for sp in range(offset+16,offset+size+1,16))
                assert wraps==(8 if legacy else 0),(offset,mask,wraps)
            assert shift==(14 if legacy else (size+3*page-1).bit_length())
            print(f'4K pages, stack {size}, alignment {mask+1}, AMFI shift {shift}, interior low-room samples {wraps}')
        else:
            assert (1<<shift)==default and mask==default-1
            print('16K page branch retains original alignment')
    if not legacy:
        assert b'AMFI-COPY proc=' in data and b'D58 CD ' in data
        print('Stack shift binding and AMFI USB context OK')

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('work',type=Path)
    parser.add_argument('--legacy',action='store_true')
    parser.add_argument('--previous',action='store_true',help='aligned 16 KiB HES kernel before the overflow fix')
    args=parser.parse_args()
    if args.work.is_dir():
        run(args.work,args.legacy,args.previous)
    else:
        import hes_lzma
        with tempfile.TemporaryDirectory() as td:
            t=Path(td)
            img=args.work.read_bytes()
            assert img.startswith(b'ANDROID!') and len(img)==0x2702000
            (t/'packed').write_bytes(img[0x102000:])
            hes_lzma.decode(t/'packed',t/'fat.img')
            with (t/'kernel.macho').open('xb') as f:
                subprocess.run(['mtype','-i',t/'fat.img','::EFI/UniXNU/Payloads/kernel.macho'],stdout=f,check=True)
            run(t,args.legacy,args.previous)
