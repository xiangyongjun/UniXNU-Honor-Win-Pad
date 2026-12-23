"""Exercise the actual HES boot-only overlay and verify generated presenter hooks."""
from pathlib import Path
import subprocess, sys, tempfile

local=Path(__file__).resolve().parents[1]/'display'
source = (local/'check118.inc').read_text()
def fragment(first, last):
    start = source.index(first)
    return source[start:source.index(last,start)]

code = r'''
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <vector>
#include <string>
#define HES_JOINT_USB 1
#define HES_HWSCHED_RENDER 1
constexpr unsigned panelW=1440,panelH=2304;
unsigned hes_gui_events=3,hesDesktopFrame,hes_message_ready,hesUsbExit,hes_gpu_clients,hes_ws_count,notes;
std::string last;
std::string tile;
void hes_record(const char *line){notes++;last=line;if(!last.find("MARK TILE "))tile=last;}
'''
renderer=(local.parent/'gpu/hwsched_render.inc').read_text()
code += renderer[renderer.index('static char hesFirstStop'):renderer.index('static void hesGmuBootStop')]
gui = fragment('static inline void hesGuiText(', '\n#endif\n#include "storage-registry.inc"')
code += gui
code += fragment('extern "C" void hes_note_frame(', '\n#endif\nstatic void hesRunAndReturn(').replace(
    '__asm__ volatile("dsb sy" ::: "memory");','')
