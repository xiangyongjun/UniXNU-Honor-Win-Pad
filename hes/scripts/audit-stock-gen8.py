"""Read-only KGSL audit for the pinned HES-W00 .117 vendor build (pyelftools)."""
from collections import defaultdict
from hashlib import sha256
from pathlib import Path
import argparse,json,re,struct,subprocess
from elftools.elf.elffile import ELFFile

root=Path(__file__).resolve().parents[2]
private=root/'private'
stock=private/'hes-android/stock-117'
vendor=stock/'tree'
module=vendor/'vendor_dlkm/lib/modules/msm_kgsl.ko'
def check(ok,reason):
    if not ok: raise ValueError(reason)
def digest(p):
    return sha256(p.read_bytes()).hexdigest()
sha=digest(module)
check(sha==digest(private/'hes-android/msm_kgsl.ko')=='c65ee62894354a5a11bcff482ef27e7e71d8e65cd267cc460a90d20e6d6a9229','KGSL build changed')
f=module.open('rb')
e=ELFFile(f)
check(e['e_machine']=='EM_AARCH64' and e.little_endian and e['e_type']=='ET_REL','KGSL ELF')
bid=next(n['n_desc'] for n in e.get_section_by_name('.note.gnu.build-id').iter_notes() if n['n_type']=='NT_GNU_BUILD_ID')
check(any(row.split('\t')[1:4]==['msm_kgsl',str(module.relative_to(stock)),bid] for row in (stock/'active.tsv').read_text().splitlines()),'active KGSL Build ID')
sym=e.get_section_by_name('.symtab')
lookup={(s['st_shndx'],s['st_value']):s.name for s in sym.iter_symbols() if s.name and s['st_size']}
def symbol(name):
    s,=sym.get_symbol_by_name(name)
    return s
def data(name):
    s=symbol(name)
    i=s['st_value']
    return e.get_section(s['st_shndx']).data()[i:i+s['st_size']]
relocs=defaultdict(list)
for section in ('.rodata','.text'):
    for r in e.get_section_by_name('.rela'+section).iter_relocations():
        target=sym.get_symbol(r['r_info_sym'])
        addr=target['st_value']+r['r_addend']
        idx=target['st_shndx']
        if not target.name and isinstance(idx,int) and e.get_section(idx).name=='.rodata.str1.1':
            dest=e.get_section(idx).data()[addr:].split(b'\0')[0].decode(errors='replace')
        else:
            dest=target.name or lookup.get((idx,addr))
        if dest:relocs[section].append((r['r_offset'],dest))
def refs(name):
    s=symbol(name)
    start=s['st_value']
    return {o-start:dest for o,dest in relocs[e.get_section(s['st_shndx']).name] if start<=o<start+s['st_size']}
core='adreno_gpu_core_gen8_2_1'
links=refs(core)
check(links[0x18]=='qcom,adreno-gpu-gen8-2-1','GPU compatible')
dt='/soc/qcom,kgsl-3d0@3d00000'
def prop(key,fmt='u'):
    return subprocess.check_output(['fdtget','-t',fmt,private/'live.dtb',dt,key],text=True).strip()
check(links[0x18] in prop('compatible','s').split() and prop('qcom,chipid','x')=='44050a01','device tree')
check(links[0x28]=='adreno_gen8_hwsched_gpudev','GPU backend')
edges={}
for parent,children in [
    (links[0x28],['gen8_hwsched_probe','gen8_hwsched_hfi_probe','gen8_hwsched_reset_replay']),
    ('gen8_hwsched_probe',['adreno_hwsched_init','gen8_hwsched_ops']),
    ('gen8_hwsched_ops',['gen8_hwsched_submit_drawobj','gen8_hwsched_create_hw_fence']),
    ('gen8_hwsched_submit_drawobj',['adreno_gmu_context_queue_write','gmu_core_regwrite']),
    ('adreno_hwsched_process_mem_alloc',['kgsl_allocate_global','kgsl_alloc_map_gpu_global']),
    ('kgsl_alloc_map_gpu_global',['kgsl_allocate_user','kgsl_mmu_map_global']),
    ('kgsl_allocate_secure',['hyp_assign_table']),
    ('kgsl_free_secure_pages',['hyp_assign_table']),
    ('kgsl_iommu_bind',['qcom_iommu_set_secure_vmid']),
    ('kgsl_iommu_secure_pagetable',['secure_pt_ops']),
    ('secure_pt_ops',['kgsl_iommu_secure_map','kgsl_iommu_secure_unmap']),
    ('gen8_hwsched_boot_gpu',['gen8_cp_init_cmds','gen8_set_gmem_protect','gen8_patch_pwrup_reglist']),
    ('gen8_patch_pwrup_reglist',['gen8_2_0_ifpc_pwrup_reglist','gen8_2_0_pwrup_reglist','gen8_2_0_pwrup_extlist']),
    ('gen8_hwsched_gpu_boot',['gen8_start','gen8_hwsched_init_ucode_regs','gen8_hwsched_boot_gpu','gen8_hwcg_set'])]:
    targets=refs(parent)
    check(set(children)<=set(targets.values()),parent)
    edges[parent]={hex(o):n for o,n in targets.items() if n in children}
