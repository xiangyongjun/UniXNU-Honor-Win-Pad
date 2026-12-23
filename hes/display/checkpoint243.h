#pragma once
#include "card.h"

// Thirty-eight single-use cells in the title band. Writers never share a cell,
// redraw a QR code, call IOKit, allocate or touch USB registers.
struct Checkpoint243 {
    static constexpr unsigned count=38,left=666,top=341,dx=70,dy=46,scale=8;
    static_assert(left+10*dx<=panelW && top+2*dy+5*scale<480);
    static constexpr unsigned extraX=385;
    static_assert(85+7*4*10<=extraX && extraX+4*dx<=left);
    static constexpr unsigned fields=13,fieldY=477,fieldScale=6,fieldDx=220,fieldX=85;
    static_assert(fieldX+5*fieldDx+20*fieldScale<=panelW &&
                  fieldY+33+5*fieldScale<=540 && count+fields<=64);
    volatile uint32_t *screen=nullptr;
    uint64_t seen=0;
    unsigned dmaSeen=0,sideSeen=0;
    // Single-use fields. Publish the value and its validity together.
    unsigned values[fields]{},sideValues=0,barValues=0;
    void snapshot(uint32_t (&words)[10])const{
        for(auto &word:words)word=0;
        for(unsigned i=0;i<fields;i++){
            unsigned v=__atomic_load_n(values+i,__ATOMIC_ACQUIRE);
            if(!v)continue;
            words[i/2]|=(v&0xffffu)<<((i%2)*16);
            words[6]|=1u<<(16+i);
        }
        uint64_t m=__atomic_load_n(&seen,__ATOMIC_ACQUIRE);
        words[7]=uint32_t(m);
        words[8]=unsigned((m>>32)&63)|unsigned((m>>51)&4095)<<6|
                 (__atomic_load_n(&sideValues,__ATOMIC_ACQUIRE)<<18);
        words[9]=0xde000000u|(__atomic_load_n(&dmaSeen,__ATOMIC_ACQUIRE)>>1)|
                 (__atomic_load_n(&barValues,__ATOMIC_ACQUIRE)<<15);
    }
    // Right of both QR codes. Shift only the busy first poll to the right.
    // Separate from the countdown at y=1450..1509. Each stage fires once.
    void progress(unsigned stage,bool busy){
        if(stage>=5)return;
        auto base=__atomic_load_n(&screen,__ATOMIC_ACQUIRE);
        if(!base)return;
        if(stage<4)__atomic_fetch_or(&barValues,(busy?2u:1u)<<(2*stage),__ATOMIC_RELEASE);
        const unsigned left=(stage==2 && busy)?1312:1200;
        static_assert(750+450<=1200 && 1200+80<1312 && 1312+80<=panelW && 1550+4*52+12<1835);
        for(unsigned y=0;y<12;++y)
            for(unsigned x=0;x<80;++x)
                base[(1550+stage*52+y)*panelW+left+x]=busy?0xffffbd4a:0xff68fff0;
    }
    void side(unsigned field,unsigned value){
        if(field<13 || field>19 || value<1 || value>2)return;
        auto base=__atomic_load_n(&screen,__ATOMIC_ACQUIRE);
        if(!base)return;
        unsigned i=field-13;
        if(__atomic_fetch_or(&sideSeen,1u<<i,__ATOMIC_RELAXED)&(1u<<i))return;
        __atomic_fetch_or(&sideValues,value<<(2*i),__ATOMIC_RELEASE);
        char label[]={"PESABCF"[i],char('0'+value),0};
        static_assert(100+8*11<(panelW-585)/2 && 1370+6*64+55<1835);
        cardText(base,panelW,100,1370+64*i,label,11,value==1?0xff68fff0:0xffffbd4a);
    }
    void dma(unsigned code,unsigned value){
        if(!code || code>15)return;
        auto base=__atomic_load_n(&screen,__ATOMIC_ACQUIRE);
        if(!base)return;
        unsigned flag=1u<<code;
        if(__atomic_fetch_or(&dmaSeen,flag,__ATOMIC_RELAXED)&flag)return;
        constexpr char hex[]="0123456789ABCDEF";
        char label[]={hex[code],0};
        static_assert(85+15*38<=left && 430+40<fieldY);
        bool failed=code==1 || code==3 || code==7 || code==11 || code==14;
        cardText(base,panelW,85+38*(code-1),430,label,8,failed?0xffffbd4a:0xff68fff0);
        if((code==7 || code==11) && !(__atomic_fetch_or(&dmaSeen,1u,__ATOMIC_RELAXED)&1)){
            char error[]="00000";
            error[0]=hex[code];
            for(unsigned i=4;i;i--,value>>=4)error[i]=hex[value&15];
            cardText(base,panelW,85,397,error,6,0xffffbd4a);
        }
    }
    // Independent of live USB callbacks. Only the display thread writes here.
    static void summary(volatile uint32_t *base,unsigned state,unsigned pipe,
                        unsigned handoff,unsigned nub,unsigned native){
        constexpr char h[]="0123456789ABCDEF";
        char line[]="S00 P00 B0 D0 K0";
        line[1]=h[(state>>4)&15];line[2]=h[state&15];
        line[5]=h[(pipe>>4)&15];line[6]=h[pipe&15];
        line[9]=h[handoff&15];line[12]=h[nub&15];line[15]=h[native&7];
        static_assert(85+16*4*9<=left && 430+5*9<fieldY);
        for(unsigned y=430;y<475;y++)for(unsigned x=85;x<left;x++)
            base[y*panelW+x]=0xff081433;
        cardText(base,panelW,85,430,line,9,0xffffe990);
    }
    static constexpr unsigned column(unsigned i){
        return fieldX+(i<6?fieldDx*i:135*(i-6));
    }
    static constexpr unsigned row(unsigned i){return fieldY+(i<6?0:33);}
    void irq(unsigned n){
        if(!n || n>12)return;
        auto base=__atomic_load_n(&screen,__ATOMIC_ACQUIRE);
        if(!base)return;
        static_assert(count+fields+12<=64 && fieldX+6*135+20*fieldScale<=1030 &&
                      1030+12*30<=panelW);
        uint64_t bit=1ull<<(count+fields+n-1);
        if(__atomic_fetch_or(&seen,bit,__ATOMIC_RELAXED)&bit)return;
        char label[]={"0123456789ABC"[n],0};
        cardText(base,panelW,1030+30*(n-1),510,label,6,
                 (n==4 || n==6)?0xffffbd4a:0xff68fff0);
    }
    static void labels(volatile uint32_t *base){
        for(unsigned i=0;i<fields;i++){
            char label[]={"PCSDEFAB4567K"[i],0};
            cardText(base,panelW,column(i),row(i),label,fieldScale,0xffffe990);
        }
    }
    void open(volatile uint32_t *base){
        __atomic_store_n(&screen,base,__ATOMIC_RELEASE);
    }
    void close(){
        __atomic_store_n(&screen,nullptr,__ATOMIC_RELEASE);
    }
    // The first value of each observation survives every subsequent QR redraw.
    void sample(unsigned field,unsigned value){
        if(field>=fields || value>0xffff)return;
        auto base=__atomic_load_n(&screen,__ATOMIC_ACQUIRE);
        if(!base)return;
        uint64_t flag=1ull<<(count+field);
        if(__atomic_fetch_or(&seen,flag,__ATOMIC_RELAXED)&flag)return;
        __atomic_store_n(values+field,0x10000u|value,__ATOMIC_RELEASE);
        char label[]="P0000";
        label[0]="PCSDEFAB4567K"[field];
        for(unsigned i=4;i>0;--i,value>>=4)label[i]="0123456789ABCDEF"[value&15];
        cardText(base,panelW,column(field),row(field),label,fieldScale,0xffffe990);
    }
    void mark(unsigned code){
        if(!code || code>count)return;
        auto base=__atomic_load_n(&screen,__ATOMIC_ACQUIRE);
        if(!base)return;
        unsigned n=code-1;
        uint64_t flag=1ull<<n;
        if(__atomic_fetch_or(&seen,flag,__ATOMIC_RELAXED)&flag)return;
        constexpr char hex[]="0123456789ABCDEF";
        char label[]={hex[code>>4],hex[code&15],0};
        uint32_t color=(code==10 || code==13 || code==20 || code==23)?0xffffbd4a:0xff68fff0;
        if(n<30)cardText(base,panelW,left+dx*(n%10),top+dy*(n/10),label,scale,color);
        else cardText(base,panelW,extraX+dx*((n-30)%4),top+dy*((n-30)/4),label,scale,0xffffe990);
    }
};
