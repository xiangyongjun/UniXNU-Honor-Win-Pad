"""Exercise the actual HES driver with a fake IOKit, MMIO and panel clock."""
from pathlib import Path
import subprocess, tempfile
display=Path(__file__).resolve().parents[1]/'display'
src=(display/'HesDpu.cpp').read_text()
pre=r'''
#include <cstdio>
#include <cassert>
#include <cstring>
#include <cstdlib>
#include <map>
#include <string>
#include "HesDpuPolicy.h"
using namespace hesdpu;
using IOOptionBits=unsigned;
using IOByteCount=size_t;
constexpr int kernel_task=0,kIOMemoryPhysicallyContiguous=1,kIODirectionInOut=2,kIOReturnSuccess=0,kIOMemoryMapperNone=0;
struct IOMemoryMap{};
struct OSObject{
    int refs=1;
    void retain(){++refs;}
    void release(){assert(refs>0);--refs;}
};
static uint64_t pool=0x100000000ull;
struct IOMemoryDescriptor:OSObject{
    int pins=0;
    unsigned queries=0,run=0;
    uint64_t pa=(pool+=0x2000000);
    size_t length=Bytes;
    int prepare(){++pins;return 0;}
    void complete(){assert(pins>0);--pins;}
    size_t getLength(){return length;}
    uint64_t getPhysicalSegment(size_t off,size_t *len,int){
        assert(pins && off<length);*len=length-off;
        ++queries;
        if(!run)return pa+off;
        if(*len>run)*len=run;
        return pa+off+(off/run)*4096;
    }
};
struct IOBufferMemoryDescriptor:IOMemoryDescriptor{
    void *data;
    void *getBytesNoCopy(){return data;}
    static IOBufferMemoryDescriptor *inTaskWithOptions(int,int,size_t n,int){
        auto s=new IOBufferMemoryDescriptor;
        s->length=n;s->data=calloc(1,n);return s;
    }
    static IOBufferMemoryDescriptor *inTaskWithPhysicalMask(int,int,size_t n,uint64_t){
        return inTaskWithOptions(0,0,n,0);
    }
};
static std::map<uintptr_t,unsigned> regs;
constexpr uintptr_t M=0x9800000,S=0x15000000,C=S+5*4096,F=M+Dsi[0]+0xac,T=M+Dsi[0]+0x214;
static unsigned mode=3,writes,freeze,formatWrites,flushes;
static bool busy,stall,skipSecond,stopAfterFirst;
static unsigned samples;
void IOSleep(unsigned){
    if(freeze){--freeze;return;}
    ++samples;
    if(!(skipSecond && samples==2) && !(stopAfterFirst && samples>1))++regs[F];
    regs[T]+=320000;
    if(!stall)regs[M+Flush]=0;
}
void IODelay(unsigned){}
void IOLog(const char*,...){}
extern "C" void hes_record(const char*){}
extern "C" { uintptr_t hes_panic_bgra; }
extern "C" bool native_adreno_both_rings_fences(unsigned*a,unsigned*b,unsigned*c,unsigned*d){
    *a=2;*b=busy?1:2;*c=*d=1;return true;
}
bool PE_parse_boot_argn(const char*,unsigned*v,size_t){*v=mode;return true;}
'''
mock=r'''
bool mapMmio(MapWin &w,uint64_t pa,uint64_t){w.va=pa;return true;}
unsigned rd(uintptr_t b,unsigned o){return regs[b+o];}
void wr(uintptr_t b,unsigned o,unsigned v){
    if(b==M && o==Flush){
        ++flushes;
        assert(v==0x20003);
        for(unsigned off:{0u,4u,0x4cu,0x5cu})
            assert(regs[M+Vig[0]+off]==regs[M+Vig[1]+off]);
    } else if(b!=C){
        assert(b==M+Vig[0] || b==M+Vig[1]);
        assert(o==0 || o==4 || o==0x4c || o==0x5c);
        if(o!=0x4c)++formatWrites;
    }
    ++writes;regs[b+o]=v;
}
void cleanRange(uintptr_t,size_t){}
'''
tests=r'''
int main(int argc,char **argv){
    assert(argc==2);
    std::string arg(argv[1]);
    assert(ready(~0u,0) && !ready(1,~0u) && advances(~1u,1));
    assert(!validPage(Panel) && !validPage(1ull<<40) && !validPage(1));
    Pipe pipes[4]={};
    for(unsigned i=0;i<4;i++)pipes[i]={Panel,Stride,H<<16|360,360*i};
    assert(layout(pipes,Panel)==0x60007);
    pipes[3].xy++;assert(!layout(pipes,Panel));
    for(unsigned hz:{60,90,120,165,185,240}){
        Edge clock;
        unsigned sent=0,prev=0;
        for(unsigned tick=1;tick<=960;tick++){
            unsigned value=(tick*hz/960)*320000u;
            if(clock.poll(value,tick,16,true)){
                assert(value!=prev && !clock.disabled);
                prev=value;sent++;
            }
        }
        assert(sent>=40 && sent<=65);
    }
    Edge e;
    assert(!e.poll(1,1,100) && !e.poll(2,40,100) && !e.poll(2,92,100));
    assert(e.poll(3,101,100) && !e.poll(6,5000,100) && e.poll(7,5100,100));
    for(bool stamp:{false,true}){
        Edge blocked;
        unsigned count=0xfff00000u;
        uint64_t now=0;
        assert(!blocked.poll(count,now,100,stamp));
        for(unsigned i=0;i<500;i++){
            const unsigned gap=2+i%4;
            count+=gap*(stamp?320000:1);
            now+=gap*100;
            assert(blocked.poll(count,now,100,stamp) && !blocked.disabled);
            assert(!blocked.poll(count,now+1,100,stamp));
        }
        assert(!blocked.poll(count-1,now+100,100,stamp));
        assert(!blocked.poll(count,now+200,100,stamp));
        assert(blocked.poll(count,now+300,100,stamp) && blocked.disabled);
    }
    for(unsigned i=0;i<2;i++){
        auto v=M+Vig[i];regs[v]=0x237ff;regs[v+4]=0x03020001;regs[v+8]=0x80000000;regs[v+0x4c]=Panel;regs[v+0x14]=H<<16|720;
        regs[v+0x18]=720*i;regs[v+0x5c]=Stride;
    }
    regs[S+0x20]=2;regs[S+0x24]=8;regs[S+0x800]=0x80020800;
    regs[S+0xc00]=3;regs[S+4096+12]=1<<16;regs[S+4096+0x80c]=1;
    if(arg=="probe")mode=1;
    if(arg=="legacy")mode=2;
    if(arg=="compressed")regs[M+Vig[1]+8]|=1;
    if(arg=="weird")regs[M+Vig[1]]=0xc00237ff;
    if(arg=="unpack")regs[M+Vig[1]+4]=0;
    if(arg=="stride")regs[M+Vig[1]+0x5c]++;
    if(arg=="unknown")regs[S+0x800]=0;
    if(arg=="shared"){regs[S+0x804]=0x80000801;regs[S+0xc04]=3;}
    if(arg=="overlap")regs[S+0x804]=0x80000800;
    if(arg=="secure")regs[S+0x800]=0x80030800;
    if(arg=="stage1")regs[C]=1;
    if(arg=="va32")regs[S+4096+0x80c]=0;
    if(arg=="noedge")freeze=2;
    skipSecond=arg=="onegap";
    stopAfterFirst=arg=="onethenstuck";
    if(arg=="fault")regs[C+0x58]=2;
    if(arg=="range")regs[S+0x24]=0xf0000008;
    if(arg=="flush"){regs[M+Flush]=1;stall=true;}
    hes_dpu_start(Panel,W,H+(arg=="height"),Stride);
    if(!gDpu.live){
        assert(!writes && !hes_dpu_target());
        assert(arg=="height" || arg=="probe" || arg=="stride" || arg=="unknown" || arg=="shared" ||
               arg=="overlap" || arg=="secure" || arg=="stage1" || arg=="va32" || arg=="noedge" ||
               arg=="fault" || arg=="range" || arg=="flush" || arg=="onethenstuck");
        return 0;
    }
    assert(gDpu.flushMask==0x20003 && te && counter);
    assert(ptTable(67)[Pages-1]==leafEntry(Panel+Bytes-4096));
    assert(hes_dpu_sync(10,100)==1);IOSleep(1);assert(hes_dpu_sync(110,100)==2);
    for(int n=1;n<=3;n++)hes_dpu_sync(110+n*100,100);
    assert(!te && !edge.disabled);
    for(int n=1;n<=4;n++)hes_dpu_sync(410+n*100,100);
    assert(edge.disabled);
    OSObject obj[3];IOMemoryDescriptor fp[3];
    for(auto &buf:fp)buf.length=HalfBytes;
    busy=true;assert(!hes_dpu_rgba16(obj,fp) && !hes_dpu_bgra(obj,fp));busy=false;
    if(arg=="reuse" || arg=="wrapper"){
        assert(hes_dpu_rgba16(obj,fp) && fp->queries==1);
        for(unsigned k=0;k<12;k++){
            assert(!hes_dpu_rgba16(obj+(arg=="wrapper"),fp));
            assert(hes_dpu_commit(hes_dpu_target()) && !wide);
            assert(front==addr(k%2) && formatWrites==12 && !allowHalf);
        }
        assert(owns(front) && fp->queries==1 && fp->pins==1);
        assert(!hes_dpu_rgba16(obj+1,fp+1) && !wide && !fp[1].pins);
        assert(!hes_dpu_rgba16(obj,fp) && !wide && owns(front));
        assert(hes_dpu_bgra(obj+1,fp+1) && !wide && owns(front));
        assert(!hes_dpu_rgba16(obj,fp) && formatWrites==12);
        return 0;
    }
    if(arg=="runs" || arg=="hole"){
        fp->run=13*4096;
        if(arg=="hole"){
            fp->pa=Panel-9*4096;
            assert(!hes_dpu_rgba16(obj,fp) && !fp->pins && !flushes);
            for(unsigned i=0;i<HalfPages;i++)assert(!ptTable(35)[i]);
            return 0;
        }
        assert(hes_dpu_rgba16(obj,fp) && fp->queries==(HalfPages+12)/13);
        for(unsigned i=0;i<HalfPages;i++)
            assert(ptTable(35)[i]==leafEntry(fp->pa+4096ull*(i+i/13)));
        return 0;
    }
    if(arg=="alternate" || arg=="sparse"){
        for(unsigned i=0;i<2;i++){
            assert(hes_dpu_rgba16(obj,fp) && wide);
            auto p=hes_dpu_target();
            assert(p && hes_dpu_commit(p) && !wide);
            if(!i && arg=="sparse")for(unsigned k=0;k<9;k++)assert(hes_dpu_commit(hes_dpu_target()));
        }
        assert(allowHalf==(arg=="sparse"));
        if(!allowHalf){
            unsigned changes=formatWrites;
            for(unsigned k=0;k<20;k++){
                assert(!hes_dpu_rgba16(obj,fp));
                assert(hes_dpu_commit(hes_dpu_target()) && !wide && formatWrites==changes);
            }
        }
        return 0;
    }
    if(arg=="busycopy"){
        assert(hes_dpu_rgba16(obj,fp));
        busy=true;
        auto a=hes_dpu_target();assert(a && front==addr(2) && wide);
        assert(hes_dpu_commit(a) && front==addr(0) && !wide);
        assert(hes_panic_bgra==uintptr_t(a));
        auto b=hes_dpu_target();assert(b && a!=b && front==addr(0));
        assert(hes_dpu_commit(b) && front==addr(1));
        assert(hes_panic_bgra==uintptr_t(b));
        busy=false;
        assert(hes_dpu_rgba16(obj,fp) && wide);
        assert(!hes_panic_bgra);
        return 0;
    }
    if(arg=="legacy" || arg=="compressed" || arg=="weird" || arg=="unpack"){
        assert(!allowHalf && !hes_dpu_rgba16(obj,fp) && !flushes && !fp->pins);
        return 0;
    }
    assert(allowHalf);
    if(arg=="short" || arg=="lastpage"){
        if(arg=="short")fp->length=HalfBytes-1;
        else fp->pa=(1ull<<40)-HalfBytes+4096;
        assert(!hes_dpu_rgba16(obj,fp) && !flushes && !fp->pins);
        for(unsigned i=0;i<HalfPages;i++)assert(!ptTable(35)[i]);
        return 0;
    }
    if(arg=="halfstall" || arg=="halfrecover"){
        stall=arg=="halfstall";freeze=stall?0:50;
        assert(!hes_dpu_rgba16(obj,fp) && !gDpu.live && (regs[C]!=0)==stall);
        assert(fp->pins && flushes==2 && owns(Panel));return 0;
    }
    if(arg=="half" || arg=="mutate"){
        assert(hes_dpu_rgba16(obj,fp) && wide && formatWrites==6 && flushes==1);
        assert(owns(addr(2),true) && regs[M+Vig[0]]==0x23fff && regs[M+Vig[0]+4]==0x03010002);
        assert(regs[M+Vig[1]+0x5c]==11520 && ptTable(35)[HalfPages-1]==leafEntry(fp->pa+HalfBytes-4096));
        assert(!hes_dpu_rgba16(obj,fp) && !hes_dpu_bgra(obj,fp));
        if(arg=="mutate"){
            regs[M+Vig[1]+4]=0;
            assert(!hes_dpu_rgba16(obj+1,fp+1) && !gDpu.live && flushes==1 && fp->pins);return 0;
        }
        assert(hes_dpu_rgba16(obj+1,fp+1) && formatWrites==6 && flushes==2);
        assert(hes_dpu_rgba16(obj,fp) && formatWrites==6 && flushes==3);
        fp[2].length=Bytes;
        assert(hes_dpu_bgra(obj+2,fp+2) && !wide && owns(addr(3)) && formatWrites==12);
        assert(!ptTable(51)[Pages] && !ptTable(51)[HalfPages-1] && !fp[1].pins);
        assert(hes_dpu_rgba16(obj,fp) && wide);
        hes_dpu_boot();assert(owns(Panel) && !wide && formatWrites==24 && flushes==6);
        return 0;
    }
    auto a=hes_dpu_target();assert(a);
    if(arg=="tlb"){
        regs[C+0x7f4]=1;
        OSObject surface;IOMemoryDescriptor mem;
        assert(!hes_dpu_bgra(&surface,&mem) && !gDpu.live && mem.pins==1 && mem.refs==2);
        return 0;
    }
    if(arg=="lost"){
        regs[M+Vig[0]+0x4c]=123;auto before=writes;
        assert(!hes_dpu_commit(a) && !gDpu.live && before==writes);return 0;
    }
    if(arg=="stall" || arg=="recover"){
        stall=arg=="stall";freeze=stall?0:50;
        assert(!hes_dpu_commit(a) && !gDpu.live && (regs[C]!=0)==stall);
        assert(slots[0].memory->pins==1);return 0;
    }
    assert(arg=="flip" || arg=="onegap");
    assert(hes_dpu_commit(a) && front==addr(0) && !hes_dpu_commit(a));
    auto b=hes_dpu_target();assert(b && a!=b && hes_dpu_commit(b));
    assert(hes_dpu_target()==a && hes_dpu_commit(a));
    assert(hes_panic_bgra==uintptr_t(a));
    assert(hes_dpu_front()==0);
    OSObject surface[4];IOMemoryDescriptor mem[4];
    mem[3].pa=Panel;
    assert(!hes_dpu_bgra(surface+3,mem+3) && !mem[3].pins);
    for(int i=0;i<3;i++){
        assert(hes_dpu_bgra(surface+i,mem+i) && mem[i].pins==1);
        assert(hes_dpu_front()>=2 && hes_dpu_front()<4);
        assert(!hes_panic_bgra);
        assert(!hes_dpu_bgra(surface+i,mem+i));
        assert(ptTable(3+16*(2+i%2))[0]==leafEntry(mem[i].pa));
    }
    assert(mem[0].pins==0 && surface[0].refs==1 && mem[1].pins==1 && flips==6);
    hes_dpu_boot();assert(front==Panel && regs[M+Vig[1]+0x4c]==Panel);
}
'''
code=pre+src[src.index('#include "HesDpuPolicy.h"'):src.index('bool mapMmio')]+mock+src[src.index('struct DpuState'):]+tests
cases='busycopy half mutate short lastpage halfstall halfrecover legacy compressed weird unpack flip height probe stride unknown shared overlap secure stage1 va32 noedge fault range flush tlb lost stall recover'.split()
with tempfile.TemporaryDirectory() as tmp:
    exe=Path(tmp)/'sim'
    subprocess.run(['clang++','-std=c++17','-I',display,'-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-fno-sanitize-recover=all','-x','c++','-','-o',exe],input=code,text=True,check=True)
    cases.extend(['onegap','onethenstuck','alternate','sparse','reuse','wrapper','runs','hole'])
    for case in cases:subprocess.run([exe,case],check=True)
print('HES DPU simulation ASan/UBSan OK',len(cases),'scenarios')
