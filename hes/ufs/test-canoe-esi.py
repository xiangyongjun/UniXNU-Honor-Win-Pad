"""Run the compiled HES ESI setup, arm and disarm with ITS and S1 emulators."""
from pathlib import Path
import subprocess
import tempfile

here=Path(__file__).resolve().parent
board=(here/'test-canoe-s1.cpp').read_text().split('int main()')[0]
its=(here/'test-canoe-its.cpp').read_text().split('int main()')[0]
entry=(here.parent/'display/canoe_io.inc').read_text()
def function(start,stop):
    a=entry.index(start)
    return entry[a:entry.index(stop,a)]

source=board+its+r'''
#define HES_UFS_WIDE 1
#define HES_UFS_S1 1
struct MsiDomain:Board {
    CanoeS1 &s1=d;
    bool attached(){return d.phase()==d.Live;}
};
struct Bus:ItsMock {
    CanoeIts its{};
    unsigned map[3]{},cfg3=0,enabled=0;
    Bus(unsigned f):ItsMock(f,true){}
};
unsigned ml_io_map(unsigned a,unsigned n){assert(n==4096);return a;}
int thread_call_allocate(void (*)(void*,void*),unsigned *p){return p!=nullptr;}
struct Controller {
    MsiDomain hesUfsDomain;
    Bus hesIts;
    static constexpr unsigned hesBatchMode=0x100,original=0xaff0a00;
    struct {
        unsigned mode=0,value=original;
        unsigned load(unsigned a){
            if(a==hesBatchMode)return mode;
            assert(a==0x1d8671c);return value;
        }
    } diskIO;
    struct {
        bool idle=true;
        unsigned op(unsigned q){return 0x1000+q*256;}
        unsigned event=0x100000;
        bool drained(Controller &){return idle;}
    } engine;
    unsigned queueIrqs[2]{},laneWake[2]{},r[2048]{};
    unsigned misses=0,observed=0,irqs=0,irqFailure=0;
    bool signal=true,split=true,interrupts=true,masked=true,dropHigh=false,reject=false;
    explicit Controller(unsigned f=0):hesIts(f){
        r[0x300/4]=1;r[0xe4/4]=6u<<28;
    }
    void enable(){
        assert(hesUfsDomain.prepare() && hesUfsDomain.d.activate(hesUfsDomain));
        diskIO.mode=hesUfsDomain.d.ctl;
    }
    static void notifyLane(void*,void*){}
    bool current(){return !diskIO.mode || hesUfsDomain.d.current(hesUfsDomain);}
    bool held(){return current();}
    unsigned rd(unsigned a){assert(a<sizeof r && !(a&3));return r[a/4];}
    void wr(unsigned a,unsigned v){
        assert(a<sizeof r && !(a&3));
        if(dropHigh && a==0x388)return;
        if(reject && a==0x300 && v==3)return;
        r[a/4]=v;
    }
    void put(unsigned a,unsigned v){assert(a==0x1d8671c);diskIO.value=v;}
    int armcpu_spi_mask(unsigned spi,bool mask){assert(spi==297);masked=mask;return 0;}
''' + function('    bool esiReady','    static void notifyLane') + function(
    '    uint64_t esiAddress','\n#endif\n    // SPI') + function(
    '    bool arm(unsigned','    void wait(unsigned') + function(
    '    bool disarm(unsigned','    static void idle(') + r'''
};
int main(){
    for(unsigned mode=0;mode<12;mode++){
        Controller c(mode==2?12:0);
        auto &d=c.hesUfsDomain;
        if(mode)c.enable();
        if(mode==3)c.dropHigh=true;
        if(mode==4)c.engine.idle=false;
        if(mode==5)c.reject=true;
        if(mode==6)d.timeout=true;
        if(mode==7)c.r[0x384/4]=0x20000000;
        if(mode==8)c.r[0xe4/4]=5u<<28;
        if(mode==11)c.hesIts.blocked=5;
        c.prepareEsi();
        if(mode==6){
            assert(!c.esiReady && d.d.phase()==d.d.Isolated && !c.rd(0x384) && !c.rd(0x388));
            continue;
        }
        if(mode==2 || mode==3 || mode==4 || mode==7 || mode==8 || mode==11){
            assert(!c.esiReady && c.diskIO.value==c.original && !c.rd(0x388));
            assert(c.rd(0x384)==(mode==7?0x20000000:0));
            assert(bool(d.walk(d.d.msiBus))==(mode==3));
            assert(c.arm(2) && !c.masked && !c.esiActive && c.disarm(2) && c.masked);
            continue;
        }
        assert(c.esiReady && c.hesIts.its.stage==7);
        auto addr=(uint64_t(c.rd(0x388))<<32)|c.rd(0x384);
        assert(addr==(mode?d.d.msiBus:CanoeIts::translator));
        if(mode)assert(d.walk(addr)+(addr&4095)==CanoeIts::translator && !d.walk(CanoeIts::translator));
        if(mode==9){
            c.r[0x388/4]=0;
            assert(!c.arm(2) && c.rd(0x300)==1 && !c.hesIts.enabled);
            continue;
        }
        assert(c.arm(2) && c.esiActive==(mode!=5) && c.masked==c.esiActive);
        assert(bool(c.hesIts.enabled)==c.esiActive && c.rd(0x300)==(mode==5?1:3));
        if(mode==10)c.misses=3;
        assert(c.disarm(2) && !c.hesIts.enabled && c.rd(0x300)==1 && c.masked);
        if(mode==10)assert(!c.esiReady && c.arm(2) && !c.masked && c.disarm(2));
    }
    puts("ESI: two target LPIs, 64-bit S1 MSI, SPI fallback, stale address and TLB timeout OK");
}
'''
with tempfile.TemporaryDirectory() as d:
    subprocess.run(['clang++','-std=c++17','-Wall','-Wextra','-Werror','-fsanitize=address,undefined',
                    '-fno-sanitize-recover=all','-I',str(here),'-x','c++','-','-o',d+'/test'],
                   input=source,text=True,check=True)
    subprocess.run([d+'/test'],check=True,timeout=10)
