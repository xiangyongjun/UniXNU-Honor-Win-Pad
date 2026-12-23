"""Prepare a disposable HES source overlay from pinned upstream sources and live DTB."""
from pathlib import Path
from hes_ring import adapt_ring
import subprocess as sp
import hashlib, json, re, shutil, os, struct
root=Path(__file__).resolve().parents[2]
os.chdir(root)
out=Path('private/gpu')
stage=out/'src'
stage.mkdir(exist_ok=True)
ref=Path('iceland/package/adreno840')
render=os.getenv('HES_HWSCHED_RENDER')=='1'
def check(c,msg):
    if not c: raise ValueError(msg)
def cells(node,*props):
    return list(map(int,sp.check_output(['fdtget','-tu','private/live.dtb',*[s for p in props for s in (node,p)]],text=True).split()))
def expect(path,key,vals):
    check(cells(path,key)==vals,path+' '+key)
def git(path,commit):
    check(sp.check_output(['git','-C',path,'rev-parse','HEAD'],text=True).strip()==commit,path+' revision')
git('iceland','ed9dc17c91cfc994d755c8bc76c2de70aed3c20d')
git('xnu','ac9718fb1af618d5ce8678d0dc6e8a58f252216f')
git('upstream','484b8a6c688ff05271750ee98a81ebfb4a422453')
# These two submodules changed together. Reject partially synced trees.
for driver in ('drivers/GopFramebuffer','drivers/NativeMetal'):
    pinned=sp.check_output(['git','-C','upstream','rev-parse','HEAD:'+driver],text=True).strip()
    git('upstream/'+driver,pinned)
check(sp.check_output(['fdtget','private/live.dtb','/rootparam','qcom,product_name'],text=True).strip()=='HES-W00','model')
gpu='/soc/qcom,kgsl-3d0@3d00000'
gmu='/soc/qcom,gmu@3d37000'
smmu='/soc/kgsl-smmu@3da0000'
zap='/reserved-memory/gpu_microcode_region@9959a000'
expect(zap,'reg',[0,0x9959a000,0,8192])
expect(gpu+'/zap-shader','memory-region',cells(zap,'phandle'))
expect('/reserved-memory/aop_cmd_db_region@81c60000','reg',[0,0x81c60000,0,0x20000])
expect('/soc/clock-controller@3d90000','reg',[0,0x3d90000,0,0x9800])
expect('/soc/clock-controller@3d68024','reg',[0,0x3d68024,0,8])
expect('/soc/clock-controller@100000','reg',[0,0x100000,0,0x1f4200])
expect(gpu,'interrupts',[0,300,4,0,80,4])
expect(gpu,'qcom,ubwc-mode',[6])
expect(gpu,'qcom,min-access-length',[32])
for sid,ctx in enumerate(('gfx3d_user','gfx3d_lpac','gfx3d_secure')):
    expect('/soc/qcom,kgsl-iommu@3da0000/'+ctx,'iommus',cells(smmu,'phandle')+[sid,0])
expect(gmu,'iommus',cells(smmu,'phandle')+[5,0])
check(cells(gpu,'reg')[:16]==[0,0x3d00000,0,0x40000,0,0x3d50000,0,0x10000,0,0x3d61000,0,0x3000,0,0x3d9e000,0,0x2000],'KGSL registers')
g=cells(gmu,'qcom,gmu-freq-table')
check({(475000000,56),(700000000,128)}<=set(zip(g[::2],g[1::2])),'GMU levels')
freq=list(map(int,(out/'frequencies').read_text().split()))
default=int((out/'default').read_text())
bw=cells(gpu,'qcom,bus-table-ddr')
check(len(bw)==12 and len(freq)==18 and 0<=default<len(freq),'table sizes')
bins=gpu+'/qcom,gpu-pwrlevel-bins'
def children(p): return sp.check_output(['fdtget','-l','private/live.dtb',p],text=True).split()
matches=[]
for b in children(bins):
    path=bins+'/'+b
    if cells(path,'qcom,initial-pwrlevel')!=[default]: continue
    rows=sorted(cells(path+'/'+n,'reg','qcom,gpu-freq','qcom,level','qcom,bus-freq') for n in children(path))
    if [r[1] for r in rows]==freq and [r[0] for r in rows]==list(range(18)): matches.append((b,rows))
