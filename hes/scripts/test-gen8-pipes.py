"""Run the actual timeout reader against mock registers. Never touch a device."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
code = (root / 'hes/gpu/hwsched_render.inc').read_text()
reader = code[code.index('static char hesDetails'):code.index('static unsigned hesStopState')] + code[code.index('static void hesTimeoutPipes('):code.index('static bool hesGmuResult')]
harness = r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>
struct {unsigned step=9,oob_ok=1;} gM6;
struct {unsigned io_errors=0;} gM7;
struct Port {bool failed=false; bool fault(){return failed;}} port;
Port *hesSchedPort=&port;
enum {IGM_WIN_GMU, IGM_PWR_CLK_STATUS, A840_RBBM_STATUS=0x12,
      A840_RBBM_INT_0_STATUS=0x15,A840_CP_APERTURE_CNTL_HOST=0x81c,
      A840_PIPE_NONE=0,A840_PIPE_BR=1,A840_PIPE_BV=2,
      A840_CP_SQE_STATUS_PIPE=0x8bb,A840_CP_HW_FAULT_STATUS_PIPE=0x8b3};
#define IGM_GMU(x) (x)
uint64_t base=0x302080; unsigned moving=0;
unsigned power=0,selected=0,reads=0,writes=0,fail=0;
std::vector<std::string> loglines;
void hes_record(const char *s){loglines.emplace_back(s);}
int grd(void*,int,int,uint32_t *v){*v=power;return power==4;}
void aperture(unsigned p){++writes; selected=p;}
uint32_t gpuRd(unsigned reg){
    ++reads;
    if(reg==fail)++gM7.io_errors;
    if(reg==0x81c)return selected;
    if(reg==0x12 || reg==0x15)return 0;
    if(reg==0x822 || reg==0x8c0){assert(!selected);return 1;}
    assert(selected==1 || selected==2);
    if(reg==0x900)return uint32_t(base)+(moving?moving++:0);
    if(reg==0x901)return base>>32;
    if(reg==0x8b9)return 2;
    assert(reg==0x902 || reg==0x903 || reg==0x906 || reg==0x8bb || reg==0x8b3);
    return reg==0x903 ? 823 : 0;
}
''' + reader + r'''
int main(){
    for(power=1;power<=4;power++)hesTimeoutPipes();
    power=0;port.failed=true;hesTimeoutPipes();port.failed=false;
    gM6.oob_ok=0;hesTimeoutPipes();gM6.oob_ok=1;
    assert(!reads && !writes && std::string(hesGmuDetail(4))=="PIPE SKIPPED");
    selected=2;hesTimeoutPipes();assert(!writes && selected==2);
    selected=0;fail=0x902;hesTimeoutPipes();assert(writes==2 && !selected);
    fail=0;loglines.clear();hesTimeoutPipes();
    assert(!selected && writes==6 && loglines.size()==6);
    assert(loglines[1].find("pipe=1 left=0 init=337")!=std::string::npos);
    assert(loglines[2]==hesGmuDetail(2) && loglines[4]==hesGmuDetail(3));
    assert(loglines[2].find("part=untracked")!=std::string::npos);
    assert(loglines[3].find("pipe=2 left=0 init=337")!=std::string::npos);
    auto check=[](uint64_t addr,const char *part){
        base=addr;loglines.clear();hesTimeoutPipes(0x302000,0x1302080);
        for(int n:{2,4})assert(loglines[n].find(std::string("part=")+part+" state=2")!=std::string::npos);
        assert(loglines[5]=="MARK GMU bridge=1 context=1");
    };
    check(0x302080,"pre");check(0x3020c0,"post");check(0x1302080,"draw");
    check(0x100302080ull,"unknown");moving=1;check(0x302080,"moving");
    fail=0x901;loglines.clear();hesTimeoutPipes();assert(!selected && loglines.back()=="MARK GMU pipe read error");
}
'''
with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / 'pipes'
    subprocess.run(['clang++','-std=c++17','-fsanitize=address,undefined','-x','c++','-','-o',exe],
                   input=harness,text=True,check=True)
    subprocess.run([exe],check=True)
print('GX guards, aperture ownership, read error restoration and BR/BV counts OK')
