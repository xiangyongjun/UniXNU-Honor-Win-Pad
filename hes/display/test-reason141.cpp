#include "reason141.h"
#include <cassert>
int main(){
    for(unsigned mode=0;mode<=10;mode++){
        uint32_t core[]={0x80000001,610},ids[1024]={},owners[1024]={},page[1024]={};
        unsigned id=609;
        ids[id]=0x71;
        auto obs=page+((32*id)&4095)/4;
        if(mode==2)core[0]=0;
        if(mode==3)core[1]=1025;
        if(mode==4)ids[0]=0x71;
        if(mode==5)ids[id]=0x171;
        if(mode==6)owners[id]=1;
        if(mode==10){ids[0]=0x71;owners[0]=2;}
        Reason141 r;
        auto err=r.read([&](unsigned pa)->uint32_t*{
            switch(pa){
            case 0xc400000:return core;
            case 0xc403000:return ids;
            case 0xc42a000:return owners;
            case 0xc4c4000:return mode==1?nullptr:page;
            default:assert(false);return nullptr;
            }
        },[&](){
            assert(obs[0]==0x8000480);
            if(mode==7)owners[id]=1;
            obs[2]=mode==9?0:mode==8?3:1;
            obs[6]=0xab05;
        });
        assert(err==(mode==10?0:mode));
        assert(r.raw==(err?~0u:5u));
        if(mode>=1&&mode<=6)assert(!obs[0]);
    }
}
