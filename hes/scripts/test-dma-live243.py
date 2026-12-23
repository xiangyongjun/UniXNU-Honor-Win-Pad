"""Exercise the actual patched D243 XNU observation hooks with a synthetic display."""
from pathlib import Path
import tempfile,subprocess
src=Path('upstream/out/hes/macos-27.3-26C5035r/hes_macos/tree/.cache/xnu-work/iokit/Kernel/IODMACommand.cpp').read_text()
body=src[src.index('extern "C" unsigned hes_caller243(void);'):]
assert 'hes_dma_sink243' in body
test=r'''
#include "checkpoint243.h"
#include <cassert>
#include <vector>
#include <thread>
using UInt32=uint32_t;
using UInt64=uint64_t;
''' +body+r'''
unsigned mark,value;
void control(unsigned n,unsigned v){mark=n;value=v;}
unsigned base=0;
unsigned hes_caller243(){return base;}
Checkpoint243 screen;
void draw(unsigned n,unsigned v){screen.dma(n,v);}
void *addr(unsigned off){return (void*)((uintptr_t)&hes_caller243+base+off+4);}
int main(){
 std::vector<uint32_t> pixels(panelW*panelH),expected=pixels;
 screen.open(pixels.data());
 hes_dma_sink243(draw);
 hes_dma_record243(addr(0xb8),0xb8,1);
 base=0xfef6f360;
 hes_dma_record243(addr(0xbc),0xb8,1);
 hes_reg_mark243(addr(0x774),0x778,2);
 // prepareControlTRBs calls the same segment API outside the event filter.
 for(unsigned bits:{2u,4u,8u})hes_reg_mark243(addr(0u-0x1cb18u),0x778,bits);
 assert((hes_regs243()&0xffffffu)==0);
 screen.dma(0,0);screen.dma(16,0);
 assert(screen.dmaSeen==0 && pixels==expected);
 for(unsigned i=1;i<=5;++i){
   unsigned off=i<=2?0xb8:0x15c;
   hes_dma_record243(addr(off),off,i);
   assert(screen.dmaSeen==(2u<<i)-2);
 }
 hes_dma_record243(addr(0x190),0x190,0);
 assert(hes_dma243()==0x68000000);
 hes_dma_record243(addr(0x190),0x190,0xe00002bd);
 assert(screen.dmaSeen==255);
 assert(hes_dma243()==0x68000000);
 unsigned offsets[]={0x710,0x778,0x778,0x778,0x1160,0x1160,0x1160,0x119c};
 for(unsigned i=0;i<8;++i){
   hes_reg_mark243(addr(offsets[i]),offsets[i],(1u<<i)|(i==3?0xabcd00:0));
   assert(screen.dmaSeen==(1u<<(9+i))-1);
 }
 assert(hes_regs243()==0xd6abcdff);
 cardText(expected.data(),panelW,85,397,"702BD",6,0xffffbd4a);
 for(unsigned i=1;i<=15;i++){
   char label[]={"0123456789ABCDEF"[i],0};
   cardText(expected.data(),panelW,85+38*(i-1),430,label,8,
            (i==1||i==3||i==7||i==11||i==14)?0xffffbd4a:0xff68fff0);
 }
 assert(pixels==expected);
 screen.dmaSeen=0;
 hes_dma_sink243(nullptr);
 hes_dma_record243(addr(0xb8),0xb8,1);
 assert(!screen.dmaSeen);
 hes_dma_sink243(draw);
 std::thread threads[4];
 for(auto &t:threads)t=std::thread([](){for(unsigned i=15;i>0;i--)screen.dma(i,0x1234);});
 for(auto &t:threads)t.join();
 assert(screen.dmaSeen==65535);
 hes_dma_sink243(control);
 assert(!hesControlSegment243(addr(0x778)));
 assert(hesControlSegment243(addr(0u-0x1ccb8u)) && mark==16 && value==0xce01);
 assert(!hesControlSegment243(addr(0u-0x1cb18u)));
 UInt32 count=1;
 for(UInt64 length:{0u,7u,8u,4096u,8191u,8192u}){
   UInt64 seg[]={0x100400000ull,length};
   hesControlResult243(0,seg,&count);
   assert(mark==17 && value==(0x3000|(length>2047?2047:length)));
 }
 UInt64 zero[]={0,16};hesControlResult243(0,zero,&count);assert(value==0x2010);
 zero[0]=3;hesControlResult243(0,zero,&count);assert(value==0x3810);
 hesControlResult243(0xe00002bd,nullptr,nullptr);assert(value==0x82bd);
 count=0;hesControlResult243(0,&count,&count);assert(value==0x4000);
 count=2;hesControlResult243(0,&count,&count);assert(value==0x4000);
 screen.close();screen.dmaSeen=0;screen.dma(2,0);assert(!screen.dmaSeen);
}
'''
with tempfile.TemporaryDirectory() as tmp:
    exe=tmp+'/dma'
    subprocess.run(['xcrun','clang++','-std=c++17','-fsanitize=address,undefined','-Ihes/display',
                    '-x','c++','-','-o',exe],input=test,text=True,check=True)
    subprocess.run([exe],check=True)
print('CA patched DMA callbacks, 15 cells, first error, concurrency and inactive sink passed')
