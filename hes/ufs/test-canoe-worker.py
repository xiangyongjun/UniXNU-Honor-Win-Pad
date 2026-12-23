"""Run the driver's real sampler against a mock mailbox, temperature and XNU clock."""
from pathlib import Path
import subprocess,tempfile
here=Path(__file__).resolve().parent
source=(here.parent/'display/canoe_perf.inc').read_text()
mock=(here/'test-canoe-perf.cpp').read_text().split('int main()')[0]
prefix=r'''
Firmware fw;
unsigned storageFail=0,hes_dock_snapshot[7]{},nextMs=0;
struct { unsigned submittedCommands=0; } canoeIO;
#define HES_STORE_PROBE 1
#define HES_UFS_IDLE_OPP 1
using thread_call_param_t=void *;
using thread_call_t=void (*)(void*,void*);
enum { THREAD_CALL_OPTIONS_ONCE=1,THREAD_CALL_PRIORITY_KERNEL=2 };
thread_call_t thread_call_allocate_with_options(thread_call_t fn,void*,int,int flags){
    assert(flags==THREAD_CALL_OPTIONS_ONCE);return fn;
}
void clock_interval_to_deadline(unsigned ms,unsigned,uint64_t *end){*end=ms;}
void thread_call_enter_delayed(thread_call_t,uint64_t end){nextMs=unsigned(end);}
void thread_call_enter(thread_call_t){nextMs=1;}
unsigned thermal[128]{};
'''
a=source.index('    struct Window')
b=source.index('    thread_call_t task')
c=source.index('    unsigned read(')
d=source.index('    int temperature()')
source=source[:a]+'''    struct Window {
        unsigned *base=nullptr;
        bool open(uint64_t,unsigned){base=thermal;return true;}
        void close(){base=nullptr;}
    } sram,tx,temp[2];
'''+source[b:c]+'''    unsigned read(unsigned off){return fw.read(off);}
    void write(unsigned off,unsigned v){fw.write(off,v);}
    void ring(){fw.ring();}
    void delay(unsigned){}
'''+source[d:]
main=r'''
int main(){
    auto &w=hesPerf;
    w.start();
    auto step=[&](unsigned count){
        canoeIO.submittedCommands+=count;
        w.kick();
        assert(nextMs);
        nextMs=0;
        w.task(&w,nullptr);
        assert(!w.stats[1]);
    };
    thermal[40]=(1u<<21)|650;
    step(1);assert(nextMs==50 && w.stats[2]==2 && fw.level[0]==8);
    unsigned bootRequests=fw.rings;
    for(unsigned i=0;i<4;i++){
        step(0);
        assert(nextMs==50 && w.stats[2]==2 && fw.level[0]==8 && fw.rings==bootRequests);
    }
    step(0);assert(!nextMs && fw.level[0]==2 && fw.level[1]==2);
    step(1);step(0);
    thermal[40]=(1u<<21)|850;
    step(0);assert(!nextMs && fw.level[0]==2 && fw.level[1]==2);
    thermal[40]=(1u<<21)|650;
    step(1);assert(nextMs==50 && w.stats[2]==2);
    hes_dock_snapshot[0]=123;
    step(0);assert(!nextMs && fw.level[0]==2 && fw.level[1]==2);
    step(129);assert(nextMs==5 && fw.level[0]==4 && fw.level[1]==5);
    unsigned requests=fw.rings;
    step(100);assert(fw.rings==requests);
    thermal[40]=(1u<<21)|855;
    step(150);assert(w.stats[2]==0 && fw.level[1]==2);
    thermal[40]=(1u<<21)|720;
    step(150);assert(w.stats[2]==1);
    storageFail=1;
    step(150);assert(fw.level[0]==2 && fw.level[1]==2);
    step(0);assert(!nextMs);
    puts("PDP worker boot, desktop, no duplicate request, temperature and storage failure restore OK");
}
'''
with tempfile.TemporaryDirectory() as tmp:
    file=Path(tmp)/'worker.cpp'
    file.write_text(mock+prefix+source+main)
    subprocess.run(['xcrun','clang++','-std=c++17','-Wall','-Wextra','-Werror',
                    '-fsanitize=address,undefined','-I',here,str(file),'-o',tmp+'/test'],check=True)
    subprocess.run([tmp+'/test'],check=True)
