#include "reason142.h"
#include <cassert>
int main(){
    for(unsigned mode=0;mode<=15;mode++){
        uint32_t core[]={0x80000001,610},ids[2048]={},owners[2048]={},page[2048]={};
        if(mode>=10)core[1]=2048;
        if(mode==11)core[1]=1025;
        if(mode==15)core[1]=0;
        unsigned id=mode==11?1024:mode==12||mode==13?2047:609;
        if(mode==13)ids[609]=0x71;
        ids[id]=0x71;
        auto obs=page+((32*id)&4095)/4;
        if(mode==2)core[0]=0;
        if(mode==3)core[1]=2049;
        if(mode==4)ids[0]=0x71;
        if(mode==5)ids[id]=0x171;
        if(mode==6)owners[id]=1;
        if(mode==10){ids[0]=0x71;owners[0]=2;}
        Reason142 r;
        auto err=r.read([&](unsigned pa,unsigned span)->uint32_t*{
            bool table=pa==0xc403000||pa==0xc42a000;
            assert(span==(table&&core[1]>1024?8192:4096));
            switch(pa){
            case 0xc400000:return core;
            case 0xc403000:return ids;
            case 0xc42a000:return mode==14?nullptr:owners;
            case 0xc4c4000:case 0xc4c8000:case 0xc4cf000:
                assert(pa==0xc4c0000+((32*id)&~4095u));return mode==1?nullptr:page;
            default:assert(false);return nullptr;
            }
        },[&](){
            assert(obs[0]==0x8000480);
            if(mode==7)owners[id]=1;
            obs[2]=mode==9?0:mode==8?3:1;
            obs[6]=0xab05;
        });
        unsigned expected[]={0,1,2,3,4,5,6,7,8,9,0,0,0,4,1,3};
        assert(err==expected[mode]);
        if(!err)assert(r.id==id&&r.owner==0);
        if(mode>=13)assert(!obs[0]);
        assert(r.raw==(err?~0u:5u));
        if(mode>=1&&mode<=6)assert(!obs[0]);
    }
}
