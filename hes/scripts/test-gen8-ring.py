"""Exercise actual HES and Iceland command builders, with host-only I/O stubs."""
from pathlib import Path
from tempfile import TemporaryDirectory
from runpy import run_path
import subprocess as sp
import argparse
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument("--pad3-only",action="store_true",help="test OPD2513 without a staged HES host ring")
args=parser.parse_args()
root=Path(__file__).resolve().parents[2]
driver=root/'upstream/drivers/Adreno740'
pm4=root/'upstream/kits/AdrenoPM4'
adapt_ring=run_path(str(root/'hes/gpu/hes_ring.py'))['adapt_ring']
main=r'''
#include <cassert>
#include <cstdio>
#include "NativeAdrenoRing.cpp"
// Iceland imports this flag from the kernel. Enable the ring log in the host fixture.
extern "C" { volatile uint32_t native_adreno_diag = 1; }
int main() {
    constexpr unsigned mask=2047;
    for(unsigned mode=0;mode<3;++mode) for(unsigned flags=0;flags<4;++flags)
    for(unsigned ibs: {0u,1u,3u}) for(int spare: {-1,0,100})
    for(unsigned test=0;test<5;++test) {
        uint32_t mem[2048],fence[1024]={},out=0;
        for(auto &v:mem)v=0xdeadbeef;
        NativeAdrenoRing r;
        r.ring_=mem;r.ring_bytes_=sizeof mem;r.fence_=fence;r.fence_bytes_=sizeof fence;
        r.fence_iova_=0x100000;r.seqno_=8;r.attached_=true;
        r.preempt_=flags&1;r.stamps_=flags&2;
        if(mode)r.useContext(12);
        if(mode==2)r.useTable(0x12340000);
        const unsigned head=11+(mode?(HES?28:26):0)+(mode==2?(r.preempt_?13:7):0)
            +(r.preempt_?17:0)+(r.stamps_?4:0);
        const unsigned nwords=ibs?ibs*4:1;
        const unsigned body=head+(ibs && HES?2:0);
        const unsigned total=head+(ibs && HES?4:0)+nwords+31+(r.preempt_?5:0)+(r.stamps_?4:0);
        const unsigned starts[]={0u,1999u,2047u,mask-head,mask-body-nwords};
        const unsigned at=starts[test];r.next_=at;
        fence[0]=(at+total+8+spare)&mask;
        r.io_.cookie=fence;
        r.io_.read32=[](void *p,uint32_t reg,uint32_t *v){assert(reg==0x806);*v=*(uint32_t*)p;return 0;};
        r.io_.barrier=[](void*){return 0;};
        r.cache_.acquire=[](void*,volatile uint32_t*,size_t){return 0;};
        r.cache_.publish=[](void*,const volatile uint32_t*,size_t){return 0;};
        uint32_t input[12]={};
        if(!ibs)assert(!AdrenoPM4Type7(0x10,0,&input[0]));
        for(unsigned i=0;i<ibs;++i){
            assert(!AdrenoPM4Type7(0x3f,3,&input[4*i]));
            input[4*i+1]=0x10000+i*4096;input[4*i+3]=8+i;
        }
        auto slot=native_adreno_ring_log_count&3;
        int rc=r.submitWords(input,nwords,9,true,false,&out);
        if(spare<0) {
            assert(rc==kIOReturnNoResources && !out && r.next_==at && r.seqno_==8);
            for(auto v:mem)assert(v==0xdeadbeef);
            continue;
        }
        assert(!rc && out==9 && r.next_==((at+total)&mask) && !r.reset_pending_ && !r.table_pending_);
#if HES
        auto b=hes_ring_bounds[slot];
        assert(b[0]==9 && b[1]==at && b[2]==((at+body)&mask) && b[3]==((at+body+nwords)&mask)
               && b[4]==r.next_ && b[5]==(mode==2?7:mode?5:4));
        uint32_t dump[NativeAdrenoRingStallWords]={};
        r.io_.read32=[](void*,uint32_t,uint32_t *v){*v=0;return 0;};
        r.io_.write32=[](void*,uint32_t,uint32_t){return 0;};
        fence[3]=9;fence[1]=8;
        assert(!r.stallState(dump) && hes_ring_ts[0] && hes_ring_ts[1]==9 && hes_ring_ts[2]==8);
        r.cache_.acquire=[](void*,volatile uint32_t*,size_t){return 1;};
        assert(!r.stallState(dump) && !hes_ring_ts[0]);
#endif
        uint32_t words[256];AdrenoPM4Packet packets[128];size_t count=0;
        for(unsigned i=0;i<2048;++i) {
            auto w=mem[(at+i)&mask];
            if(i<total)words[i]=w;else assert(w==0xdeadbeef);
        }
        for(unsigned i=0;i<nwords;++i)assert(words[body+i]==input[i]);
        assert(!AdrenoPM4Plan(words,total,packets,128,&count));
        // OPD2513 framed IB boundary, independent of reset and VM switches.
        if(!HES && ibs){
            assert(words[body-3]==3 && words[body-1]==0x101);
            auto tail=words+body+nwords;
            assert(tail[1]==9 && tail[2]==0x70970001 && tail[3]==1);
            auto t=tail+4+(r.stamps_?4:0);
            assert(t[1]==0x18 && t[3]==0x19 && t[5]==2);
            assert(t[7]==0x08000031 && t[8]==0x10000c && t[9]==0 && t[10]==9);
            assert(t[12]==1 && ((t[13]>>16)&127)==0x14);
            assert(t[14]==0 && t[15]==t[8] && t[16]==0 && t[17]==9);
            assert(t[19]==0x88000031 && t[20]==0x100004 && t[21]==0 && t[22]==9);
            assert(t[24]==3 && t[26]==0x100);
        }
        unsigned inits=0,waits=0,markers=0;
        for(unsigned i=0;i<count;++i){
            auto p=packets[i];auto w=words+p.header_word;
            if(p.type==7 && p.identifier==0x65 && (w[1]==13 || w[1]==14)){
                assert(HES && ibs && w[0]==0x70e50001 && w[1]==13+markers);
                assert(p.header_word==(markers?body+nwords:head));
                ++markers;continue;
            }
            if(p.type==4 && (p.identifier==0x449 || p.identifier==0x5e8)){
                // Honor msm_kgsl.ko gen8_ringbuffer_submitcmd + 0x988.
                assert(mode && p.payload_words==1 && w[1]==1 && w[0]==(inits?0x4805e801u:0x48044901u));
                if(!inits && HES)assert(w[2]==0x4805e801u);
                if(++inits==2)continue; // Compare every other packet byte for byte.
            }
            if(p.type==7 && p.identifier==0x3c){
                assert(inits==1+HES && p.payload_words==6 && w[1]==3 && w[2]==0x19f
                       && !w[3] && w[4]==1 && w[5]==1 && !w[6]);++waits;
            }
            fwrite(w,4,1+p.payload_words,stdout);
        }
        assert(markers==(ibs && HES?2:0) && inits==(mode?1+HES:0) && waits==unsigned(mode!=0));
    }
}
'''
hardware=r'''
#include <cassert>
#include "NativeAdrenoRing.cpp"
extern "C" { volatile uint32_t native_adreno_diag = 1; }
static unsigned calls, barriers, fault;
static const uint32_t ib[]={0x703f0003,0x10000,0,8};
extern "C" bool hesGmuSubmit(const uint32_t *words,unsigned count,unsigned number,bool reset) {
    ++calls;
    assert(words==ib && count==4 && number==8+calls && reset==(calls==1));
    return fault!=1;
}
int main() {
    for(fault=0;fault<=3;++fault) {
        NativeAdrenoRing r;
        uint32_t page[1024]={},out=0;
        calls=barriers=0;
        page[1]=8;
        r.fence_=page;r.fence_bytes_=sizeof page;r.seqno_=8;
        r.attached_=true;r.current_=true;r.reset_pending_=true;
        r.cache_.acquire=[](void*,volatile uint32_t*,size_t){return 0;};
        r.io_.barrier=[](void*){return (++barriers+1==fault)?1:0;};
        // Reject unsupported paths before ringing the firmware doorbell.
        assert(r.submitWords(ib,4,9,false,true,&out)==kIOReturnUnsupported);
        assert(r.submitWords(ib,4,9,true,false,&out)==kIOReturnUnsupported);
        assert(r.submitFramed(ib,4,8,&out)==kIOReturnBadArgument);
        r.preempt_=true;
        assert(r.submitFramed(ib,4,9,&out)==kIOReturnUnsupported);
        r.preempt_=false;r.table_pending_=true;
        assert(r.submitFramed(ib,4,9,&out)==kIOReturnUnsupported);
        r.table_pending_=false;
        assert(!calls && !barriers && page[1]==8 && !out);
        int ret=r.submitFramed(ib,4,9,&out);
        assert(calls==1);
        if(fault) {
            assert(ret==kIOReturnIOError && r.poisoned() && !out && !r.submissions());
            assert(page[1]==(fault==3?9:8) && barriers+1==fault);
            assert(r.submitFramed(ib,4,10,&out)==kIOReturnNotReady && calls==1);
            continue;
        }
        assert(!ret && page[1]==9 && out==9 && !r.reset_pending_ && barriers==2);
        assert(!r.submitFramed(ib,4,10,&out) && out==10 && page[1]==10);
        assert(calls==2 && barriers==4 && r.submissions()==2 && !r.poisoned());
        uint32_t observed=0;
        assert(r.wait(10,nullptr,0,&observed)==NativeAdrenoRingFenceComplete && observed==10);
    }
}
'''
with TemporaryDirectory() as directory:
    tmp=Path(directory)
    (tmp/'IOKit').mkdir()
    (tmp/'IOKit/IOTypes.h').write_text('''#pragma once
#include <initializer_list>
using IOReturn=int;
enum {kIOReturnSuccess,kIOReturnBadArgument,kIOReturnBusy,kIOReturnIOError,kIOReturnNoResources,
      kIOReturnNotReady,kIOReturnTimeout,kIOReturnUnsupported};
''')
    (tmp/'IOKit/IOLib.h').write_text('inline void IODelay(unsigned) {}\n')
    src=(driver/'NativeAdrenoRing.h').read_text()
    (tmp/'NativeAdrenoRing.h').write_text(src.replace('class NativeAdrenoRing final {','class NativeAdrenoRing final { public:'))
    (tmp/'test.cpp').write_text(main)
    san='-fsanitize=address,undefined'
    sp.run(['clang',san,'-c',pm4/'AdrenoPM4.c','-o',tmp/'pm4.o'],check=True)
    data=[]
    baseline=(root/'iceland/package/adreno840/NativeAdrenoRing.cpp').read_text()
    def run(source,hes):
        (tmp/'NativeAdrenoRing.cpp').write_text(source)
        sp.run(['clang++','-std=c++17','-Wl,-dead_strip',san,f'-DHES={hes}','-I',tmp,'-I',driver,'-I',pm4,
                tmp/'test.cpp',tmp/'pm4.o','-o',tmp/'test'],check=True)
        return sp.check_output([tmp/'test'])
    data.append(run(baseline,0))
    assert data[0]
    if args.pad3_only:
        print("OPD2513 Pad 3 Pro: 540 host ring cases, BR/BV fence and markers passed")
        raise SystemExit(0)
    assert data[0]==run(adapt_ring(baseline,render=False),1)
    (tmp/'test.cpp').write_text(hardware)
    run(adapt_ring(baseline,render=True),1)
print('Gen8 ring: 540 cases per builder, SRAM, IB1 list, NOP, PM4 decode, wrap, capacity and differential checks passed')
print('HWSCHED ring: submission, fence retirement, invalid paths, GMU failure and barrier failures passed')