hooks=(local/'HesBoardHooks.cpp').read_text()
code += 'void hes_first_mark(unsigned){}\n'
code += f'#define HES_GOODIX 1\n#include "{local.parent}/package/HesTouchBoard.h"\n'
code += hooks[hooks.index('volatile unsigned hes_ws_submit_ok'):hooks.index('void sheng_sched_note_gpu_client_thread')]
code += r'''
unsigned polls,sleeps,mode,step=1000000;
uint64_t mach_absolute_time(){return uint64_t(sleeps)*step;}
void absolutetime_to_nanoseconds(uint64_t v,uint64_t *ns){*ns=v;}
void IOSleep(unsigned ms){assert(ms==1);++sleeps;}
extern "C" bool native_adreno_both_rings_fences(uint32_t *a,uint32_t *x,uint32_t *b,uint32_t *y){
    ++polls;
    if(mode>=5){
        *a=polls==1?9:10;*x=(mode==5 && sleeps>=17)?9:8;
        *b=*y=0;return true;
    }
    *a=mode==1?0xfffffffe:1;
    *x=1;
    *b=mode==1?0:polls+1;
    *y=mode==2?polls:1;
    return mode!=0 && !(mode==4 && polls>1);
}
'''
code += (local/'scanout_sync.h').read_text().replace('#pragma once','')
code += r'''
int main(int argc,char **argv){
    {
        static uint32_t q[7]={},scratch[15]={1,0,0};
        hesPublishLate(nullptr,scratch,1,12); hesGmuLate(0); assert(!notes);
        hesPublishLate(q,scratch,1,12); hesGmuLate(0);
        assert(last=="MARK GMU late n=0 ts=1 wr=12 rd=0 sop=1 eop=0 pre=0 post=0 cut=0");
        q[5]=12; scratch[2]=1; scratch[8]=4; scratch[9]=4; scratch[10]=1; scratch[14]=5;
        hesPublishLate(q,scratch,2,24); hesGmuLate(8);
        assert(last=="MARK GMU late n=8 ts=1 wr=12 rd=12 sop=1 eop=1 pre=4 post=4 cut=11");
        assert(!hesGmuRetiredFence()); notes=0; last.clear();
    }
    if(argc>1){
        mode=argv[1][0]=='5'?5:6;
        assert(hes_wait_scanout()==(mode==6?9u:0u));
        assert(sleeps==(mode==5?17u:64u));
        assert(last.find(mode==5?"waited n=17 target=9/0 done=9/0":"timeout n=64 target=9/0 done=8/0")!=std::string::npos);
        sleeps=polls=0;assert(hes_wait_scanout()==9);
        assert(sleeps==8 && last.find("timeout n=8")!=std::string::npos);
        assert(!hes_retry_writer(9,0,true) && sleeps==8);
        assert(hes_retry_writer(9,0)==(mode==5));
        assert(sleeps==(mode==5?17u:32u));
        assert(last.find(mode==5?"WRITER ready":"WRITER timeout")!=std::string::npos);
        mode=2;sleeps=polls=0;hes_retry_writer(0,4);assert(sleeps==3);
        sleeps=polls=0;hes_retry_writer(0,0);assert(!polls);
        hes_retry_writer(0xfffffffeu,0);assert(!sleeps && polls==1);
        return 0;
    }
    std::vector<unsigned> fb(panelW*panelH);
    auto blank=[&](){hes_boot_blank(fb.data(),panelW,panelH,4*panelW);};
    hes_boot_blank(nullptr,panelW,panelH,4*panelW);
    hes_boot_blank(fb.data(),panelW-1,panelH,4*panelW);
    hes_boot_blank(fb.data(),panelW,panelH-1,4*panelW);
    hes_boot_blank(fb.data(),panelW,panelH,4*panelW-4);
    hes_message_ready=1; blank(); hes_message_ready=0;
    assert(fb==std::vector<unsigned>(fb.size()));
    blank();
    unsigned pixels=0;
    for(unsigned i=0;i<fb.size();i++)if(fb[i]){
        assert(i/panelW>=90 && i/panelW<186 && i%panelW>=96 && i%panelW<1248);
        pixels++;
    }
    assert(pixels && notes==1 && hes_gui_events==0x803);
    fb.assign(fb.size(),0);
    hesDesktopFrame=1;blank();
    assert(fb==std::vector<unsigned>(fb.size()));
    hesDesktopFrame=0;
    hes_note_frame(12);hes_note_frame(12);blank();
    hes_note_frame(13);hes_note_frame(13);
    assert(fb==std::vector<unsigned>(fb.size()) && notes==3 && hes_gui_events==0x3803);
    const auto bytes=4*fb.size();
    auto sample=[&](unsigned path){hes_scanout_sample(fb.data(),bytes,panelW,panelH,4*panelW,path);};
    hes_scanout_sample(nullptr,bytes,panelW,panelH,4*panelW,3);
    hes_scanout_sample(fb.data(),bytes-1,panelW,panelH,4*panelW,3);
    hes_scanout_sample(fb.data(),bytes,panelW,panelH,4*panelW-4,3);
    hes_message_ready=1;sample(3);hes_message_ready=0;
    assert(notes==3);
    fb.assign(fb.size(),0xff0c1729);
    sample(0);
    assert(last=="MARK GOP copy=0 path=0 nonzero=384/384");
    fb.assign(fb.size(),0xff000000);
    sample(1);assert(last=="MARK GOP copy=1 path=1 nonzero=0/384");
    sample(2);assert(last=="MARK GOP copy=2 path=2 nonzero=0/384");
    fb[48*panelW+45]=1;
    sample(3);assert(last=="MARK GOP copy=3 path=3 nonzero=1/384");
    const auto litFrame=fb;
    sample(3);assert(last=="MARK GOP copy=4 path=3 nonzero=1/384" && fb==litFrame);
    fb.assign(fb.size(),0xff000000);
    std::vector<uint64_t> src(fb.size(),UINT64_C(0x3c00800100000000));
    unsigned char table[32768]={};
    table[1]=42;table[2]=7;table[32767]=8;
    const unsigned pitch=panelW*8;
    auto half=[&](uint64_t len,uint64_t stride){
        hes_compare_half(fb.data(),bytes,panelW,panelH,panelW*4,src.data(),len,stride,table);
    };
    half(bytes*2-1,pitch);half(bytes*2,pitch-1);half(bytes*2,UINT64_MAX);
    assert(notes==8);
    hesDesktopFrame=0;
    hesGuiText(fb.data(),1416,"T 134 USB 09000001 GUI 3 SWAP 0 REJECT 0 RC FFFFFFFF US 3114 GR 79");
    half(bytes*2,pitch);
    assert(last=="MARK GOP copy=5 path=2 src=0 dst=13 diff=13 rows=1 bg=10");
    fb.assign(fb.size(),0xff000000);
    src[48*panelW+45]=UINT64_C(0x3c007fff00020001);
    fb[48*panelW+45]=0xff2a0708;
    half(bytes*2,pitch);
    assert(last=="MARK GOP copy=6 path=2 src=1 dst=1 diff=0 rows=1 bg=0");
    fb.assign(fb.size(),0xff000000);
    sample(3);
    table[3]=255;
    for(unsigned r=0;r<24;r++)for(unsigned c=0;c<16;c++){
        unsigned i=(96*r+48)*panelW+90*c+45;
        src[i]=r<8?0x000300030003ULL:0;
        fb[i]=c<4?0xffffffff:0xff000000;
    }
    half(bytes*2,pitch);
    assert(tile=="MARK TILE 8 src=ffffffff0000000000000000 dst=f000f000f000f000f000f000");
    fb.assign(fb.size(),0xff000000);
    for(unsigned n=0;n<300;n++)sample(3);
    assert(notes==18 && last=="MARK GOP copy=256 path=3 nonzero=0/384");
    const auto clean=fb;
    hesDesktopFrame=1;hesUsbExit=~0u;
    auto black=[&](unsigned n,unsigned size,unsigned lit=0,const unsigned *box=nullptr){
        hes_black_frame(fb.data(),size,panelW,panelH,4*panelW,n,0,panelW*panelH,lit,"PENDING GEN 1 SUB 9 HW 8 SW 8 IRQ 0",box);
    };
    black(1,bytes);
    assert(!hes_offline_frames() && fb==clean);
    hesUsbExit=0xe6060e03;hes_message_ready=1;black(2,bytes);
    hes_message_ready=0;black(0,bytes);black(257,bytes);black(1,bytes-1);
    assert(fb==clean && hes_offline_frames());
    __atomic_store_n(&hesLastRetired,9u,__ATOMIC_RELEASE);
    black(9,bytes);
    assert(fb[90*panelW+96]!=clean[90*panelW+96] && fb[190*panelW+96]!=clean[190*panelW+96]);
    assert(hesGmuRetiredFence()==9 && fb[290*panelW+96]!=clean[290*panelW+96]);
    const auto good=fb;
    for(unsigned i=0;i<fb.size();i++)if(fb[i]!=clean[i])
        assert(i/panelW>=90 && i/panelW<382 && i%panelW>=96 && i%panelW<1248);
    assert(!hesGmuStopText());
    hesSaveStop("GMU S 10 RC 10 TS 7 RET 6 EOP 6 RD 72 WR 84 RX 0");
    hesSaveStop("SECONDARY");
    assert(std::string(hesGmuStopText()).find("GMU S 10 RC 10")==0);
    fb=clean;black(10,bytes);
    assert(fb[290*panelW+96]!=clean[290*panelW+96]);
    assert(!std::equal(fb.begin()+290*panelW,fb.begin()+382*panelW,good.begin()+290*panelW));
    for(unsigned i=290*panelW;i<fb.size();++i)if(fb[i]!=clean[i])
        assert(i/panelW<382 && i%panelW>=96 && i%panelW<1248);
    assert(!hesGmuSequence());
    hesGmuSaveSequence("MARK GMU seq f=4 blit=28 flags=210030 draw=47 wfi=3 reg=0 ts=0");
    hesGmuSaveSequence("SECONDARY");
    assert(std::string(hesGmuSequence()).find("MARK GMU seq f=4")==0);
    fb=clean;black(11,bytes);
    assert(fb[390*panelW+96]!=clean[390*panelW+96]);
    assert(std::equal(fb.begin()+482*panelW,fb.end(),clean.begin()+482*panelW));
    assert(!hesGmuDetail(6) && !hesGmuDetail(5));
    unsigned beforeLate=notes; hesGmuLate(16); assert(notes==beforeLate+1);
    assert(std::string(hesGmuDetail(5)).find("late n=16")!=std::string::npos);
    for(unsigned slot=0;slot<5;++slot){
        hesSaveDetail(slot,"MARK GMU fetch pipe=1 part=post state=10");
        hesSaveDetail(slot,"SECONDARY");
        assert(std::string(hesGmuDetail(slot)).find("part=post")!=std::string::npos);
    }
    hesSaveDetail(6,"INVALID");
    fb=clean;black(33,bytes);
    for(unsigned slot=0;slot<6;++slot)assert(fb[(490+slot*100)*panelW+96]!=clean[(490+slot*100)*panelW+96]);
    assert(std::equal(fb.begin()+1082*panelW,fb.end(),clean.begin()+1082*panelW));
    const unsigned small[]={600,1000,620,1030},wide[]={600,1000,728,1030};
    const unsigned edge[]={1312,2176,1439,2303},invalid[]={1439,2303,1440,2303};
    fb=clean;
    auto suppress=[&](unsigned count,const unsigned *box){
        black(32,bytes,count,box);black(33,bytes);
        assert(fb==clean && !hes_offline_frames() && !hesSmallState);
        hesSawColor=0;
    };
    suppress(1025,edge);suppress(1,invalid);suppress(652,small);
    hesUsbExit=~0u;suppress(271,small);hesUsbExit=0xd9010502;
    hes_message_ready=1;suppress(271,small);hes_message_ready=0;
    black(34,bytes,271,small);
    assert(fb==clean && hes_offline_frames() && hesSmallState==2);
    assert(std::string(hesSmallText)=="FIRST SMALL 34 LIT 271 XY 600 1000 TO 620 1030");
    black(35,bytes,1024,edge);assert(fb==clean);
    black(36,bytes);
    assert(fb[1090*panelW+96]!=clean[1090*panelW+96] && std::string(hesSmallText).find("34 LIT 271")!=std::string::npos);
    fb=clean;black(37,bytes,271,wide);black(38,bytes);
    assert(!hes_offline_frames() && fb==clean);
    hesSawColor=0;
    fb=clean;black(11,bytes,1);black(12,bytes);
    assert(!hes_offline_frames() && fb==clean);
    auto wait=[](unsigned m){polls=sleeps=0;mode=m;return hes_wait_scanout();};
    assert(!wait(0));assert(!sleeps && last.find("unknown")!=std::string::npos);
    wait(1);assert(!sleeps && last.find("ready")!=std::string::npos);
    wait(2);assert(sleeps==1 && last.find("waited")!=std::string::npos);
    wait(3);assert(sleeps==8 && last.find("timeout")!=std::string::npos);
    step=5000000;wait(3);assert(sleeps==2);
    assert(wait(4)==(2ull<<32|1));assert(sleeps==1 && notes==beforeLate+5);
    for(unsigned i=0;i<3;i++){hes_ws_submit_observed(0);hes_ws_submit_observed(0xab);}
    assert(notes==beforeLate+7 && hes_ws_submit_ok==3 && hes_ws_submit_fail==3 && !hes_gpu_clients);
    assert(last=="MARK WS submit rc=ab");
    for(unsigned desktop:{4u,8u}){
        hes::TouchStart touch;
        hes_touch_desktop_submit=0;
        for(unsigned events:{0x3003u,0x1003u|desktop,0x2003u|desktop,0xb003u|desktop}){
            hes_gui_events=events;
            hes_ws_submit_observed(0);
            assert(!hes_touch_desktop_submit);
        }
        hes_gui_events=0x3003|desktop;
        hes_ws_submit_observed(1);
        assert(!hes_touch_desktop_submit);
        // Last frame committed between polls. No subsequent redraw required.
        hes_ws_submit_observed(0);
        assert(hes_touch_desktop_submit);
        assert(!touch.ready(0xb003|desktop,hes_ws_submit_ok,true,hes_touch_desktop_submit));
        assert(!touch.ready(0x3003,hes_ws_submit_ok,true,hes_touch_desktop_submit));
        assert(touch.ready(hes_gui_events,hes_ws_submit_ok,true,hes_touch_desktop_submit));
    }
}
'''
with tempfile.TemporaryDirectory() as tmp:
    exe=Path(tmp)/'test'
    quiet=code[:code.index('static inline void hesGuiText(')]+gui+"""
int main(){
    std::vector<uint32_t> frame(panelW*panelH,0x12345678);
    hesGuiText(frame.data(),90,"hidden");
    hesGuiText(frame.data(),90,"hidden",true);
    for(auto p:frame)assert(p==0x12345678);
}
"""
    subprocess.run(['clang++','-std=c++17','-DHES_QUIET_BOOT','-x','c++','-','-o',exe],
                   input=quiet,text=True,check=True)
    subprocess.run([exe],check=True)
    subprocess.run(['clang++','-std=c++17','-Wall','-Werror','-x','c++','-','-o',exe],
                   input=code,text=True,check=True)
    subprocess.run([exe],check=True)
    for scenario in ("5","6"):subprocess.run([exe,scenario],check=True)
