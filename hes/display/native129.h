#pragma once
#include <stdint.h>
// Single-slot, no PRDT. UCD starts one page after the private transfer list.
struct Report129 {
    uint32_t nop,query,restore,ocs,header,is,fsr,door,device;
};
template<class IO> static void run129(IO &io,volatile uint32_t *w,uint32_t base,
                                      uint32_t old,uint32_t task,Report129 &r){
    auto rd=[&](unsigned off){return io.read(off);};
    auto idle=[&](){return !rd(0x58)&&!rd(0x78)&&!rd(0x80)&&rd(0x70)==task&&!rd(0x74);};
    auto healthy=[&](){
        r.is=rd(0x20);r.fsr=io.fault();
        // Stock busy-poll mask plus our existing link-lost check.
        constexpr uint32_t errors=0x71804u | 0x80u;
        return !(r.is&errors) && !(r.fsr&~0x600u) && io.route() &&
               rd(0x34)==1 && (rd(0x30)&15)==15 && !(rd(0x300)&1);
    };
    auto at=[&](uint32_t address){return rd(0x50)==address&&!rd(0x54);};
    auto run=[&](unsigned value){
        io.write(0x60,value);
        for(unsigned i=0;i<50;i++){if(rd(0x60)==value)return true;io.wait();}
        return false;
    };
    auto safe=[&](uint32_t q){return q && !(q&1023) && (q<base || q>=base+65536);};
    r.nop=1;
    if(!w || base<0xbd220000 || base>=0xc0000000 || (base&65535) ||
       !safe(old)||!safe(task)||task==old||!healthy()||!at(old)||rd(0x60)!=1||!idle())return;
    auto send=[&](bool query)->unsigned{
        if(!healthy()||!at(base)||rd(0x60)!=1||!idle())return 2;
        for(unsigned i=0;i<256;i++)w[i]=0;
        for(unsigned i=1024;i<1280;i++)w[i]=0;
        w[0]=0x11000000;w[2]=15;w[4]=base+4096;w[6]=0x00800080;
        volatile uint8_t *req=reinterpret_cast<volatile uint8_t *>(w+1024);
        volatile uint8_t *p=req+512;
        if(query){req[0]=0x16;req[5]=1;req[12]=1;req[19]=255;}
        io.sync();
        if(w[2]!=15||w[4]!=base+4096||!healthy()||!at(base)||rd(0x60)!=1||!idle())return 2;
        io.write(0x58,1);
        for(unsigned i=0;i<500;i++){
            r.door=rd(0x58);
            if(!healthy() || (r.door&~1u) || !at(base))return 3;
            if(!r.door){
                io.sync();
                r.ocs=w[2]&255;r.header=w[1152];
                if(r.ocs)return 5;
                if(p[0]!=(query?0x36:0x20)||p[3]||p[6]||p[7]||p[8])return 6;
                unsigned len=(p[10]<<8)|p[11];
                if(!query)return len?6:8;
                if(p[12]!=1||p[13]||p[14]||p[15]||len<26||len>255||
                   ((unsigned(p[18])<<8)|p[19])!=len||p[32]!=len||p[33])return 7;
                r.device=(uint32_t(p[48])<<24)|(uint32_t(p[49])<<16)|(p[56]<<8)|p[57];
                return 8;
            }
            io.wait();
        }
        return 4;
    };
    r.nop=2;r.restore=1;
    if(!run(0)||!idle()||!at(old))return;
    if(healthy()){
        io.write(0x50,base);
        if(at(base)&&idle()&&run(1)){
            r.nop=send(false);
            io.progress(r);
            if(r.nop==8)r.query=send(true);
        }
    }
    // No clearing a pending command, no reuse after timeout, no forced reset.
    if(!idle()||(!at(base)&&!at(old)))return;
    if(rd(0x60)!=0&&!run(0))return;
    if(!idle()||(!at(base)&&!at(old)))return;
    if(at(base))io.write(0x50,old);
    if(at(old)&&idle()&&run(1)&&at(old))r.restore=8;
}
