#include "controller_owner.h"
#include <cassert>
using namespace hesufs;
struct Evidence {
    ControllerRecord record{0x1000,2,3,true,true,true,0,0,0,0,0};
    static bool inspect(void *context,ControllerRecord &out){
        out=static_cast<Evidence *>(context)->record;return true;
    }
};
int main(){
    for(unsigned fault=0;fault<16;fault++){
        ControllerOwner c;
        Evidence e;
        auto &r=e.record;
        assert(!c.held() && c.bind(&e,Evidence::inspect,0x1000,2,3));
        unsigned reads=0;
        bool ok=c.quiet([&](unsigned off){
            assert(off==(reads%2?0x78:0x58));
            ++reads;
            switch(fault){
                case 1:r.page+=4096;break;
                case 2:r.owner++;break;
                case 3:r.generation++;break;
                case 4:r.firmwareReleased=false;break;
                case 5:r.lockHeld=false;break;
                case 6:r.exclusive=false;break;
                case 7:r.transfers++;break;
                case 8:r.tasks++;break;
                case 9:r.uic++;break;
                case 10:r.callbacks++;break;
                case 11:r.pendingIrqs++;break;
            }
            return fault==11+reads?1u:0u;
        });
        assert(ok==(fault==0));
        e=Evidence{};
        assert(c.held()==(!fault || fault>6));
        assert(!c.bind(&e,Evidence::inspect,0x1000,2,3));
    }
    for(unsigned loss=1;loss<=4;++loss){
        for(unsigned busy=0;busy<=1;++busy){
            ControllerOwner c;
            Evidence e;
            assert(c.bind(&e,Evidence::inspect,0x1000,2,3));
            unsigned reads=0;
            assert(!c.quiet([&](unsigned){
                if(++reads!=loss)return 0u;
                ++e.record.generation;
                return busy;
            }));
            assert(reads==loss);
            e=Evidence{};
            assert(!c.held());
        }
    }
}
