"""Run the HES presenter transformation and exercise its sampled query."""
import os, re, subprocess, tempfile
from pathlib import Path
local=Path(__file__).resolve().parents[1]/'display'
archive=(local/'archive.py').read_text()
exec(archive[archive.index('def cpu_only('):archive.index("# Keep the kernel recipe")])
os.environ.update(HES_DESKTOP='1',HES_METAL='1',HES_DPU='1',HES_HWSCHED_RENDER='1')
cpp=cpu_only((local.parents[1]/'upstream/drivers/GopFramebuffer/NativeLegacyDisplay.cpp').read_text())
probe=(local/'surface_probe.inc').read_text()
assert cpp.count(probe)==1
assert 'if(timedKickDeferred)return true;' in cpp
assert cpp.index(probe)<cpp.index('hes_wait_scanout();')<cpp.index('flush_dcache64((addr64_t)source->')<cpp.index('descriptor->readBytes(offset,pixel,8)')
for obj in ('','d->'):
    assert ' '+obj+'snapshotPin.cancelPendingWork();'+obj+'hesDeferredRings=0;' in cpp
assert cpp.count('bool hes_surface_state(')==1
assert cpp.count('if(!(hesAudit ? hesAuditHalfRows(')==1
blank=cpp[cpp.index('if(!native_legacy_fill_pixels('):cpp.index('request,blankLength)')]
assert blank.index('hes_boot_blank(')<blank.index('hes_dpu_boot()')
begin=cpp.index('            uint32_t *scaledScan=')
scaled=cpp[begin:cpp.index('            __asm__',begin)]
assert 'hes_dpu_boot()' not in cpp[cpp.rindex('noteScanTaken(request,&scanBlank);',0,begin):begin]
assert cpp.index('hes_scanout_sample(scaledOut,scaledBytes,')<cpp.index('finishTransfer(request,',begin)
converter=cpp[cpp.index('static bool convertHalfRows('):]
converter=converter[:converter.index('\n}',converter.index('static bool hesAuditHalfRows('))+2]
query=(local.parent/'gpu/surface_state.inc').read_text()
info=cpp[cpp.index('struct NativeAdrenoSurfaceFenceInfo {'):].split('};',1)[0]+'};'
kick=cpp[cpp.index('    bool kicking=false,rekick=false;'):cpp.index('    void kickOnce() {')]
tick=cpp[cpp.index('    void vsyncTick() {'):cpp.index('    void startVsync() {')]
queue=r'''
struct TestQueue {
    bool primary=true,vsyncArmed=false,timedKickDeferred=false,gpuBypass=false,transferred=false;
    bool gopVsyncPll=false,client=false,valid=true;
    uint64_t vsyncInterval=160,vsyncNext=0,vsyncPllMaxSlew=0,vsyncPllAnchor=0,now=0,wake=0;
    unsigned vsyncHz=60,events=0,sync=2,head=1,last=512,done=0;
    TestQueue *vsyncTimer=this;
    bool vsyncWanted()const{return client || timedKickDeferred;}
    void armVsync(){if(vsyncTimer && vsyncWanted())vsyncArmed=true;}
    uint64_t mach_absolute_time(){return now;}
    uint64_t mach_continuous_time(){return now;}
    unsigned hes_dpu_sync(uint64_t,uint64_t){return sync;}
    void native_legacy_vsync_notify(TestQueue*,uint64_t,uint64_t,uint64_t){
        ++events; if(timedKickDeferred)kickSwapQueue();
    }
    void native_legacy_vsync_observed(unsigned,unsigned){}
    void wakeAtTime(uint64_t t){wake=t;}
    const unsigned *pendingSwapRequest()const{return head<=last?&head:nullptr;}
    bool isValidated(const unsigned *h){return h && valid;}
    void kickOnce(){
        if(!isValidated(pendingSwapRequest()))return;
        assert(head==done+1); ++head;++done;
        kickSwapQueue(); // the family's synchronous retirement
    }
''' + kick.replace(' override','') + tick + r'''
};
void exerciseQueue(){
    TestQueue q;
    q.kickSwapQueue();
    for(unsigned n=1;n<q.last;n++){
        assert(q.done==n && q.timedKickDeferred && q.vsyncArmed && !q.kicking);
        q.kickSwapQueue(); // another producer must not bypass an outstanding yield
        q.sync=1;q.now+=160;q.vsyncTick();
        assert(q.done==n && q.events==n-1 && q.wake==q.now+10);
        q.sync=2;q.now+=10;q.vsyncTick();
        assert(q.events==n && q.wake==q.now+140);
    }
    assert(q.done==q.last && !q.timedKickDeferred);
    q.vsyncTick();assert(!q.vsyncArmed);
    TestQueue cancelled;
    cancelled.kickSwapQueue();cancelled.valid=false;cancelled.vsyncTick();
    assert(cancelled.done==1 && !cancelled.timedKickDeferred);
    TestQueue sw;
    sw.sync=0;sw.kickSwapQueue();sw.vsyncTick();
    assert(sw.done==2 && sw.events==1 && sw.timedKickDeferred);
    TestQueue noTimer;
    noTimer.vsyncTimer=nullptr;noTimer.kickSwapQueue();
    assert(noTimer.done==noTimer.last && !noTimer.timedKickDeferred);
}
'''
code=r'''
#include "NativeLegacyRequest.h"
#include <cstdint>
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>
#include <algorithm>
using IOByteCount=uint64_t;
int mode,active,calls;
bool offline;
bool hes_offline_frames(){return offline;}
constexpr int kIOReturnSuccess=0,kIOMemoryMapperNone=0;
struct Memory {
 unsigned getLength(){return 5*4096;}
 int prepare(){if(mode==0)return 1; ++active;return 0;}
 void complete(){assert(active==1);--active;}
 uint64_t getPhysicalSegment(uint64_t off,IOByteCount *n,int){
    *n=(mode==1 && off==8192)?1:4096;return 4096+2*off;
 }
};
uint64_t ticks;
uint64_t mach_absolute_time(){return ticks+=17000;}
void absolutetime_to_nanoseconds(uint64_t t,uint64_t *ns){*ns=t;}
std::string last,gen,src,box,rows;
void hes_record(const char *s){
 last=s;
 if(!last.find("MARK ROWS "))rows=last;
 if(!last.find("MARK BOX "))box=last;
 if(!last.find("MARK GEN "))gen=last;
 if(!last.find("MARK SRC "))src=last;
}
'''+info+r'''
void hes_adreno840_irq_diag(uint32_t *v){for(unsigned i=0;i<6;++i)v[i]=~0u;}
bool locked;
bool IOLockTryLock(int){++calls;assert(!locked);locked=mode!=2;return locked;}
void IOLockUnlock(int){assert(locked);locked=false;}
struct Submit {
 bool surfaceFenceProgress(uint64_t a,uint64_t b,uint64_t c,NativeAdrenoSurfaceFenceInfo *i){
  assert(locked && active && a==4096 && b==20480 && c==36864);
  i->flags=mode==4?3:mode==5?2:mode==7?4:8;
  i->surf_target[1]=13;
  i->surf_target[0]=9;i->global_submitted=9;i->global_retired=8;
  return mode!=3;
 }
 bool softwareFenceStatus(uint32_t *sub,uint32_t *sw,uint32_t *rings){
  assert(locked && rings);*sub=9;*sw=7;return true;
 }
 uint64_t querySurfaceGen(uint64_t,uint64_t,uint64_t,uint64_t bytes){
  assert(locked && bytes==20480);return (uint64_t(2)<<32)|3;
 }
} submit;
struct State {bool published;Submit *submit;int lock;} g={true,&submit,0};
'''+query+r'''
int retries;
bool writerDone=true,timedKickDeferred=false;
int source=1;
int arms;
void armVsync(){assert(timedKickDeferred && !source);++arms;}
#define OSSafeReleaseNULL(x) do{assert(x); x=0;}while(0)
uint64_t hesDeferredRings,ringPair;
int captures;
uint64_t hes_wait_scanout(){++captures;return ringPair;}
bool hes_retry_writer(unsigned a,unsigned b,bool pollOnly){
 assert(!active && !locked && pollOnly==bool(hesDeferredRings));
 assert(mode==5?(a==9 && !b):mode==7?(!a && b==13):(a==11 && b==17));
 ++retries;return writerDone;
}
void sample(Memory *memory){
'''+probe+r'''
 if(offline && copyId==9){
   assert(!hesSample && hesAudit);
   assert(std::string(hesFenceRow)=="no-match GEN 3 SUB 9 HW 8 SW 7 IRQ FFFFFFFF");
 }
}
uint8_t lut[32768];
const uint8_t *halfTable(){return lut;}
struct View {
 void *ptr;
 uint64_t length;
 void *getVirtualAddress(){return ptr;}
 uint64_t getLength(){return length;}
};
constexpr unsigned width=1440,height=2304,pixels=width*height,length=pixels*4;
constexpr uint32_t clearColor=0xff000000u,drawColor=0xff123456u,guard=0xabcdef12u;
std::vector<uint32_t> boot(pixels+1),slot(pixels+1);
int path,commit,booted,bad;
void verify(const std::vector<uint32_t>& output){
 for(unsigned y=0;y<height;y++)for(unsigned x=0;x<width;x++){
   const bool content=x>=16 && x<width-16 && y>=6 && y<height-6;
   assert(output[y*width+x]==(content?drawColor:clearColor));
 }
 assert(output[pixels]==guard);
}
bool unchanged(const std::vector<uint32_t>& v){
 return std::all_of(v.begin(),v.end(),[](uint32_t p){return p==guard;});
}
uint32_t *hes_dpu_target(){return path==2?nullptr:slot.data();}
bool hes_dpu_commit(uint32_t *scan){
 assert(scan==slot.data() && !booted && unchanged(boot));
 verify(slot);++commit;return path!=1;
}
void hes_dpu_boot(){verify(boot);++booted;}
void native_legacy_transfer_observed(int,int,int){++bad;}
void exerciseScale(bool half){
 const bool primary=true;
 const uint32_t srcRect[]={0,0,1,1},dstRect[]={16,6,width-32,height-12};
 const unsigned sourceStride=half?8:4;
 uint64_t pixel=half?0x3c00000300020001ull:drawColor;
 lut[1]=0x12;lut[2]=0x34;lut[3]=0x56;
 View in{&pixel,path==3?1u:sourceStride},out{boot.data(),length};
 View *bootMapping=&out,*source=&in;
 struct {unsigned v_rowBytes;} video={4*width};
 constexpr int kIOReturnBadArgument=1,request=0;
'''+scaled+r'''
 assert(scaledOut==(path==0?slot.data():boot.data()) && scaledBytes==length);
}
'''+converter+queue+r'''
int main(){
 exerciseQueue();
 for(path=0;path<4;path++)for(bool half:{false,true}){
   commit=booted=bad=0;
   std::fill(boot.begin(),boot.end(),guard);
   std::fill(slot.begin(),slot.end(),guard);
   exerciseScale(half);
   assert(commit==(path<2) && booted==(path==1 || path==2) && bad==(path==3));
   assert(unchanged(boot)==(path==0 || path==3) && unchanged(slot)==(path>=2));
 }
 std::fill_n(lut,32768,0);
 Memory m;
 const char *expected[]={"unwired","no-key","busy","unknown","fallback","pending","no-match"};
 for(mode=0;mode<7;mode++){
   gen.clear();sample(&m);
   assert(!locked && !active && src.find(expected[mode])!=std::string::npos);
   if(mode<4)assert(gen.empty());
   else assert(gen.find("epoch=2 gen=3 sub=9 hw=8 sw=7 reset=0")!=std::string::npos);
 }
 assert(calls==5);
 mode=6;
 for(int i=8;i<=300;i++){offline=i==9 || i>256;sample(&m);}
 assert(!active && !locked && calls==12);
 assert(last.find("MARK IRQ 256")==0 && last.size()==92);
 assert(!retries && captures==300);
 for(mode=0;mode<=7;++mode){
   ringPair=11ull|(17ull<<32);
   writerDone=false;
   int before=captures,attempts=retries;
   sample(&m);
   assert(captures==before+1 && !active && !locked);
   if(mode==6){assert(source && !timedKickDeferred && retries==attempts);continue;}
   assert(retries==attempts+1 && timedKickDeferred && !source && hesDeferredRings==ringPair);
   ringPair=0x9900000077ull; // unrelated work must not extend the wait
   timedKickDeferred=false;source=1;sample(&m);
   assert(captures==before+1 && timedKickDeferred && !source);
   timedKickDeferred=false;source=1;writerDone=true;sample(&m);
   assert(captures==before+1 && retries==attempts+3 && !timedKickDeferred && source && !hesDeferredRings);
 }
 assert(arms==14);
 const unsigned w=1440,h=2304,pitch=w+16;
 std::vector<uint64_t> buf(pitch*h,~0ULL);
 std::vector<uint32_t> x(pitch*h,0xabadcafe),y=x;
 for(unsigned row=0;row<h;row++)std::fill_n(&buf[row*pitch],w,0);
 unsigned raw,alpha,lit,bounds[4]={};
 auto test=[&](unsigned id){
   assert(convertHalfRows(x.data(),x.size()*4,pitch*4,buf.data(),buf.size()*8,pitch*8,w,h));
   assert(hesAuditHalfRows(y.data(),y.size()*4,pitch*4,buf.data(),buf.size()*8,pitch*8,w,h,id,raw,alpha,lit,bounds));
   assert(x==y && y[w]==0xabadcafe);
 };
 test(1);assert(last=="MARK PIX 1 raw=0 alpha=0 lit=0 peak=0 pitch=11648");
 assert(!raw && !alpha && !lit && box.empty());
 lut[0x3c00]=255;
 buf[0]=0x3c00000000000000ULL;
 buf[1]=0x8000800080008000ULL;
 buf[2]=0x0000000000000001ULL;
 buf[(h-1)*pitch+w-1]=0x3c00000000003c00ULL;
 test(2);assert(last=="MARK PIX 2 raw=2 alpha=2 lit=1 peak=255 pitch=11648");
 assert(y[(h-1)*pitch+w-1]==0xffff0000u);
 assert(bounds[0]==1439 && bounds[1]==2303 && bounds[2]==1439 && bounds[3]==2303);
 assert(box=="MARK BOX 2 xy=1439,2303-1439,2303 rgb=ff0000 other=0");
 buf[10*pitch+55]=0x3c000000ULL;
 buf[17*pitch+3]=0x3c000000ULL;
 test(3);assert(box=="MARK BOX 3 xy=3,10-1439,2303 rgb=00ff00 other=1");
 buf[10*pitch+55]=buf[17*pitch+3]=0;
 box.clear();last.clear();test(0);assert(bounds[0]==1439 && bounds[1]==2303);assert(box.empty());assert(last.empty() && raw==2 && alpha==2 && lit==1);
 assert(!ticks && rows.empty());
 assert(convertHalfRows(x.data(),x.size()*4,pitch*4,buf.data(),buf.size()*8,pitch*8,w,h,33));
 assert(rows=="MARK ROWS 33 audit=0 us=17/17");
 assert(hesAuditHalfRows(y.data(),y.size()*4,pitch*4,buf.data(),buf.size()*8,pitch*8,w,h,32,raw,alpha,lit,bounds,32));
 assert(rows=="MARK ROWS 32 audit=1 us=17/17" && x==y && ticks==102000);
 assert(!hesAuditHalfRows(y.data(),y.size()*4,pitch*4,buf.data(),8,pitch*8,w,h,3,raw,alpha,lit,bounds));
}
'''
with tempfile.TemporaryDirectory() as tmp:
    exe=Path(tmp)/'test'
    subprocess.run(['clang++','-std=c++17','-O1','-Wall','-Werror','-fsanitize=address,undefined',
                    '-fno-sanitize-recover=all','-I',local.parents[1]/'upstream/drivers/GopFramebuffer',
                    '-x','c++','-','-o',exe],input=code,text=True,check=True)
    subprocess.run([exe],check=True)
print('Surface query, dual-ring retry, 512 queued swaps, cancellation and 8 scaled presentation cases passed')
