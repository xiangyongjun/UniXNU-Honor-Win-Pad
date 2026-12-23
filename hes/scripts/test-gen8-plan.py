"""Exercise the staged HES observer and plan handoff with synthetic CPU buffers."""
from pathlib import Path
import subprocess, tempfile, sys
root=Path(__file__).resolve().parents[2]
gpu=root/'private/gpu'
submit=(gpu/'NativeAdrenoSubmit.cpp').read_text()
client=(gpu/'NativeAdrenoUserClient.cpp').read_text()
assert 'submit_->nextIsCompositor(isRenderServer());' in client
start=submit.index('    if(number<=16 || !(number&255)')
observe=submit[start:submit.index('    status=preemption()?target->submitFramed(',start)]
if '--source' in sys.argv:
    recipe=(root/'hes/gpu/archive.py').read_text()
    begin=recipe.index("    if(number<=16 || !(number&255)")
    observe=recipe[begin:recipe.index("'''+issue)",begin)]
power=(gpu/'src/IcelandGpuPower.cpp').read_text()
plan=power[power.index('static unsigned hesCuts'):power.index('extern "C" bool hesGmuSubmit')]
key=power[power.index('    bool split=trace'):power.index('    auto rc=r.submit(')]
pub=(gpu/'NativeAdrenoPublish.cpp').read_text()
row=pub[pub.index('            unsigned row=4;'):pub.index('            core->setStatsSlot(row);')]
extra = ""
if 'MARK GMU mrt' in observe:
    extra = r"""
    for(unsigned n:{9u,17u,24u,128u,136u,256u})for(bool ws:{false,true}){
        Vm v;
        uint32_t h;
        assert(!AdrenoPM4Type7(0x10,1711,&h));
        v.data.resize(1712);v.data[0]=h;
        issue(&v,ws,1712,false,n);
        assert(v.calls==(ws && (n==9 || n==24 || n==128)?2u:0u));
    }
    """
code=r'''
#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <vector>
#include "AdrenoPM4.h"
#include "ib_summary.inc"
bool detailedTrace=true;
bool hesGmuDrawTrace(){return detailedTrace;}
void hes_record(const char*){}
void hesGmuSaveSequence(const char*){}
struct Buffer{unsigned handle;uint64_t iova;};
struct Vm{
 std::vector<uint32_t> data;
 unsigned calls=0,fail=0;
 unsigned headWords(unsigned h,uint64_t va,uint32_t *dst,unsigned n){
  assert(h==7 && va==0xfffFF000ull+calls*4096ull && n<=1024);
  assert(1024*calls+n<=data.size());
  if(++calls==fail)return 55;
  memcpy(dst,data.data()+1024*(calls-1),4*n);return 0;
 }
};
'''+plan+r'''
unsigned issue(Vm *vm_,bool is_ws,unsigned dw,bool oldGate=false,unsigned number=4){
 Buffer buffers[]={{7,0xfffff000ull}};
 unsigned count=1,trace=4;
 uint32_t words[]={0x70bf8003,0xfffff000,0,dw};
if(!oldGate || (is_ws && dw<=1024)){
'''+observe+'}\n if(number!=4)return 0;\n'+key+r'''
 assert(split==(why==0));return why;
}
struct {bool rows[4];} g{};
unsigned openRow(bool server){
'''+row+r'''
 return row;
}
int main(){
'''+extra+r'''
 assert(openRow(true)==0);
 unsigned second=openRow(true);
 assert(second==4);
 assert(openRow(false)==1);
 for(unsigned dw:{820u,1024u,1025u,8192u,8193u}){
  Vm v;
  auto packet=[&](unsigned op,unsigned count,unsigned value){
   uint32_t h;assert(!AdrenoPM4Type7(op,count,&h));v.data.push_back(h);
   v.data.insert(v.data.end(),count,value);
  };
  if(dw==820){
   // Shape from TfHlVC, synthetic payloads. Offsets in the summary are one-based.
   packet(0x17,1,0x08000001);packet(0x10,662,0);
   packet(0x38,3,0);packet(0x10,51,0);
   packet(0x2c,1,0);packet(0x26,0,0);
   for(int i=0;i<5;++i)packet(0x38,3,0);
   packet(0x2c,1,0);packet(0x10,1780,0);
   assert(v.data.size()==2527);
   detailedTrace=false;
   assert(issue(&v,true,2527)==9 && !v.calls);
   detailedTrace=true;
   assert(issue(&v,true,2527)==0 && v.calls==3);
   unsigned expected[]={665,669,721,723,724};
   assert(!memcmp(hesCuts,expected,sizeof expected));
   auto change=[&](unsigned at,unsigned op,unsigned len,unsigned why){
    auto old=v.data[at];assert(!AdrenoPM4Type7(op,len,&v.data[at]));
    v.calls=0;assert(issue(&v,true,2527)==why);v.data[at]=old;
   };
   change(723,0x13,0,5);
   change(721,0x10,1,1);
   change(724,0x3f,3,1);
   change(669,0x7e,51,0x17e);
   v=Vm{};
  }
  uint32_t reg;assert(!AdrenoPM4Type4(0x88d7,1,&reg));
  v.data={reg,0x62u<<7};
  packet(0x17,1,0x08000001);packet(0x46,1,0x1e);packet(0x26,0,0);
  packet(0x10,dw-18,0);packet(0x38,3,0);packet(0x38,3,0);
  packet(0x26,0,0);packet(0x13,0,0);
  assert(v.data.size()==dw);
  assert(issue(&v,second==0,dw,true)==9 && v.calls==0);
  if(dw>1024)assert(issue(&v,true,dw,true)==9 && v.calls==0);
  assert(issue(&v,second==0,dw)==12 && v.calls==0);
  if(dw==820)puts("second render client: legacy row hint false; role true");
  if(dw>8192){assert(issue(&v,true,dw)==11 && !v.calls);continue;}
  assert(issue(&v,true,dw)==0 && v.calls==(dw+1023)/1024);
  assert(hesCuts[0]==7 && hesCuts[1]==dw-10 && hesCuts[4]==dw-1);
  v.fail=v.calls;v.calls=0;assert(issue(&v,true,dw)==8);
 }
 puts("staged observer: role, length, chunk failure, cut offsets and handoff passed");
}
'''
with tempfile.TemporaryDirectory() as d:
    pm=root/'upstream/kits/AdrenoPM4'
    flags=['-fsanitize=address,undefined']
    subprocess.run(['clang',*flags,'-c',pm/'AdrenoPM4.c','-o',d+'/pm.o'],check=True)
    subprocess.run(['clang++','-std=c++17',*flags,'-I'+str(pm),'-I'+str(root/'hes/gpu'),d+'/pm.o','-x','c++','-','-o',d+'/test'],input=code,text=True,check=True)
    subprocess.run([d+'/test'],check=True)
