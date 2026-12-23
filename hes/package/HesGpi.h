#pragma once
#include "HesGpiDomain.h"

namespace hes {
// SM8850 GPI, SPI mode 0/CS0, full duplex. See Linux drivers/dma/qcom/gpi.c
// and UniXNU-pudding's SPI transport. No channel reset on first acquisition.
struct GpiSpi {
    static constexpr unsigned block=0xa00000-0x10000+0x20000,stride=0x4000,instances=5;
    static constexpr unsigned event=0x1000,evDoor=0x2100,control=0x3000;
    static constexpr unsigned ec=256,tc=64,tx=0x2000,rx=0x5000,maxBytes=8192+8;
    static constexpr unsigned addr=GpiSpace::bus;
    static constexpr unsigned ring(unsigned k){return 0x1000+k*tc*16;}
    static constexpr unsigned ch(unsigned k){return k*128;}
    static constexpr unsigned door(unsigned k){return 0x2000+k*8;}
    static_assert(rx+maxBytes<=GpiSpace::bytes && tx+maxBytes<=rx,"GPI data span");
    uint8_t *mem=nullptr;
    unsigned wp[2]{},rp=0,clock=0,step=0,status=0,lastEvent=0,seen=0;
    bool running=false,owned[3]{};
    template<class IO> static bool free(IO &io){
        // All three state fields must be unallocated, not stopped.
        return !(((io.read(ch(0))|io.read(ch(1))|io.read(event))>>20)&15);
    }
    // Only HLOS instances 0..4 are assigned to this wrapper by live.dtb.
    // Do not reset firmware-owned rings. An allocated/stopped pair cannot
    // service our channel, but need not prevent use of another idle pair.
    // Never redirect a shared GPI SID while a channel can issue DMA.
    enum Selection { Available, SeOnly, Conflict };
    template<class IO> static Selection choose(IO &io,unsigned &states){
        states=0;
        unsigned chosen=instances;
        bool active=false;
        for(unsigned i=0;i<instances;++i){
            io.instance=i;
            unsigned a=(io.read(ch(0))>>20)&15,b=(io.read(ch(1))>>20)&15;
            unsigned e=(io.read(event)>>20)&15;
            auto bits=[](unsigned s){return s>3?3u:s;};
            states|=(bits(a)|(bits(b)<<2)|(bits(e)<<4))<<(6*i);
            if(!(a|b|e)){
                if(chosen==instances)chosen=i;
                continue;
            }
            if(a>3 || b>3 || e>1)return Conflict;
            for(unsigned k=0;k<2;k++){
                const unsigned state=k?b:a;
                if(!state)continue;
                const unsigned scratch=io.read(ch(k)+0x60);
                if(scratch==~0u || (state==2 && (scratch&15)==2))return Conflict;
                if(state==2)active=true;
            }
        }
        io.instance=chosen;
        return chosen<instances && !active?Available:SeOnly;
    }
    template<class IO> bool command(IO &io,unsigned id,unsigned code,unsigned target){
        const bool ev=id==2;
        unsigned reg=ev?event:ch(id);
        io.write(control+(ev?0x10:8),(code<<24)|(ev?0:id));
        for(unsigned n=0;n<2000;++n){
            unsigned v=io.read(reg);
            if(((v>>20)&15)==target){
                io.write(control+(ev?0xa4:0xa0),ev?1u:1u<<id);
                return true;
            }
            io.delay();
        }
        status=io.read(control+0x200);
        return false;
    }
    template<class IO> bool start(IO &io,uint8_t *pages,unsigned level,unsigned div){
        if(!pages || (uintptr_t(pages)&4095) || level>7 || !div || div>4095 ||
           running || owned[0] || owned[1] || owned[2] || !io.live() || !free(io))return false;
        mem=pages;clock=level<<16|div;
        __builtin_memset(mem,0,GpiSpace::bytes);
        io.publish(mem,GpiSpace::bytes);
        wp[0]=wp[1]=rp=0;
        step=1;
        // Poll context and event ring state. Keep the unowned GIC line masked.
        io.write(control+0x88,0);
        io.write(control+0xb8,1);
        io.write(control+0x98,3);
        io.write(control+0x9c,1);
        io.write(control+0x108,1);
        io.write(control+0x120,15);
        io.write(control+0x188,0);
        io.write(control+0x18c,0);
        io.write(control+0x400,0);
        io.write(control+0x404,0);
        io.write(control+0x180,1);
        io.write(control+0x200,0);
        if(!command(io,2,0,1))return false;
        owned[2]=true;
        io.write(event,0x10010002);
        io.write(event+4,ec*16);
        io.write(event+8,addr);
        io.write(event+12,0);
        io.write(evDoor+4,0);
        for(unsigned reg=0x20;reg<=0x34;reg+=4)io.write(event+reg,0);
        io.write(evDoor,addr+(ec-1)*16);
        for(unsigned k=0;k<2;++k){
            step=2+k;
            if(!command(io,k,0,1))return false;
            owned[k]=true;
            io.write(ch(k),0x10000002|((1-k)<<3));
            io.write(ch(k)+4,tc*16);
            io.write(ch(k)+8,addr+ring(k));
            io.write(ch(k)+12,0);
            io.write(door(k)+4,0);
            // Paired channel, SPI protocol 1, serial engine 2.
            io.write(ch(k)+0x60,((1-k)<<16)|0x12);
            for(unsigned reg=0x64;reg<=0x6c;reg+=4)io.write(ch(k)+reg,0);
            io.write(ch(k)+0x5c,1);
        }
        for(unsigned k=0;k<2;++k){
            step=4+k;
            if(!command(io,k,1,2))return false;
        }
        step=6;
        running=io.live();
        return running;
    }
    template<class IO> bool stop(IO &io){
        // Do not re-use any DMA page after an ambiguous completion until
        // both of our channels and their event ring are deallocated.
        running=false;
        if(!io.live())return false;
        for(unsigned k=0;k<2;++k)if(owned[k]){
            unsigned state=(io.read(ch(k))>>20)&15;
            if(state==2 && !command(io,k,2,3))return false;
            if(!command(io,k,9,1) || !command(io,k,10,0))return false;
            owned[k]=false;
        }
        if(owned[2]){
            if(!command(io,2,9,1) || !command(io,2,10,0))return false;
            owned[2]=false;
        }
        return free(io);
    }
    unsigned put(unsigned k,unsigned a,unsigned c,unsigned d,unsigned b=0){
        unsigned off=ring(k)+wp[k]*16;
        uint32_t *t=reinterpret_cast<uint32_t *>(mem+off);
        t[0]=a;t[1]=b;t[2]=c;t[3]=d;
        wp[k]=(wp[k]+1)%tc;
        return addr+off;
    }
    // qcom,split-tx-dma-tre on spi@a88000. Stock spi-msm-geni sends
    // an aligned DMA body, followed by 1 or 2 immediate-data TREs.
    // All three stay under the SAME GO and CS assertion.
    unsigned transmit(const uint8_t *out,unsigned bytes){
        unsigned body=bytes&~15u;
        if(body==bytes)return put(0,addr+tx,bytes,0x100200);
        if(body)put(0,addr+tx,body,0x100001);
        for(unsigned i=body;;i+=8){
            uint32_t words[2]={};
            unsigned n=bytes-i;
            __builtin_memcpy(words,out+i,n>8?8:n);
            if(n<=8)return put(0,words[0],n,0x110200,words[1]);
            put(0,words[0],8,0x110001,words[1]);
        }
    }
    template<class IO> int fail(IO &io,int rc){
        status=io.read(control+0x200);
        running=false;
        return rc;
    }
    template<class IO> int transfer(IO &io,const uint8_t *out,uint8_t *in,unsigned bytes){
        if(!out || !in || !bytes || bytes>maxBytes)return -22;
        if(!running || !io.live()){running=false;return -5;}
        step=7;seen=lastEvent=status=0;
        __builtin_memcpy(mem+tx,out,bytes);
        unsigned expected[2];
        expected[1]=put(1,addr+rx,bytes,0x100200);
        put(0,0x03000004,clock,0x220001); // CONFIG0, 8 bits, packed
        put(0,3,bytes,0x200801);          // qcom,spi-geni duplex GO
        expected[0]=transmit(out,bytes);
        io.publish(mem+tx,bytes);
        io.publish(mem+ring(0),2*tc*16);
        io.write(door(1),addr+ring(1)+wp[1]*16);
        io.write(door(0),addr+ring(0)+wp[0]*16);
        io.begin(bytes);
        for(unsigned i=0;i<20000;++i){
            unsigned next=io.read(event+0x10)-addr;
            if((next&15) || next>=16*ec)return fail(io,-5);
            if(next!=rp*16){
                io.acquire();
                do {
                    auto e=reinterpret_cast<volatile uint32_t *>(mem+rp*16);
                    unsigned data=e[2],kind=e[3],channel=kind>>24;
                    lastEvent=kind;
                    // A chained TX EOT can count the final immediate TRE.
                    // RX is always one full DMA transfer.
                    unsigned size=data&0xffffff;
                    bool tail=channel==0 && (bytes&15) && size==((bytes-1)%8+1);
                    if(channel>1 || ((kind>>16)&255)!=0x22 || (data>>24)!=2 ||
                       (seen&(1u<<channel)) || e[1] || e[0]!=expected[channel] ||
                       (size!=bytes && !tail))return fail(io,-5);
                    seen|=1u<<channel;
                    rp=(rp+1)%ec;
                }while(rp*16!=next);
                io.write(evDoor,addr+((rp+ec-1)%ec)*16);
                io.write(control+0xc0,1);
                if(seen==3){
                    if(!io.live())return fail(io,-5);
                    io.acquire();
                    __builtin_memcpy(in,mem+rx,bytes);
                    step=8;
                    return 0;
                }
            }
            if(!io.wait(i))break;
        }
        return fail(io,-110);
    }
};
}