check(len(matches)==1,'ambiguous power bin')
name,rows=matches[0]
levels=[(0,0,0)]+[(hz//1000,v,b) for _,hz,v,b in reversed(rows)]
check(all(0<b<len(bw) and 0<v<65536 for _,v,b in levels[1:]),'invalid power votes')
initial=len(rows)-default
profile=dict(bin=name,initial_index=initial,levels_khz_arc_bw=levels,ddr_kbps=bw)
Path('hes/gpu/hes-profile.json').write_text(json.dumps(profile,indent=2)+'\n')
for p in ref.glob('*'):
    if p.suffix in ('.h','.cpp','.c'): shutil.copyfile(p,stage/p.name)
if render:
    check(os.getenv('HES_HWSCHED_PROBE')=='1' and os.getenv('HES_HWSCHED_BURST')!='1',
          'render requires single HWSCHED probe')
    p=stage/'NativeAdrenoGpuContext.cpp'
    s=p.read_text()
    key='if(a!=kernel_asid_ &&'
    check(s.count(key)==1,'process ASID allocation')
    # The CSW domain owns 0x100 + bank.
    s=s.replace(key,'if((a<0x100 || a>=0x200) && a!=kernel_asid_ &&')
    # Only the process handle array grows. Existing rollback and destroyVm
    # loops unmap every live handle before releasing the process ASID.
    h=stage/'NativeAdrenoGpuContext.h'
    header=h.read_text()
    handles='uint64_t handles_[GpuBufferCount]{};'
    check(header.count(handles)==2 and header.index(handles)<header.index('class NativeAdrenoGpuContext final'),
          'per-process handles')
    h.write_text(header.replace(handles,'uint64_t handles_[GpuBufferCount+32]{};',1))
    anchor='    if(status) {\n        native_adreno_table_switches[6]=uint32_t(status);'
    check(s.count(anchor)==1 and s.count('for(auto &h:p->handles_)')==2,'VM mapping cleanup')
    s=s.replace(anchor,'''    if(!status) {
        native_adreno_table_switches[7]=0x40;
        if(!hesGmuMapGlobals(&p->vm_,&p->handles_[GpuBufferCount]))status=kIOReturnIOError;
    }
'''+anchor)
    p.write_text(s.replace('extern "C" volatile uint32_t native_adreno_table_switches[8];',
        'extern "C" bool hesGmuMapGlobals(NativeAdrenoVm *,uint64_t *);\nextern "C" volatile uint32_t native_adreno_table_switches[8];'))
# Honor msm_kgsl gen8_start, UBWC 6 with 32-byte minimum access.
# RB_CMP has no HBB bits here. Bits 2/1 select legacy RGB565/AMSBC.
p=stage/'IcelandA840HwInit.h'
s=p.read_text()
cmp_mode='#define A840_UBWC_RB_CMP_NC_MODE_CNTL 0x00028046'
check(s.count(cmp_mode)==1,'Gen8 UBWC mode anchor')
s=s.replace(cmp_mode,'#define A840_UBWC_RB_CMP_NC_MODE_CNTL 0x00028040')
# HES-W00 11.0.0.117 msm_kgsl.ko, gen8_2_0_nonctxt_regs, excluding
# the terminator. An omitted register must not be written as zero.
for before,after in (
    ('{0x0ae03, 0x05000000, 0x01}', '{0x0ae03, 0x04000000, 0x01}'),
    ('{0x0ae09, 0x00c21800, 0x01}', '{0x0ae09, 0x00c20800, 0x01}'),
    ('    {0x0ae0b, 0x00000002, 0x01},   /* A8XX_SP_CHICKEN_BITS_4 */\n',''),
    ('#define ICELAND_A840_NONCTXT_COUNT 50','#define ICELAND_A840_NONCTXT_COUNT 49')):
    check(s.count(before)==1,'HES noncontext anchor: '+before)
    s=s.replace(before,after)
table=s.split('IcelandA840Nonctxt[][3] = {',1)[1].split('};',1)[0]
triples=re.findall(r'\{(0x\w+), (0x\w+), (0x\w+)\}',table)
packed=b''.join(struct.pack('<III',*(int(n,16) for n in row)) for row in triples)
check(len(triples)==table.count('{')==49 and hashlib.sha256(packed).hexdigest()==
      'bca4dac5a8177b988d42f9ae6e2232369fd1dfcb740e9aa07dc8ebca31cc1a01',
      'HES .117 GPU noncontext table mismatch')
p.write_text(s)
p=stage/'NativeAdrenoRing.cpp'
p.write_text(adapt_ring(p.read_text(),render=render))
p=stage/'IcelandHfi.c'
s=p.read_text()
s=s[:s.index('= {',s.index('ihf_gpu_levels'))]+'= {\n'+''.join('    {%d, %#x, %d},\n'%r for r in levels)+'};\n'+s[s.index('const struct ihf_level ihf_gmu_levels'):]
s=re.sub(r'ihf_bw_kbps\[IHF_BWS\] = .*?};','ihf_bw_kbps[IHF_BWS] = {'+', '.join(map(str,bw))+'};',s,flags=re.S)
# No truncated HFI messages or DCVS indices outside firmware's advertised levels.
s=s[:s.index("    if (e == -2 &&")]+s[s.index("    if (e) return t->status = e == -2"):]
p.write_text(s)
def replace(a,b):
    global s
    check(s.count(a)==1,a)
    s=s.replace(a,b)
# HES .117 gen8_hfi_irq_handler +0x7c checks bit 15 of GMU2HOST_INTR_INFO.
# Bit 23 of the distinct GMUAO_GPU_CX_BUSY_STATUS is the idle check.
p=stage/'IcelandGmu.h'
s=p.read_text()
replace('#define IGM_CM3_FAULT (1u << 23)', '''#define IGM_CM3_FAULT (1u << 15)
#define IGM_GENERAL_11 0x1f9cb
#define IGM_CX_BUSY_STATUS 0x23b0c''')
replace('    void *hfi_cookie;', '    void *hfi_cookie;\n    uint32_t vrb_iova;')
replace('uint32_t version, mask, ready;', 'uint32_t version, hfi_version, mask, ready;')
p.write_text(s)
p=stage/'IcelandGmu.c'
s=p.read_text()
replace('    r->phase = 5;', '''    r->phase = 5;
    if (c->vrb_iova && (c->vrb_iova != 0x61002000u ||
        gwr(io, IGM_GENERAL_11, c->vrb_iova))) return fail(io, r, IGM_IO);''')
replace('    r->mask = r->version', '''    if (grd(io, IGM_CM3_DTCM_START + 0xffc, &r->hfi_version)) return fail(io, r, IGM_IO);
    if (c->vrb_iova && (!r->hfi_version || r->hfi_version == 0xffffffffu)) return fail(io, r, IGM_READBACK);
    r->mask = r->version''')
p.write_text(s)
p=stage/'IcelandGpuPower.cpp'
s=p.read_text()
replace('hfiInit, nullptr};','hfiInit, nullptr, probe ? HesSched::vrbVA : 0u};')
replace('void opd2513_log_putc(char c);','')
# Stage a private getter for the live GMU address space. Map only before CM3 starts.
gctx=Path('upstream/drivers/Adreno740/NativeAdrenoGmuContext.cpp').read_text()
check(gctx.count('static NativeAdrenoGmuContext *board_context;')==1,'GMU board context')
(stage/'NativeAdrenoGmuContext.cpp').write_text(gctx+'''
extern "C" NativeAdrenoVm *hesGmuVm() {
    return board_context && board_context->ready() ? &board_context->vm() : nullptr;
}
''')
replace('#include "IcelandA840HwInit.h"', '''#include "IcelandA840HwInit.h"
#include "hwsched.h"''')
shutil.copyfile('hes/gpu/hwsched.h',stage/'hwsched.h')
if render:
    shutil.copyfile('hes/gpu/hwsched_globals.h',stage/'hwsched_globals.h')
    shutil.copyfile('hes/gpu/hwsched_render.h',stage/'hwsched_render.h')
    replace('#include "hwsched.h"', '''#define HES_HWSCHED_RENDER 1
#include "hwsched_globals.h"
#include "hwsched_render.h"
#include "hwsched.h"''')
replace('void mode5(ig_result &r) {','''bool hesSchedPrepare();
void mode5(ig_result &r, bool probe) {''')
replace('    if (m.payload_status) return;', '''    if (m.payload_status) return;
    if (probe && !hesSchedPrepare()) { hes_record("MARK HWS maps failed"); return; }''')
if os.getenv('HES_HWSCHED_BURST')=='1':
    check(os.getenv('HES_HWSCHED_PROBE')=='1','burst requires HWSCHED probe')
    shutil.copyfile('hes/gpu/hwsched_burst.h',stage/'hwsched_burst.h')
    replace('#include "hwsched.h"', '''#define HES_HWSCHED_BURST 1
#include "hwsched_burst.h"
#include "hwsched.h"''')
if os.getenv('HES_HWSCHED_PROBE')=='1':
    import sys
    sys.dont_write_bytecode=True
    from secure_csw import stage_csw
    expect(smmu+'/gpu_qtb@3de8000','reg',[0,0x03de8000,0,4096])
    actlr=cells(smmu,'qcom,actlr')
    check([actlr[i:i+3] for i in range(0,len(actlr),3) if actlr[i]==2]==[[2,0,0x32b]],'secure ACTLR')
    stage_csw(stage)
    replace('#include "hwsched.h"', '''#include "hwsched.h"
#define HES_SECURE_CSW 1
namespace HesSecure {
static void checkpoint(unsigned phase) {
    char line[64];
    snprintf(line,sizeof line,"MARK CSW phase=%u",phase);
    hes_record(line);
}
}
#include "HesSecure.inc"
namespace HesSecure {
static_assert(fairlady_gpu_secure::cswAddress==HesSched::trustedBase &&
              fairlady_gpu_secure::trustedBytes==HesSched::trustedBytes &&
              fairlady_gpu_secure::cswBytes==HesSched::cswBytes);
static bool bound() { return FairladyGpuSecureReady() && FairladyGpuSecureBindings()==1; }
}''')
    replace('void mode7() {','void mode7(bool useTrusted=false) {')
    replace('gpuWr64(A840_RBBM_SECVID_TSB_TRUSTED_BASE, 0);',
            'gpuWr64(A840_RBBM_SECVID_TSB_TRUSTED_BASE, useTrusted?HesSched::trustedBase:0);')
    replace('gpuWr(A840_RBBM_SECVID_TSB_TRUSTED_SIZE, 0);',
            'gpuWr(A840_RBBM_SECVID_TSB_TRUSTED_SIZE, useTrusted?HesSched::trustedBytes:0);')
replace('bool cpPrepare() {','bool cpPrepare(bool early=false) {')
replace('if (!gM7.ran || gM7.io_errors || !gSmmu.va)', 'if ((!early && !gM7.ran) || gM7.io_errors || !gSmmu.va)')
replace('void mode6() {','''bool hesSchedStart();
void mode6(bool schedProbe) {''')
first=s.index('    static const uint32_t handle = 0;',s.index('void mode6('))
end=s.index('    gwr(nullptr, IGM_WIN_GMU, IGM_GMU(IGM_GMU2HOST_INTR_CLR), 0xffffffffu);',first)
check('IHF_MSG_CORE_FW_START' in s[first:end] and 'IHF_MSG_START' in s[first:end], 'GMU start sequence')
s=s[:first]+'''    if (schedProbe) {
        if (!hesSchedStart()) return;
    } else {
'''+''.join('    '+line for line in s[first:end].splitlines(True))+'''    }
'''+s[end:]
replace('void gpuThread(void *argument, wait_result_t) {', Path('hes/gpu/hwsched_probe.inc').read_text()+'\nvoid gpuThread(void *argument, wait_result_t) {')
replace('if (mode >= 5) mode5(result);','if (mode >= 5) mode5(result,probe);')
replace('    unsigned have = mapWindows(gWindows, IG_WINDOWS);','''    unsigned sched=0;
    const bool probe=PE_parse_boot_argn("hes-hwsched",&sched,sizeof sched) && sched==1;
    unsigned have = mapWindows(gWindows, IG_WINDOWS);''')
replace('        if (mode >= 6) mode6();','''        if (probe) {
            if (mode < 6 || gM5.gmu.phase != 8 || gM5.gmu.status != IGM_OK) {
                hes_record("MARK HWS GMU not ready");
                return;
            }
            mode6(true);
            hesSchedFinish();
            return;
        }
        if (mode >= 6) mode6(false);''')
replace('    if (mode >= 10) run10(mode);','''    if (probe) { hes_record("MARK HWS power unavailable"); return; }
    if (mode >= 10) run10(mode);''')
replace('while (*s) opd2513_log_putc(*s++);','IOLog("%s", s);')
replace('if (!hasMode && hasMetal) mode = 11;', 'if (!hasMode) return;')
replace('unsigned bw = 0, perf = 0;',f'unsigned bw = 0, perf = 0;\n    m.t.perf_index = {initial};\n    m.t.bw_index = ihf_gpu_levels[m.t.perf_index].bw;')
replace('panic("iceland-gpu stage %u complete (run s=%u rounds=%d/%d)", mode, gM10.step, gM10.rounds[0], gM10.rounds[1]);','IOLog("hes-gpu stage %u complete\\n", mode);')
replace('0x44050a31u, 18u << 20','0x44050a01u, 18u << 20')
replace('gDeviceInfo.chip_id = slices ? (0x44050a01u | (slices << 4)) : 0x44050a31u;', 'if (slices != 3) { IOLog("HES GPU: unqualified slice count %u\\n", slices); return; }\n    gDeviceInfo.chip_id = 0x44050a01u | (slices << 4);')
# Use the selected KGSL bandwidth votes instead of OPD2513's display-specific floor.
i=s.index('static bool gpuDcvsVote(uint32_t level,')
j=s.index('static uint32_t gpuDcvsLevelFor',i)
s=s[:i]+"""static bool gpuDcvsVote(uint32_t level) {
    if (!level || level >= IHF_GPU_LEVELS) return false;
    return gpuDcvsVoteRaw(level, ihf_gpu_levels[level].bw);
}
"""+s[j:]
s=s[:s.index('    uint64_t bootBwTicks')]+s[s.index('    const uint32_t standbyLvl'):]
s=s[:s.index('        const bool bootBwExpired')]+s[s.index('        if (want != cur || bootBwExpired'):]
replace('want != cur || bootBwExpired || minBw != prevMinBw','want != cur')
for call, floor in [('want','minBw'), ('cur','3u'), ('uiFloorLvl','9u')]:
    replace(f'gpuDcvsVote({call}, {floor})', f'gpuDcvsVote({call})')
s='\n'.join(line for line in s.split('\n') if not any(k in line for k in
    ('gDcvsBootEndTicks','bootBwDone','prevMinBw','if (curBw <')))
# ARM SMMUv2 CB_FSR[10:9] describes FORMAT. Keep every other bit fail-closed.
replace('size_t bank0() {', '''constexpr bool hesContextClean(uint32_t fsr) { return (fsr & ~(3u << 9)) == 0; }
static_assert(hesContextClean(0x400) && !hesContextClean(0x402) && !hesContextClean(0xdead), "CB_FSR format");
size_t bank0() {''')
replace('if (mode == 11 && m.step >= 8)', 'if (mode == 11 && m.step == 10 && hesContextClean(m.fsr) && !m.gfsr)')
replace('metal == 1 && gM10.step >= 8','metal == 1 && gM10.step == 10 && hesContextClean(gM10.fsr) && !gM10.gfsr')
if render:
    thread='void gpuThread(void *argument, wait_result_t) {'
    replace(thread,Path('hes/gpu/hwsched_render.inc').read_text()+'\n'+thread)
    replace('&& sched==1;', '''&& sched==2;
    if (!probe || mode!=11) return;''')
    start=s.index('            hesSchedFinish();',s.index(thread))
    end=s.index('    logSummary(result, have);',start)
    s=s[:start]+'''            hesSchedFinish();
            const unsigned done=__atomic_load_n(&hesSchedDone,__ATOMIC_ACQUIRE);
            if (done!=1) { hesGmuBootStop(hesSchedReport.step,done-1); return; }
            if (!hesGmuAdopt()) return;
        } else return;
    } else { hes_record("MARK HWS power unavailable"); return; }
    run10(mode);
    if (gM10.step!=10) {
        const unsigned error=gM10.ring_attach ? gM10.ring_attach : gM10.timer ? gM10.timer :
            gM10.submit ? gM10.submit : gM10.publish ? gM10.publish : gM10.round_err;
        char failure[96];
        snprintf(failure,sizeof failure,"GMU CLIENT STEP %u RC %X ROUNDS %d %d",
            unsigned(gM10.step),error,gM10.rounds[0],gM10.rounds[1]);
        hesSaveStop(failure);
        hes_record(failure);
    }
'''+s[end:]
    replace('    if (!cpPrepare()) return;', '    (void)mode;')
    start=s.index('    gpuWr64(A840_CP_SQE_INSTR_BASE',s.index('void run10(unsigned mode)'))
    s=s[:start]+s[s.index('    m.timer = gTimer.attach(',start):]
    replace('    icelandCoherenceProbe(vm);','    icelandCoherenceProbe(nullptr);')
    replace('native_adreno_flush_imports = flushImports ? 1 : 0;', 'native_adreno_flush_imports = 1;')
    replace('    if (mode == 11 && m.step == 10 && hesContextClean(m.fsr) && !m.gfsr) gpuDcvsStart();',
            '    // Sole HFI reader. Hold the initial vote throughout rendering.')
    replace('NativeAdrenoCpInit gCpInit;', '')
    replace('constexpr uint32_t kScratchMagic = 0x5e9a8400u;', '')
    for decl in ('void gpuIrq(void *) {','static void gpuDcvsStart() {'):
        replace(decl,'[[maybe_unused]] '+decl)
replace('unsigned pool = 1024;', 'unsigned pool = 128;')
# Static HES link has no second log exporter. Weak coalescing produces
# an unresolvable chained import in the kernel fileset.
replace('    logSummary(result, have);', """    logSummary(result, have);
    char line[96];
    snprintf(line,sizeof(line),"MARK INIT hw=%u/%u bad=%x got=%x want=%x",
             unsigned(gM7.matched),unsigned(gM7.checked),unsigned(gM7.bad_reg),unsigned(gM7.bad_got),unsigned(gM7.bad_want));
    hes_record(line);
    snprintf(line,sizeof(line),"GPU step=%u irq=%u rounds=%u fsr=%x gfsr=%x",unsigned(gM10.step),
             unsigned(gM10.irq_seen),unsigned(gM10.round_ok),unsigned(gM10.fsr),unsigned(gM10.gfsr));
    hes_record(line);""")
s=s[:s.index('// Pure UniXNU')]+"""// HONOR HES-W00 gen8_2_1. Explicit hes-gpu selection only.
// Initial performance index 3, 128 MiB pool. Metal and DCVS require successful client tests.
"""+s[s.index('#include <IOKit/IOService.h>'):]
replace('IOLog("iceland-gpu: SM8850P DCVS 120Hz on levels', 'IOLog("hes-gpu: DCVS on levels')
replace('if (slices != 3)', 'if (slices != 3 || (gM7.slices & 0xffu) != 7)')
s=s.replace('iceland-gpu','hes-gpu').replace('iceland_adreno840','hes_adreno840').replace('iceland_gpu_activity_notify','hes_gpu_activity_notify')
# Publish snapshots only after each probe completes. USB may already be offline.
s='extern "C" { unsigned hes_gpu_step, hes_metal_stage, hes_metal_rc; }\n'+s
replace('    logSummary(result, have);', '''    logSummary(result, have);
    __atomic_store_n(&hes_gpu_step, unsigned(gM10.step), __ATOMIC_RELEASE);''')
replace('            publishMetal();', '''            publishMetal();
            __atomic_store_n(&hes_metal_rc, unsigned(gMetal.status), __ATOMIC_RELAXED);
            __atomic_store_n(&hes_metal_stage, unsigned(gMetal.stage), __ATOMIC_RELEASE);
            snprintf(line, sizeof(line), "GPU Metal stage=%u rc=%x",
                     unsigned(gMetal.stage), unsigned(gMetal.status));
            hes_record(line);''')
s=s.replace('#include <IOKit/IOService.h>', '#include <IOKit/IOService.h>\nextern "C" void hes_record(const char *);',1)
s += '''
extern "C" {
struct NativeAdrenoOpenRecord {char name[20]; uint32_t type, macf, res, attach, foreign;};
extern NativeAdrenoOpenRecord native_adreno_open_log[8];
extern volatile uint32_t native_adreno_open_log_count;
extern unsigned hes_gpu_files[14];
}
extern "C" void hesMetalSnapshot(char *a, char *b, char *c, char *files) {
    unsigned done=__atomic_load_n(&hesSchedDone,__ATOMIC_ACQUIRE);
    if (done) {
        const auto &r=hesSchedReport;
        snprintf(files,96,"HWS STEP %u ACK %u RC %u",r.step,r.acks,done-1);
        snprintf(a,96,"HWS TX %X RX %X",r.tx,r.rx);
        snprintf(b,96,"HWS DATA %X STATUS %X",r.data,r.status);
        if (r.step==11)
            snprintf(c,96,"HWS RD %u EOP %u RESULT %X",r.consumed,r.eop,r.scratch);
        else
            snprintf(c,96,"HWS MEM %u FLAGS %X SIZE %X ALIGN %X",r.kind,r.flags,r.bytes,r.align);
#ifdef HES_HWSCHED_BURST
        if (r.step==11) {
            const auto &m=hesBurst;
            snprintf(b,96,"HWS SENT %u OK %u BAD %u RET %u WR %u",
                m.posted,m.verified,m.firstBad,r.retired,m.wr);
        }
#endif
        return;
    }
    unsigned v[14];
    for(unsigned i=0;i<14;i++)v[i]=__atomic_load_n(&hes_gpu_files[i],__ATOMIC_RELAXED);
    snprintf(files,96,"MAP %X EXEC %X ERR %X SIG %X LV %X F %X BAD %X LEN %X OV %X",
        v[5],v[6],v[7],v[8],v[9],v[10],v[11],v[12],v[13]);
    const auto &d = native_adreno_metal_diag;
    unsigned n = __atomic_load_n(&d.marks_total, __ATOMIC_RELAXED);
    snprintf(a,96,"GPU %X NAME %u %.12s OPEN %u %.12s TYPE %X F %u B %u",
        gDeviceInfo.chip_id,d.name_reads,d.name_reader,d.opens,d.opener[0],d.chk_type,d.foreign_opens,d.busy);
    snprintf(b,96,"MARK %u %X %X %X %.16s EXT %u SEL %X RC %X MAC %X",
        n,d.marks[(n-3)&15],d.marks[(n-2)&15],d.marks[(n-1)&15],d.starter[0],
        d.ext_entries,d.ext_selector,d.ext_status,d.chk_macf);
    snprintf(c,96,"VM %u %X %u TT %X %X CALL %u %X %X",
        native_adreno_mount_fail[0],native_adreno_mount_fail[1],native_adreno_mount_fail[3],
        native_adreno_table_switches[6],native_adreno_table_switches[7],
        d.tunnel_calls,d.last_selector,d.last_status);
}
'''
p.write_text(s)
print(name,'startup',levels[initial])
# SDK build only. Use the same XNU declarations as the upstream recipe.
inc=out/'include'
for src,dst in [('xnu/osfmk/kern/cpu_data.h','kern/cpu_data.h'),('xnu/iokit/IOKit/IOUserClient.h','IOKit/IOUserClient.h')]:
    dest=inc/dst
    dest.parent.mkdir(parents=True,exist_ok=True)
    # Keep generated SDK headers relocatable when the checkout moves.
    if dest.is_symlink() and not dest.exists() and os.readlink(dest).endswith('/'+src):
        Path(src).resolve(strict=True)
        dest.unlink()
    if not dest.exists(): dest.symlink_to(os.path.relpath(src,dest.parent))
    check(dest.resolve()==Path(src).resolve(),dst)
(inc/'role.h').write_text('#include <mach/mach_types.h>\n#include <sys/resource.h>\n#include <sys/resource_private.h>\nextern "C" darwin_gpu_role_t task_get_gpu_role(task_t);\n')
(inc/'cpu.h').write_text('''#define XNU_KERNEL_PRIVATE 1
#include <kern/cpu_data.h>
#undef XNU_KERNEL_PRIVATE
extern "C" vm_map_t kernel_map;
extern "C" int vm_map_page_size(vm_map_t) __pure2;
''')
shift=re.search(r'kIOMemoryBufferCacheShift\s*=\s*(\d+)',Path('xnu/iokit/IOKit/IOMemoryDescriptor.h').read_text())[1]
(inc/'publish.h').write_text('enum { kIOMemoryBufferCacheShift = '+shift+' };\n')
