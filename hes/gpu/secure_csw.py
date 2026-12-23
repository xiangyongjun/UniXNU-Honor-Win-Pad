"""Stage the pinned Fairlady SM8850 secure backend only for the HES 4K probe."""
from pathlib import Path
import re, subprocess, tempfile

repo=Path('private/sm8850-ref/Osilvfe-UniXNU-fairlady')
revision='fb06775a686abbf5cfdbd285f0438e9fabafe93d'
def source(run,name):
    return subprocess.check_output(['git','-C',repo,'show',f'{revision}:patches/run{run}/{name}'],text=True)

def edit(text,old,new):
    if text.count(old)!=1: raise ValueError(old)
    return text.replace(old,new)

def stage_csw(out):
    # Keep fixed inputs in the local reference repo, never patch it in place.
    pieces=['''// Osilvfe-UniXNU-fairlady, pinned by hes/gpu/secure_csw.py
#include <IOKit/IOBufferMemoryDescriptor.h>
#include <IOKit/IODeviceMemory.h>
#include <IOKit/IOLib.h>
#include "ArmSmmu4KContext.h"
namespace HesSecure {
struct Request {
    uint64_t gpuAddress;
    uint32_t flags,kind,hostHandle,gmuHandle,gmuAddress,size,align;
};
using FairladyGmuMemRequest=Request;
struct FairladyGmuMemoryReport {
    struct Span { uint64_t physical,bytes; };
    Span ranges[8];
    unsigned count;
    bool overlapsReserved(uint64_t pa,uint64_t bytes) const {
        if (!count || count>8) return true;
        for (unsigned i=0;i<count;i++) {
            const auto &r=ranges[i];
            if (!r.physical || !r.bytes || r.physical+r.bytes<=r.physical ||
                (pa<r.physical+r.bytes && r.physical<pa+bytes)) return true;
        }
        return false;
    }
};
constexpr unsigned kGmuWindowBase=0x3d37000, kGmuWindowBytes=0x68000;
constexpr unsigned gpuGfxPowerClockStatus=0x1f7e8;
static bool gpuGxCollapsed(uint32_t status) { return status!=UINT32_MAX && (status&1); }
static unsigned gmuGpuInputBits(uint32_t id2) {
    const unsigned widths[]={32,36,40,42,44,48};
    unsigned code=(id2>>8)&15;
    return !(id2&4096) || code>=6 ? 0 : widths[code]<39 ? widths[code] : 39;
}
''']
    for run,name in [(161,'GpuSecureAssign.h'),(162,'GpuSecureBridge.h'),
                     (165,'GpuAddressLayout.h'),(165,'GpuSecureRequest.h'),
                     (172,'GpuStreamRoute.h'),(172,'QcomQtb500.h'),(172,'GpuSecureDomain.h'),
                     (172,'GpuSecureProbe.h'),(170,'GpuSecureMemory.h'),(172,'GpuMmio.h'),
                     (172,'GpuSecurePlatform.h'),(172,'GpuSecureMemory.cpp')]:
        text=source(run,name)
        text=re.sub(r'^#(?:include .*|pragma once)$','',text,flags=re.M)
        if name=='GpuMmio.h':
            text='#ifndef FAIRLADY_GPU_SECURE_PLATFORM_H\n'+text+'\n#endif\n'
        if name=='GpuSecureDomain.h':
            text=edit(text,'state.asid, 1, 0, 1};','state.asid, 1, 0, 1, 0};')
        if name=='GpuSecureMemory.cpp':
            text=edit(text,'!FairladyGmuServicesReady(memory)','!memory.count')
            text=edit(text,'''overlaps(buffer.physical, buffer.bytes, memory.arenaPhysical, memory.plan.bytes) ||
            overlaps(buffer.physical, buffer.bytes, memory.tablePhysical, gmuServiceTablePages * 4096)''',
                      'memory.overlapsReserved(buffer.physical, buffer.bytes)')
            text=edit(text,'gpuCheckpoint(40 + active->phase, 3, uint32_t(values[0]), values[2]);','checkpoint(checkpointPhase);')
            for x in (47,48): text=edit(text,f'gpuCheckpoint({x});',f'checkpoint({x-40});')
        pieces.append(f'// run{run}/{name}\n'+text)
    pieces.append('} // namespace HesSecure')
    (out/'HesSecure.inc').write_text('\n'.join(pieces))

def test():
    with tempfile.TemporaryDirectory() as tmp:
        out=Path(tmp)
        stage_csw(out)
        (out/'IOKit').mkdir()
        for name in ('IOBufferMemoryDescriptor.h','IODeviceMemory.h','IOLib.h','IOReturn.h'):
            (out/'IOKit'/name).write_text(source(162,'tests/include/IOKit/'+name))
        model=source(170,'secure-backend-test.cpp')
        model=edit(model,'#include "GmuMemoryAccess.h"', '#include <stdint.h>\n#include <stddef.h>')
        model=edit(model,'#include "GpuSecureMemory.cpp"','''#include <IOKit/IOLib.h>
namespace HesSecure { static void checkpoint(unsigned) {} }
#include "HesSecure.inc"
using namespace HesSecure;''')
        model=edit(model,'bool FairladyGmuServicesReady(const FairladyGmuMemoryReport &memory) { return memory.status == 0; }','')
        model=edit(model,'''memory.arenaPhysical = UINT64_C(0x800000000);
    memory.plan.bytes = 32 * 1024 * 1024;
    memory.tablePhysical = UINT64_C(0x880000000);''','''memory.ranges[0]={0x800000000ull,32*1024*1024};
    memory.ranges[1]={0x880000000ull,32*4096};
    memory.count=2;''')
        model=edit(model,'offset == 0xc0c && value == 2)', 'offset == 0xc0c && value == 0x302)')
        # HES has two ordinary GPU streams on CB0, and GMU on CB1.
        model=edit(model,'streams[] = {5, 0, 1}', 'streams[] = {0, 1, 5}')
        model=edit(model,'banks[] = {20, 0, 1}', 'banks[] = {0, 0, 1}')
        model=edit(model,'uint64_t(0x100 + banks[index]) << 48','uint64_t(banks[index] ? 1 : 2) << 48')
        # mprotect uses host page granularity. Leave simulated GPU pages at 4 KiB.
        model=edit(model,'posix_memalign(&host, alignment, bytes)',
                   'posix_memalign(&host, 16384, (bytes+16383)&~size_t(16383))')
        (out/'model.cpp').write_text(model)
        kit=Path('upstream/kits/ArmSmmu4K')
        flags=['-O1','-fsanitize=address,undefined','-fno-sanitize-recover=all','-I'+tmp,'-I'+str(kit)]
        objs=[]
        for name in ('ArmSmmu4K','ArmSmmu4KContext'):
            objs.append(out/(name+'.o'))
            subprocess.run(['clang',*flags,'-c',kit/(name+'.c'),'-o',objs[-1]],check=True)
        subprocess.run(['clang++','-std=c++17',*flags,out/'model.cpp',*objs,'-o',out/'test'],check=True)
        cases=sorted(set(re.findall(r'scenario == "([\w-]+)"',model)))
        assert 'ok' in cases and len(cases)>20
        for case in cases:
            result=subprocess.run([out/'test',case],stdout=subprocess.PIPE)
            if result.returncode: raise RuntimeError(case)
        print('HES CSW ASan/UBSan model:',len(cases),'cases passed')

if __name__=='__main__':
    import sys
    if sys.argv[1:]==['--test']: test()
    else: stage_csw(Path(sys.argv[1]))
