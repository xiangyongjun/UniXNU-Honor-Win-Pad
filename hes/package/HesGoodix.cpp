#include "HesGoodix.h"
namespace {
unsigned le(const uint8_t *p){return p[0]|(unsigned(p[1])<<8);}
hes::Goodix::FrameStatus inspect(const uint8_t *p){
    using G=hes::Goodix;
    const unsigned length=le(p+3),next=le(p+5);
    if(length<20 || length>hes::maxFrame || (length&1)){
        if(p[0]==0 || p[0]==255){
            unsigned i=1;
            while(i<16 && p[i]==p[0])++i;
            if(i==16)return p[0]?G::HighHeader:G::EmptyHeader;
        }
        return G::BadLength;
    }
    if(next<20 || next>hes::maxFrame)return G::BadNext;
    unsigned sum=0;
    for(unsigned i=0;i<14;i++)sum+=p[i];
    return sum==le(p+14)?G::ValidHeader:G::BadSum;
}
unsigned checkedLength(const uint8_t *p,unsigned n){
    return n>=16 && inspect(p)==hes::Goodix::ValidHeader?le(p+3):0;
}
unsigned largerFrame(const uint8_t *p,unsigned n){
    return n>=16 && le(p+3)>n ? checkedLength(p,n) : 0;
}
hes::Goodix::FrameStatus unpack(const uint8_t *p,unsigned n,const uint8_t *&matrix,
                                unsigned &type,unsigned &next,unsigned &matrices){
    using G=hes::Goodix;
    if(!p || n<20 || n>hes::maxFrame)return G::Truncated;
    auto header=inspect(p);
    if(header!=G::ValidHeader)return header;
    unsigned length=le(p+3);
    if(length>n)return G::Truncated;
    next=le(p+5);
    unsigned end=length-4;
    unsigned sum=0;
    for(unsigned i=0;i<end;i+=2)sum+=le(p+i);
    if(sum!=(le(p+end)|(le(p+end+2)<<16)))return G::BadBodySum;
    unsigned off=16;
    matrix=nullptr;type=matrices=0;
    for(unsigned i=0;i<p[10];i++){
        if(end-off<4)return G::BadBlock;
        unsigned bytes=le(p+off), id=le(p+off+2);
        if(bytes<4 || bytes>end-off)return G::BadBlock;
        if(id==10 || id==11){
            // THESCI1500 vendor_parse_ioctrl_frame visits every block,
            // placing both types in the same matrix output buffer.
            if(bytes<12+2*G::cells)return G::ShortMatrix;
            ++matrices;
            type=id;
            matrix=p+off+12;
        }
        off+=bytes;
    }
    return G::ValidHeader;
}
bool decode(void *ctx,const uint8_t *p,unsigned n,HesFinger *out,unsigned *count){
    return static_cast<hes::Goodix *>(ctx)->parse(p,n,out,count);
}
}
bool hes::Goodix::configure(geni_spi *spi){
    if(!spi || !threshold || threshold>65535)return false;
    bus.spi=spi;bus.frameAddress=address;bus.decode=decode;bus.context=this;
    reset();
    bus.requiredBytes=largerFrame;
    return true;
}
hes::Goodix::Identity hes::Goodix::identify(){
    // Type 6 touch_driver_communication_check reads a 28-byte version
    // record. Never select a layout using a partial or failed transfer.
    const unsigned savedAddress=bus.frameAddress,savedBytes=bus.frameBytes;
    bus.frameAddress=versionAddress;bus.frameBytes=28;
    bool ok=hes_thp_read(&bus);
    bus.frameAddress=savedAddress;bus.frameBytes=savedBytes;
    if(!ok)return NoTransfer;
    const auto *p=bus.rx+8;
    unsigned sum=0;
    for(unsigned i=0;i<26;i++)sum+=p[i];
    unsigned check=le(p+26);
    if(!sum && !check)return AllZero;
    if(sum==26*255 && check==65535)return AllOnes;
    if(!sum || sum!=check)return BadChecksum;
    bus.frameAddress=p[6]==2?alternateAddress:address;
    reset();
    return bus.frameAddress==alternateAddress?Alternate:Standard;
}
hes::Goodix::FrameStatus hes::Goodix::headerStatus() const {
    return inspect(bus.rx+8);
}
void hes::Goodix::remember(){
    __builtin_memcpy(lastHeader,bus.rx+8,sizeof(lastHeader));
}
hes::Goodix::Probe hes::Goodix::probe(){
    // Use the THESCI1500 32-byte probe at the selected frame address.
    const unsigned saved=bus.frameBytes;
    bus.frameBytes=32;
    bool ok=hes_thp_read(&bus);
    bus.frameBytes=saved;
    if(!ok)return SpiError;
    const auto *p=bus.rx+8;
    const unsigned length=checkedLength(p,32);
    if(!length)return Invalid;
    if(!__builtin_memcmp(p,lastHeader,sizeof(lastHeader)))return Unchanged;
    bus.frameBytes=length;
    return Changed;
}
bool hes::Goodix::parse(const uint8_t *p,unsigned n,HesFinger *out,unsigned *count){
    const uint8_t *matrix=nullptr;
    unsigned next=0,type=0,matrices=0;
    lastDecode=BadPoints;
    if(!out || !count || !threshold || threshold>65535)return false;
    lastDecode=unpack(p,n,matrix,type,next,matrices);
    if(lastDecode!=ValidHeader)return false;
    bus.frameBytes=next;
    kind=type;matrixCount=matrices;
    if(!matrix){active=0;*count=0;return true;}
    auto &ref=reference[type-10];
    auto &baseline=ref.baseline;
    auto &warm=ref.warm;
    auto &noise=ref.noise;
    if(warm>=8 && autoSensitivity && ref.limit)threshold=ref.limit;
    // Establish a quiet reference, then follow slow drift outside touch regions.
    for(unsigned i=0;i<cells;i++){
        unsigned index=transpose?(i%cols)*rows+i/cols:i;
        int sample=int16_t(le(matrix+2*index));
        if(warm<8){
            if(!warm)baseline[i]=sample*256;
            else {
                int d=sample-baseline[i]/256;
                unsigned mag=unsigned(d<0?-d:d);
                if(mag>noise)noise=mag;
                baseline[i]+=(sample*256-baseline[i])/int(warm+1);
            }
            continue;
        }
        int diff=sample-baseline[i]/256;
        unsigned mag=unsigned(diff<0?-diff:diff);
        signal[i]=mag>threshold/2?mag:0;
        if(!signal[i])baseline[i]+=(sample*256-baseline[i])/64;
    }
    if(warm<8){
        if(++warm==8 && autoSensitivity){
            unsigned limit=noise*3;
            threshold=ref.limit=limit<128?128:limit>1500?1500:limit;
        }
        active=*count=0;return true;
    }
    // Four-connected components and signal-weighted centroids.
    unsigned used=0,old=0,num=0;
    for(unsigned i=0;i<cells;i++){
        if(signal[i]<threshold)continue;
        unsigned start=0,stop=0;
        uint64_t sx=0,sy=0,total=0;
        auto add=[&](unsigned k){
            unsigned weight=signal[k];
            if(!weight)return;
            signal[k]=0;
            queue[stop++]=uint16_t(k);
            sx+=weight*(2*(k%cols)+1);sy+=weight*(2*(k/cols)+1);total+=weight;
        };
        add(i);
        while(start<stop){
            unsigned k=queue[start++];
            if(k%cols)add(k-1);
            if(k%cols+1<cols)add(k+1);
            if(k>=cols)add(k-cols);
            if(k+cols<cells)add(k+cols);
        }
        if(stop>48 || stop<2)continue;
        if(num>=10 || num>=*count){lastDecode=BadPoints;return false;}
        unsigned x=unsigned(sx*(maxX+1)/(2*cols*total));
        unsigned y=unsigned(sy*(maxY+1)/(2*rows*total));
        out[num++]={10,x,y};
    }
    orientation.observe(out,num);
    for(unsigned i=0;i<num;i++)orientation.apply(out[i]);
    // Match the closest pair first so scan order changes don't swap IDs.
    for(;;){
        uint64_t best=uint64_t(16*220)*(16*220);
        unsigned pick=10,slot=10;
        for(unsigned i=0;i<num;i++)if(out[i].id==10){
            for(unsigned j=0;j<active;j++)if(!(old&(1u<<j))){
                int64_t dx=int64_t(out[i].x)-prior[j].x,dy=int64_t(out[i].y)-prior[j].y;
                uint64_t dist=uint64_t(dx*dx+dy*dy);
                if(dist<best){best=dist;pick=i;slot=j;}
            }
        }
        if(pick==10)break;
        out[pick].id=prior[slot].id;
        old|=1u<<slot;used|=1u<<out[pick].id;
    }
    unsigned last=0;
    for(unsigned j=0;j<active;j++)last|=1u<<prior[j].id;
    for(unsigned i=0;i<num;i++){
        if(out[i].id==10){
            unsigned avail=0x3ffu & ~used;
            out[i].id=__builtin_ctz((avail&~last)?avail&~last:avail);
            used|=1u<<out[i].id;
        }
        prior[i]=out[i];
    }
    active=*count=num;
    return true;
}
extern "C" bool hes_goodix_irq(hes::Goodix *g){
    if(!g || g->bus.context!=g)return false;
    if(hes_thp_irq(&g->bus)){g->remember();return true;}
    g->reset();
    return false;
}