# .117 uses a local direct BL for kgsl_allocate_secure, without relocation.
alloc=symbol('kgsl_allocate_user')['st_value']
insn=struct.unpack_from('<I',data('kgsl_allocate_user'),0x11c)[0]
imm=insn & 0x3ffffff
if imm & 0x2000000: imm-=0x4000000
check(insn>>26==0x25 and alloc+0x11c+4*imm==symbol('kgsl_allocate_secure')['st_value'],
      'KGSL secure allocator call')
secure=vendor/'vendor_boot_a/lib/modules/secure_buffer.ko'
secure_hash=digest(secure)
check(secure_hash=='295d14a8cb7f6e918d7ed93df79317fb9cfe9032284fd7f42260486a9669303a',
      'secure_buffer build changed')
with secure.open('rb') as handle:
    table=ELFFile(handle).get_section_by_name('.symtab')
    check(table.get_symbol_by_name('hyp_assign_table')[0]['st_shndx']!='SHN_UNDEF' and
          table.get_symbol_by_name('qcom_scm_assign_mem_regions')[0]['st_shndx']=='SHN_UNDEF',
          'secure_buffer provider and SCM dependency')
firmware={}
for offset in range(0x60,0x80,8):
    filename=links[offset]
    check(re.fullmatch(r'gen80200_(aqe.fw|sqe.fw|gmu.bin|zap.mbn)',filename),filename)
    h=digest(vendor/'vendor/firmware'/filename)
    check(h==digest(private/'gpu/fw'/filename),filename)
    firmware[filename]=h
def u32(off):return struct.unpack_from('<I',data(core),off)[0]
check((u32(0),u32(0x40),u32(0x9c),u32(0xb8))==(0x80201,18<<20,0xcfffff,16),'core constants')
# Decode .117 MOVZ Wd,#imm immediately before each VMID handoff.
for name,call,target,moves in [
    ('kgsl_iommu_bind',0x7d4,'qcom_iommu_set_secure_vmid',[(0x7d0,1,10)]),
    ('kgsl_allocate_secure',0x180,'hyp_assign_table',[(0x150,8,6),(0x154,9,3),(0x160,8,10)]),
    ('kgsl_free_secure_pages',0x5c,'hyp_assign_table',[(0x28,8,7),(0x34,9,10),(0x3c,8,3)])]:
    check(refs(name).get(call)==target,name+' secure call')
    for off,reg,value in moves:
        check(struct.unpack_from('<I',data(name),off)[0]==(0x52800000 | value<<5 | reg),name+' VMID or permissions')
check(struct.unpack_from('<III',data('kgsl_iommu_secure_pagetable'),0x64)==
      (0x52be0008,0xd2c00029,0xa90a2688),'compat secure window')
csw_bytes=u32(0xb0)-u32(0x40)
check(csw_bytes==319*4096 and u32(0x20)&(1<<24),'secure context size and deferred allocation')
triples=list(struct.iter_unpack('<III',data(links[0xa8])))
check(len(triples)==50 and triples.pop()==(0,0,0),'noncontext terminator')
table_sha=sha256(data(links[0xa8])[:-12]).hexdigest()
focus={0xae03,0xae09,0xae0b,0x8f00}
restore={}
for name,fmt in [('gen8_2_0_ifpc_pwrup_reglist','<I'),('gen8_2_0_pwrup_reglist','<I'),
                 ('gen8_2_0_pwrup_extlist','<II'),('gen8_nc_overrides','<IIIII')]:
    entries=list(struct.iter_unpack(fmt,data(name)))
    restore[name]=dict(raw_entries=len(entries),related=[[hex(v) for v in row] for row in entries if row[0] in focus])
gbif=list(struct.iter_unpack('<II',data(links[0x90])))
ao=list(struct.iter_unpack('<II',data(links[0x80])))
gmu=(private/'gpu/src/IcelandGmu.h').read_text()
# Pinned .117 module. Decode the version register and TBZ bit separately
# from the staged source so that copying an older board's constants fails.
version_code=data('gen8_gmu_version_info')
lo,hi=struct.unpack_from('<II',version_code,0x44)
check(lo&0xffe0001f==0x52800015 and hi&0xffe0001f==0x72a00015,'GMU version address load')
core_word=((lo>>5)&0xffff)|(((hi>>5)&0xffff)<<16)
check(struct.unpack_from('<I',version_code,0x90)[0]==0x321e02a1 and
      refs('gen8_gmu_version_info')[0x9c]=='gmu_core_regread','HFI version +4 read')
