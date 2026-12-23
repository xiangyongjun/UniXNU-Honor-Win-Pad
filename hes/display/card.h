#pragma once
#include <stdint.h>
constexpr unsigned panelW=1440,panelH=2304,panelBytes=panelW*panelH*4,frames=24;
static void cardText(volatile uint32_t *dst,unsigned stride,unsigned x,unsigned y,
                     const char *text,unsigned scale,uint32_t color){
    // Three by five bitmap alphabet, high bit first.
    constexpr uint16_t glyphs[]={075557,026227,071747,071717,055711,074717,074757,071111,075757,075717,
                                 065556,075557,055655,074644,074647,074717,075755,075744,065656,074447,075665,0};
    const char *keys="0123456789DOKFESAPBCR ";
    for(;*text;text++,x+=4*scale){
        unsigned i=0;
        while(keys[i] && keys[i]!=*text)i++;
        if(!keys[i])continue;
        for(unsigned r=0;r<5*scale;r++)for(unsigned c=0;c<3*scale;c++)
            if(glyphs[i] & (1u<<(14-3*(r/scale)-c/scale)))dst[(y+r)*stride+x+c]=color;
    }
}
static inline void paintPanel(uint32_t *dst,unsigned frame){
    constexpr uint32_t colors[]={0xffef476f,0xffffa045,0xffffdd57,0xff42d392,0xff00c8e8,0xff367aff,0xff845bee,0xffec6edf};
    for(unsigned y=0;y<panelH;y++)for(unsigned x=0;x<panelW;x++){
        uint32_t color=0xff0c1729;
        if(x>=80 && x<1360 && y>=800 && y<1060)color=colors[(x-80)/160];
        if(y>=1090 && y<1140 && x>=80 && x<80+frame*53)color=0xff49e5cb;
        dst[y*panelW+x]=color;
    }
    cardText(dst,panelW,420,440,"D104",40,0xffeff7ff);
    char label[]="F00";
    label[1]+=frame/10;label[2]+=frame%10;
    cardText(dst,panelW,500,1350,label,40,frame%2?0xffffdd57:0xff49e5cb);
}
static inline void statusCard(volatile uint32_t *dst,unsigned state,unsigned count){
    char line[]="S0 F00";
    line[1]+=state;line[4]+=count/10;line[5]+=count%10;
    bool ok=state==8 && count==frames;
    for(unsigned y=0;y<200;y++)for(unsigned x=0;x<panelW;x++)
        dst[y*panelW+x]=ok?0xff006653:0xff9f303a;
    cardText(dst,panelW,140,40,"D104",24,0xffffffff);
    cardText(dst,panelW,580,40,line,24,0xffffffff);
    if(ok)cardText(dst,panelW,1180,40,"OK",24,0xffffffff);
}
