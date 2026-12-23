#include "occupancy179.h"
#include <cassert>
int main(){
    // HES: CB0 for UFS, CB2 for display. Slot 3 is checked even when invalid.
    for(unsigned mode=0;mode<4;mode++){
        uint32_t g[1024]{};
        g[8]=0x4c017e74;g[9]=0x60000051;g[10]=0x5211;g[0]=0x002d0406;
        g[512]=0x80000060;g[514]=0x80020800;g[770]=2;
        g[515]=0x40;g[771]=0x20003;
        hesufs::Occupancy179 r;
        auto read=[&](unsigned off){assert(off<4096 && !(off&3));return g[off/4];};
        assert(r.sample(read) && r.sample(read));
        assert(r.counts==0x202 && r.banks[0]==5 && !r.banks[1] && !r.banks[2]);
        if(mode==1)g[515]=0;
        if(mode==2)g[771]=0;
        if(mode==3)g[515]|=0x80000000;
        assert(r.sample(read)==(mode==0));
        assert(r.samples==3 && r.failure==(mode==0?0u:mode==1?18u:mode==3?22u:16u));
    }
    for(unsigned mode=0;mode<9;++mode){
        uint32_t g[1024]{};
        g[8]=0x4c017e74;g[9]=0x60000051;g[10]=0x5211;g[0]=0x002d0406;
        g[512]=0x80000060;g[515]=0x40;g[771]=0x20003;
        g[513]=0x80000042;g[769]=80;
        g[514]=0x80000043;g[770]=32;
        g[516]=0x80000044;g[772]=0x10003;
        g[627]=0x80000045;g[883]=0x20003;
        if(mode==1)g[769]=3;
        if(mode==2)g[769]=81;
        if(mode==3)g[513]=0x80020042;
        if(mode==4)g[771]=3;
        if(mode==5)g[768]=1;
        if(mode==6)g[883]=0x30000;
        hesufs::Occupancy179 r;
        auto read=[&](unsigned off){return g[off/4];};
        if(mode>0 && mode<7){
            assert(!r.sample(read) && r.failure);
            assert(!r.sample(read) && r.samples==1);
            continue;
        }
        assert(r.sample(read) && r.banks[0]==1 && r.banks[1]==1 && r.banks[2]==65536);
        assert(r.counts==0x01010305);
        if(mode==7)g[883]=0x20004;
        if(mode==8)g[513]=0;
        if(mode)assert(!r.sample(read) && (r.failure&2));
        else assert(r.sample(read) && r.sample(read) && r.samples==3);
    }
}
