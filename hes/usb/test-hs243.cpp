#include "hs243.h"
#include <cassert>
int main(){
    for(unsigned mode=0;mode<6;mode++){
        uint32_t d[600]{},q[1024]{},g[64]{};
        g[10]=g[11]=g[26]=g[27]=1;
        q[0x810/4]=mode==3?0:0x10000042;
        auto sync=[](){};auto delay=[](){};
        hesusb::Hs243<decltype(sync),decltype(delay)> io{d,q,g,sync,delay};
        unsigned n=0,waits=0;
        unsigned result=io.stablePipe([&](){
            bool ss=(mode==1 || (mode==2 && n%2==0));
            ++n;g[28]=ss?1:0x80000001;
            q[0x830/4]=ss?1<<24:0;
            return mode==4 || (mode==5 && n<=2)?49u:ss?51u:48u;
        },[&](unsigned ms){assert(ms==10);++waits;});
        const unsigned expected[]={48,51,0xd9040030,0xd9030030,0xd9020031,48};
        assert(result==expected[mode] && n==(mode<2?2u:4u) && n==waits+1 && !io.isolated);
    }
    // Simulate a mux change after the write, or a concurrent HS control change.
    for(unsigned race=0;race<2;race++){
        uint32_t d[600]{},q[1024]{},g[64]{};
        d[72]=0x33313130;d[68]=0x102004;d[451]=1u<<22;
        q[0x810/4]=0x10000042;q[0x808/4]=9;
        g[10]=g[11]=g[26]=g[27]=1;g[28]=0x80000001;
        auto sync=[&](){
            if(q[0x810/4]==0x10100042){
                if(race)q[0x810/4]|=1;
                else q[0x808/4]=0;
            }
        };
        auto delay=[](){};
        hesusb::Hs243<decltype(sync),decltype(delay)> io{d,q,g,sync,delay};
        assert(!io.validSession() && io.isolated);
        assert(q[0x810/4]==(race?0x10100043u:0x10000042u));
    }
    for(unsigned mode=0;mode<10;mode++){
        uint32_t d[600]{},q[1024]{},g[64]{},gr[1024]{},cb[1024]{};
        d[72]=0x33313130;d[68]=0x102004;d[451]=0x420004;d[448]=5;
        d[256]=4096;d[257]=1;
        gr[8]=0x4c017e74;gr[9]=0x60000051;gr[10]=0x5211;gr[0]=0x002d0406;
        gr[512]=0x80000060;gr[515]=0x40;gr[771]=0x20003;
        cb[0]=0xe0;cb[22]=0x400;
        q[0x810/4]=1u<<28;
        g[10]=g[11]=g[26]=g[27]=1;g[28]=0x80000001;
        auto sync=[](){};
        auto delay=[](){};
        hesusb::Hs243<decltype(sync),decltype(delay)> io{d,q,g,sync,delay};
        d[515]=0x400;
        if(mode==1)d[449]=0xf00000;
        if(mode==4)cb[0]=0;
        if(mode==5)d[456]=1;
        unsigned polls=0;
        auto rc=io.preflight(gr,cb,[&](unsigned ms){
            if(ms==10){
                if(mode==6)d[515]=0;
                if(mode==7)g[28]=1;
                return;
            }
            if(ms==20){
                assert(d[449]&0x40000000u);
                ++polls;
                if(mode==3)return;
                d[449]&=~0x40000000u;
                if(mode!=8)d[515]=0;
                if(mode==2)d[256]=d[257]=0;
                if(mode==9)d[259]=4;
            }else assert(ms==2 || ms==50);
        },false,true);
        const unsigned expected[]={0,0,0,8,8,7,7,1,8,8};
        assert(rc==expected[mode]);
        assert(polls==(mode==3?10u:(mode<3 || mode>=8?1u:0u)));
        if(mode<3)assert(!d[256] && !d[257] && !d[515]);
        else assert(d[256]==4096 && d[257]==1);
        assert(!q[0x808/4]);
    }
    for(unsigned mode=0;mode<7;mode++){
        uint32_t d[600]{},q[1024]{},g[64]{},gr[1024]{},cb[1024]{};
        d[72]=0x33313130;d[68]=0x102004;d[451]=0x420004;d[448]=5;
        d[256]=4096;d[257]=1;
        gr[8]=0x4c017e74;gr[9]=0x60000051;gr[10]=0x5211;gr[0]=0x002d0406;
        gr[512]=0x80000060;gr[515]=0x40;gr[771]=0x20003;
        cb[0]=0xe0;cb[22]=0x400;
        q[0x810/4]=1u<<28;
        g[10]=g[11]=g[26]=g[27]=1;g[28]=0x80000001;
        auto sync=[](){};
        auto delay=[](){};
        hesusb::Hs243<decltype(sync),decltype(delay)> io{d,q,g,sync,delay};
        if(mode==1)d[258]=4096;
        if(mode==2)d[456]=1;
        if(mode==3)d[515]=0x400;
        if(mode==4)cb[0]=0;
        if(mode==5)gr[515]|=0x80000000;
        auto result=io.handoff(gr,cb,[&](unsigned ms){
            assert(ms==2 && !d[256] && !d[257]);
            if(mode==6)d[256]=123;
        });
        if(!mode)assert(result==3 && !d[256] && !d[257] && q[0x808/4]==9);
        else{
            assert(result==(mode<=3?7u:6u) && !q[0x808/4] && d[448]==5);
            if(mode!=6)assert(d[256]==4096 && d[257]==1);
        }
        assert(!d[449]);
        const unsigned reports[]={0,0xbe000140u,0xbe000108u,0xbe000110u,0,0,0};
        assert(io.rejectionPhoto==reports[mode]);
    }
    // Handoff uses two fences before evaluating the original preflight.
    // Vary each register only between reads, then reject without cleanup.
    for(unsigned mask=1;mask<4096;++mask){
        constexpr unsigned offsets[]={0x700,0x704,0x708,0x70c,0x720,0x80c,0x81c,
                                      0x400,0x404,0x408,0x40c,0x110};
        uint32_t d[600]{},q[1024]{},g[64]{},gr[1]{},cb[1]{};
        d[72]=0x33313130;d[68]=0x102004;d[451]=0x420004;d[448]=5;
        q[0x810/4]=1u<<28;
        g[10]=g[11]=g[26]=g[27]=1;g[28]=0x80000001;
        unsigned fences=0;
        auto sync=[&](){
            if(++fences==2)for(unsigned i=0;i<12;++i)
                if(mask&(1u<<i))d[offsets[i]/4]^=1;
        };
        auto delay=[](){assert(false);};
        hesusb::Hs243<decltype(sync),decltype(delay)> io{d,q,g,sync,delay};
        assert(io.handoff(gr,cb,[](unsigned){assert(false);})==7);
        unsigned flags=2;
        if(mask&4)flags|=512;
        if(mask&16)flags|=8;
        if(mask&0x180)flags|=256;
        if(mask&0x600)flags|=64;
        assert(io.rejectionPhoto==(0xbe000000u|(mask<<12)|flags));
        assert(fences==2 && !q[0x808/4] && q[0x810/4]==(1u<<28));
        assert(io.handoff(nullptr,cb,[](unsigned){assert(false);})==1);
        assert(!io.rejectionPhoto);
    }
    for(unsigned fault=0;fault<=12;fault++){
        uint32_t d[600]{},q[1024]{},g[64]{};
        d[72]=0x33313130;d[68]=0x102004;d[451]=1u<<22;d[448]=5;
        q[0x810/4]=1u<<28;q[0x808/4]=0x4000;
        g[10]=g[11]=g[26]=g[27]=1;g[28]=0x80000001;
        unsigned delays=0;
        auto sync=[](){};
        auto delay=[&](){
            assert(q[0x808/4]==(delays?0x4109:0x4100));
            if(fault==11)g[28]=1;
            if(fault==12)q[0x808/4]^=0x4000;
            ++delays;
        };
        hesusb::Hs243<decltype(sync),decltype(delay)> io{d,q,g,sync,delay};
        switch(fault){
            case 1:d[449]=1u<<31;break;
            case 2:d[456]=1;break;
            case 3:d[256]=4096;break;
            case 4:q[0x830/4]=1u<<24;break;
            case 5:g[28]=1;break;
            case 6:g[10]=0;break;
            case 7:d[451]=0;break;
            case 8:d[68]=0x101004;break;
            case 9:d[128]=64;break;
            case 10:q[0x808/4]|=1;break;
        }
        unsigned result=io.start();
        if(!fault){
            assert(result==3 && !d[448] && delays==2 && q[0x808/4]==0x4009);
            q[0x810/4]=0x10000042;
            q[0x808/4]|=256;
            assert(!io.validSession() && q[0x810/4]==0x10000042);
            q[0x808/4]=0x4009;
            assert(io.validSession() && q[0x810/4]==0x10100042);
            assert(!io.validSession() && !q[0x830/4] && !d[449]);
        }
        else if(fault<=10)assert(result==1 && !delays && d[448]==5);
        else assert(result==2 && io.isolated && delays==1);
    }
}
