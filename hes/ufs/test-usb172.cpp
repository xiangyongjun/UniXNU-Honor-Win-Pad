#include "../usb/invalidate172.h"
#include "../usb/preflight172.h"
#include <cassert>
struct Model{
    unsigned id,mode,writes=0,delay=0;
    bool ownsDetached(unsigned b,unsigned sid,unsigned a){
        return b==3 && sid==64 && id==a && !(mode && mode<=4 && writes==mode-1);
    }
    void publishFence(){assert(!writes);}
    bool write64Checked(unsigned off,uint64_t val){
        assert(off==0x600 && writes<2 && val==((uint64_t(id)<<48)|(0xa0000u+writes)));
        ++writes;return mode!=5;
    }
    bool write32Checked(unsigned off,uint32_t val){
        assert(off==0x7f0 && writes==2 && val==~0u);++writes;return mode!=6;
    }
    unsigned contextRead(unsigned off){
        assert(off==0x7f4);
        if(!writes)return mode==7;
        return mode==8?~0u:mode==9 || (mode==10 && delay<7);
    }
    bool waitUs(unsigned n){delay+=n;return true;}
};
int main(){
    for(unsigned id=0;id<=256;id++)for(unsigned mode=0;mode<=10;mode++){
        Model m{id,mode};
        bool ok=hesusb::invalidate172(m,id);
        if(!id || id>255){assert(!ok && !m.writes);continue;}
        assert(ok==(mode==0 || mode==10));
        if(mode>=1 && mode<=4)assert(m.writes==mode-1);
        if(mode==9)assert(m.delay==1023);
    }
    unsigned regs[1024]{};
    regs[0x70c/4]=1u<<22;regs[0x110/4]=0x2000;
    auto read=[&](unsigned off){assert(off<4096 && !(off&3));return regs[off/4];};
    hesusb::Preflight172 p;
    p.sample(read,true);p.sample(read,false);assert(!p.flags);
    regs[0x80c/4]=0x400;p.sample(read,false);assert(p.flags==18);
    regs[0x81c/4]=~0u;p.sample(read,false);assert(p.flags==51);
}
