"""Run the compiled HES observer fragment with synthetic, non-device data."""
from pathlib import Path
from tempfile import TemporaryDirectory
import runpy, subprocess
here=Path(__file__).resolve().parent
report=runpy.run_path(str(here/'frame-report.py'))['report']
src=(here.parents[1]/'private/gpu/NativeAdrenoPublish.cpp').read_text()
submit=(here.parents[1]/'private/gpu/NativeAdrenoSubmit.cpp').read_text()
pm4=here.parents[1]/'upstream/kits/AdrenoPM4'
summary=(here.parent/'gpu/ib_summary.inc').read_text()
assert summary in submit and submit.count('hes_ib.feed(at,chunk,take)')==1
observer=submit[submit.index(summary):submit.index('static void findIb2(')]
start=src.index('            if(recovery<=3) {')
fragment=src[start:src.index('            if(record) {',start)]
harness=r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "AdrenoPM4.h"
''' + observer + r'''
struct Submit { unsigned deadReason(){return 0;} } submit;
struct { Submit *submit; void *restart; } g{&submit,nullptr};
volatile uint32_t native_adreno_stall[24],native_adreno_stall_mem[59],hes_ring_bounds[4][6];
volatile uint32_t hes_fault_status,native_adreno_stall_capture_status;
volatile unsigned hes_stall_ts[3]={1,9,8};
unsigned count=0;
extern "C" void hes_record(const char *s){
    assert(strlen(s)<95 && !strstr(s,"d00dfeed"));
    printf("1 tick=1 #critical-%u %s\n",++count,s);
}
void sample(unsigned recovery){
''' + fragment + r'''
}
int main(){
    for(auto &v:native_adreno_stall)v=0xffffffff;
    for(auto i:{10,11,13,14,17,20})native_adreno_stall[i+2]=0xd00dfeed;
    native_adreno_stall_mem[1]=native_adreno_stall_mem[2]=0xd00dfeed;
    native_adreno_stall_mem[0]=0x400;native_adreno_stall_mem[3]=0x27;
    native_adreno_stall[0]=9;native_adreno_stall[10]=0x17;native_adreno_stall[18]=0x50;
    uint32_t b[6]={9,0x12,0x39,0x44,0x63,5};
    for(int i=0;i<6;++i)hes_ring_bounds[3][i]=b[i];
    sample(1);assert(count==6);
    sample(2);assert(count==7);
    native_adreno_stall_capture_status=1;
    sample(3);assert(count==8);
    sample(4);assert(count==8);
    hes_stall_ts[0]=0;
    native_adreno_stall_capture_status=0;native_adreno_stall[0]=10;
    sample(3);assert(count==12);
    // A payload that looks like a blit must not be decoded as one.
    uint32_t ib[10]={};
    assert(!AdrenoPM4Type4(0x9200,1,&ib[0]));
    assert(!AdrenoPM4Type7(0x2c,0,&ib[1]));
    const unsigned ops[]={0x38,0x2c,0x33,0x41,0x3f,0x26,0x46,0x10};
    for(unsigned i=0;i<8;i++)assert(!AdrenoPM4Type7(ops[i],0,&ib[i+2]));
    hes_ib={10,0,0,1};
    hes_ib.feed(0,ib,1);hes_ib.feed(4,ib+4,6);
    assert(hes_ib.status==1 && hes_ib.seen==1);
    hes_ib.feed(1,ib+1,9);assert(!hes_ib.status);
    hes_ib_report(1);
    uint32_t sync[9]={};
    assert(!AdrenoPM4Type7(0x46,1,&sync[0]));sync[1]=0x21;
    assert(!AdrenoPM4Type7(0x12,0,&sync[2]));
    assert(!AdrenoPM4Type7(0x26,0,&sync[3]));
    assert(!AdrenoPM4Type7(0x17,1,&sync[4]));sync[5]=0x80000003;
    assert(!AdrenoPM4Type7(0x46,2,&sync[6]));sync[7]=0x18;sync[8]=0x21;
    hes_ib={9,0,0,1};hes_ib.cpu=1;
    for(unsigned j=0;j<9;++j)hes_ib.feed(j,sync+j,1);
    assert(!hes_ib.status && !strcmp(hes_ib.events(),"CMWTd"));
    assert(hes_ib.thread_count==1 && hes_ib.last_thread==0x80000003);
    hes_ib_report(3);
    // A register run crossing the chunk boundary and a lookalike data word.
    uint32_t cache[10]={};
    assert(!AdrenoPM4Type4(0x88e4,3,&cache[0]));
    cache[1]=0x12345678;cache[2]=0xced00ff0;cache[3]=0x12345678;
    assert(!AdrenoPM4Type7(0x10,1,&cache[4]));cache[5]=0xced00ff0;
    assert(!AdrenoPM4Type4(0x88e5,1,&cache[6]));cache[7]=0x12345678;
    cache[8]=cache[6];cache[9]=0x12345678;
    hes_ib={10,0,0,1};
    for(unsigned j=0;j<10;++j)hes_ib.feed(j,cache+j,1);
    assert(!hes_ib.status && hes_ib.ccu840==1 && hes_ib.ccu_other==2);
    hes_ib={1,0,0,1};hes_ib.feed(0,ib,1);assert(hes_ib.status==2);
    ib[0]^=1u<<27;hes_ib={10,0,0,1};hes_ib.feed(0,ib,10);assert(hes_ib.status==2);
    hes_ib={10000,0,0,1};
    for(unsigned i=0;i<9000;i++)hes_ib.feed(i,ib+9,1);
    assert(hes_ib.status==3 && hes_ib.seen==8192);
}
'''
with TemporaryDirectory() as d:
    test=Path(d)/'test'
    subprocess.run(['clang','-fsanitize=address,undefined','-c',pm4/'AdrenoPM4.c','-o',Path(d)/'pm4.o'],check=True)
    subprocess.run(['clang++','-std=c++17','-include','initializer_list','-fsanitize=address,undefined','-I',pm4,Path(d)/'pm4.o',
                    '-x','c++','-','-o',test],input=harness,text=True,check=True)
    log=subprocess.check_output([test],text=True).splitlines()
    result=list(report(log))
    assert len([r for r in result if '读指针' in r])==1
    assert any('BR 读指针在前导，BV 读指针在收尾' in r for r in result)
    assert 'MMU 1 st=0 fsr=400 syn=27' in result
    assert [x for x in result if x.startswith('TS ')]==['TS 1 f=9 bv=9 final=8']
    assert 'IB 1 st=0 words=a/a draw=1 blit=1 cs=2 ib=1 wfi=1 ev=1' in result
    assert 'IBREAD 3 cpu=1 rc=0 tail=CMWTd' in result
    assert 'RING 1 rp=17/50 wp=ffffffff br=ffffffff/ffffffff bv=ffffffff/ffffffff' in result
print('Gen8 synthetic snapshot: capture errors, matching, redaction, lengths and frame report passed')
