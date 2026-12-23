#include "reason145.h"
#include <cassert>
int main(){
 for(unsigned mode=0;mode<28;mode++){
    unsigned core[]={0x80000001,2048},ids[2048]={},owners[2048]={};
    unsigned data[1024]={},buttons[1024]={},writes[1024]={};
    constexpr unsigned id=468,kid=600;
    ids[id]=0x71;ids[kid]=0x61;
    auto obs=data+672,key=buttons+704,ch=writes+512;
    if(mode==1)core[1]=1024;
    if(mode==2)owners[id]=1;
    if(mode==3)ids[2047]=0x71;
    if(mode==4)ids[0]=0x61;
    if(mode==5)ids[kid]=0;
    if(mode==24||mode==26)owners[kid]=3;
    if(mode==25){ids[0]=0x61;owners[0]=3;}
    if(mode==27)owners[id]=3;
    unsigned tick=0,nwrite=0,reset=0;
    auto map=[&](unsigned pa,unsigned size)->unsigned*{
        assert(size==((pa==0xc403000||pa==0xc42a000)?8192:4096));
        switch(pa){
        case 0xc400000:return core;
        case 0xc403000:return ids;
        case 0xc42a000:return owners;
        case 0xc4c3000:return mode==6?nullptr:data;
        case 0xc4c4000:return buttons;
        case 0xc93a000:assert(tick==10);return mode==11?nullptr:writes;
        default:assert(false);return nullptr;
        }
    };
    auto sync=[&](){
        if(obs[0]){
            assert(obs[0]==0x8000480);obs[0]=0;
            obs[2]=1;obs[6]=nwrite?(mode==15?0:4):(mode==7||(mode==12&&tick)?2:0);
        }
        if(key[0]){
            unsigned off=(key[0]>>4)&255;
            assert(off>=0x48&&off<=0x4b);key[0]=0;
            key[2]=mode==9?3:1;
            unsigned now=1000+tick/2;
            if(mode==10)now=1005;
            if(mode==18)now=1000;
            if(mode==20)now=500;
            if(mode==21&&tick)now=999;
            if(mode==22&&tick)now=1002;
            if(mode==23)now=1001;
            key[6]=(now>>(8*(off-0x48)))&255;
        }
        if(ch[4]&&mode==13)owners[id]=1;
        if(ch[0]){
            assert(ch[4]==4&&ch[0]==0x480&&tick==10);
            ch[0]=0;ch[2]=mode==14?3:mode==16?0:1;
            ++nwrite;
        }
    };
    auto psci=[&](unsigned f,unsigned a)->unsigned{
        if(f==0x8400000a){assert(a==0x84000009);return mode==8?~0u:0;}
        assert(f==0x84000009&&!a&&nwrite==1);++reset;return 0;
    };
    Reason145 r(1005);
    auto run=[&](){return r.run(map,sync,[&](unsigned ms){
        assert(ms==500);tick++;if(mode==19||mode==26)owners[kid]=1;
    },psci,[](unsigned){});};
    unsigned expected[]={17,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,14,17,18,9,10,18,18,10,17,17,9,2};
    assert(run()==expected[mode]);assert(run()==19);
    assert(reset==(mode==0||mode==17||mode==24||mode==25));
    assert(nwrite==(mode==0||mode==24||mode==25||(mode>=14&&mode<=17)));
 }
}