hfi_word=core_word|4
tbz=struct.unpack_from('<I',data('gen8_hfi_irq_handler'),0x7c)[0]
check(tbz&0xff00001f==0x36000008,'GMU fault test')
cm3_bit=(tbz>>19)&31
check((core_word,hfi_word,cm3_bit)==(0x1d3f8,0x1d3fc,15),'HES GMU protocol')
def check_hfi():
    c=(private/'gpu/src/IcelandGmu.c').read_text()
    port=(private/'gpu/src/IcelandGpuPower.cpp').read_text()
    check(define('IGM_CM3_DTCM_START')+0xffc==hfi_word and
          'IGM_CM3_DTCM_START + 0xffc, &r->hfi_version' in c and
          'return gM5.gmu.hfi_version;' in port,'GMU core and HFI versions must be distinct')
    check(f'#define IGM_CM3_FAULT (1u << {cm3_bit})' in gmu and
          'intr & IGM_CM3_FAULT' in port,'HES CM3 interrupt bit')
def define(name):
    return int(re.search(r'^#define '+re.escape(name)+r' \(*(0x[\da-fA-F]+)',gmu,re.M)[1],16)
qsb=[(define('IGM_GBIF_QSB_SIDE(n)')+i,define('IGM_GBIF_QSB')) for i in range(4)]
check(gbif==qsb+[(define('IGM_GBIF_CX_CONFIG'),define('IGM_GBIF_CX')),
                 (define('IGM_MRC_GBIF_QOS_CTRL'),0x33)],'GBIF values')
check('gwr(io, IGM_MRC_GBIF_QOS_CTRL, 0x33)' in (private/'gpu/src/IcelandGmu.c').read_text(),'MRC QoS')
protect=list(struct.iter_unpack('<IIII',data(links[0xa0])))
check(len(protect)==55 and protect.pop()==(0,0,0,0),'protection terminator')
packed=[start|(min(end-start,8191)<<18)|(flag<<31) for reg,start,end,flag in protect]
check(prop('qcom,ubwc-mode')=='6' and prop('qcom,min-access-length')=='32','UBWC DT')
def const(section,offset):
    return struct.unpack_from('<I',e.get_section_by_name(section).data(),offset+3*4)[0]
# gen8_start 0x4e6ec..0x4e8a8 indexes tables with UBWC mode minus three.
v=[const('.rodata.cst16',o) for o in (16,32,48,96)]
cmp=v[0]<<4|v[0]<<3|v[1]|v[2]|v[3]|const('.rodata.str4.4',0)
check(cmp==0x28040,'RB_CMP_NC_MODE_CNTL')
def diff(path):
    text=path.read_text()
    values=[int(h,16) for h in re.findall('0x[0-9a-f]+',text.split('IcelandA840Protect[] = {')[1].split('};')[0])]
    check(values==packed,'CP protection mismatch')
    rows=[tuple(int(x,16) for x in row) for row in re.findall(r'\{(0x\w+), (0x\w+), (0x\w+)\}',text)]
    check(len(rows)==int(re.search(r'ICELAND_A840_NONCTXT_COUNT (\d+)',text)[1]),'table length')
    before={(r,p):v for r,v,p in rows}
    after={(r,p):v for r,v,p in triples}
    check(len(before)==len(rows) and len(after)==len(triples),'duplicate register')
    delta={f'{r:#06x} pipe_mask={p:#x}':[hex(d[r,p]) if (r,p) in d else None for d in (before,after)]
           for r,p in sorted(before.keys()|after.keys()) if before.get((r,p))!=after.get((r,p))}
    rb=int(re.search(r'#define A840_UBWC_RB_CMP_NC_MODE_CNTL (0x\w+)',text)[1],16)
    return dict(noncontext_count=len(rows),ordered_equal=rows==triples,local_vs_stock=delta,cmp=[hex(rb),hex(cmp)])
audit=dict(module=sha,build_id=bid,compatible=links[0x18],backend=links[0x28],relative_relocations=edges,
           secure_context=dict(bytes=csw_bytes,hlos=3,cp_pixel=10,grant=6,reclaim=7),
           secure_buffer=secure_hash,secure_allocator='kgsl_allocate_user+0x11c -> kgsl_allocate_secure',
           gmu_registers=dict(core=hex(core_word),hfi=hex(hfi_word),cm3_fault_bit=cm3_bit),
           firmware=firmware,gmem_bytes=u32(0x40),hbb=u32(0xb8),hang_cycles=hex(u32(0x9c)),
           tables={hex(o):links[o] for o in (0x80,0x90,0xa0,0xa8)},protect_equal=len(packed),
           restore_tables=restore,gbif_values_equal=len(gbif),stock_ao_hwcg={hex(k):hex(v) for k,v in ao},
           stock_entries=len(triples),stock_table_sha256=table_sha,iceland=diff(root/'iceland/package/adreno840/IcelandA840HwInit.h'),
           hes=diff(private/'gpu/src/IcelandA840HwInit.h'))
print(json.dumps(audit,indent=2))
f.close()
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--check',action='store_true',help='require HES table and RB_CMP to match the vendor module')
if parser.parse_args().check:
    check_hfi()
    check(audit['hes']['ordered_equal'] and audit['hes']['cmp'][0]==hex(cmp),'HES initialization differs from stock')