if len(sys.argv)>1:
    display=Path(sys.argv[1])/'d121-work/display'
    cpp=(display/'NativeLegacyDisplay.cpp').read_text()
    assert cpp.count('(hes_boot_blank(')==1
    assert cpp.count('(hes_note_frame(12),hes_scanout_sample(')==2
    assert cpp.count('(hes_note_frame(12),native_legacy_transfer_observed(kIOReturnSuccess,request,gpuLength)')==2
    assert cpp.count('hes_scanout_sample(')==3 and cpp.count('hes_compare_half(')==2
    start=cpp.index('if(!(hesAudit ? hesAuditHalfRows(')
    measure=cpp.index('hes_compare_half(',start)
    assert cpp.index('dsb sy',start)<measure<cpp.index('hes_black_frame(',measure)<cpp.index('OSSafeReleaseNULL(source);transferred=true;countFormat(9)',start)
    assert 'hes_scanout_sample(' in (display/'HesProbe.cpp').read_text()
    assert cpp.count('if(status==0)(hes_note_frame(12),')==1
    assert (display/'HesProbe.cpp').read_text().count('hes_note_frame(13);')==1
    imports=set(subprocess.check_output(['xcrun','nm','-u',display/'NativeLegacyDisplay.o'],
                                        text=True).split())
    assert {'_hes_boot_blank','_hes_note_frame','_hes_scanout_sample'} <= imports
    assert {'_hes_black_frame','_hes_offline_frames'} <= imports
    assert {'_hes_wait_scanout','_hes_compare_half','_hes_surface_state','_hes_adreno840_irq_diag'} <= imports
    assert cpp.count('hes_wait_scanout();')==1
    assert cpp.index('hes_wait_scanout();')<cpp.index('flush_dcache64((addr64_t)source->getVirtualAddress()')
    if (display/'HesDpu.o').exists():
        assert 'startVsync();startDirect();' not in cpp
        assert cpp.index('flush_dcache64((addr64_t)source')<cpp.index('hes_dpu_bgra(surface,memory)')<cpp.index('noteScanTaken(request,memory);',cpp.index('hes_dpu_bgra(surface,memory)'))
        assert 'allocation==length && sourceStride==5760' in cpp
        if 'hes_dpu_rgba16(' in cpp:
            assert '_hes_dpu_rgba16' in imports
            direct=cpp.index('hes_dpu_rgba16(surface,memory)')
            assert cpp.index('hes_wait_scanout();')<cpp.index('flush_dcache64((addr64_t)source')<direct
            assert 'half && sourceStride==11520 && allocation==length*2' in cpp
            assert direct<cpp.index('noteScanTaken(request,memory);',direct)<cpp.index('finishTransfer(request,true,',direct)<cpp.index('return;',direct)<start
            assert 'hes_dpu_commit(' not in cpp[direct:cpp.index('return;',direct)]
            if 'HesSourceSample.h' in cpp:
                assert direct<cpp.index('hessample::read(',direct)<cpp.index('MARK SCAN ',direct)<cpp.index('OSSafeReleaseNULL(source)',direct)<cpp.index('finishTransfer(request,true,',direct)
        assert cpp.index('hes_dpu_target():nullptr')<start<cpp.index('scanned=hes_dpu_commit(scan);')<measure
        if 'uint32_t *bgraScan=' in cpp:
            begin=cpp.index('uint32_t *bgraScan=')
            publish=cpp.index('hes_dpu_commit(bgraScan)',begin)
            assert begin<cpp.index('native_legacy_copy_pixels(bgraScan,',begin)<publish
            assert publish<cpp.index('finishTransfer(request,false,',publish)<cpp.index('hes_dpu_boot();',publish)
            assert 'if(primary && (!nativeFull || !half || gpuBypass))' not in cpp
        assert 'if(!scanned)hes_compare_half(' in cpp
        assert 'if(hesAudit && !scan)hes_black_frame(' in cpp
        assert 'if(primary)hes_dpu_boot();' in cpp
        assert 'const unsigned sync=primary?hes_dpu_sync(now,vsyncInterval):0;' in cpp
        assert {'_hes_dpu_'+n for n in ('start','sync','target','commit','boot','bgra')}<=imports
    probe=subprocess.check_output(['xcrun','nm',display/'IcelandLegacyDisplayProbe.o'],text=True)
    assert '_native_adreno_both_rings_fences' in probe and '_hes_wait_scanout' in probe
    assert not imports.intersection({'_native_dpu_set_scanout_slot','_native_dpu_ubwc_ready',
                                     '_native_dpu_retain_ubwc_companion','_native_dpu_ubwc_companion_matches'})
print('Display boot overlay bounds, panic, first surface, retirement and duplicate events OK')
