// Caller supplies up to fourteen data pages inside the pinned 64 KiB reservation.
if(probe && !r.error && r.device && r.power==0x11 && !r.initFlag){
#include "root_samples.inc"
    auto data=w+1024;
    auto readBlock=[&](bool capacity,unsigned lba){
        r.stage=capacity?0x20:0x21;r.lba=lba;r.sense=0;r.ocs=~0u;
        r.header=0;r.reply=0;
        if(!requested && !idle(base,1))return stop(0x40);
        unsigned n=capacity?8:4096*pages;
        for(unsigned i=0;i<1024*(1+pages);i++)w[i]=0;
        w[0]=0x05000000;w[2]=15;w[4]=base+1024;
        w[6]=0x80010;w[7]=0x180001;
        auto q=reinterpret_cast<volatile uint8_t *>(w+256);
        auto p=q+32;
        w[280]=base+4096;w[283]=n-1;
        q[0]=1;q[1]=0x40;q[14]=n>>8;q[15]=n&255;
        q[16]=capacity?0x25:0x28;
        if(!capacity){
            q[18]=lba>>24;q[19]=lba>>16;q[20]=lba>>8;q[21]=lba;q[24]=pages;
        }
        io.sync();
        // Check the complete route and extent after cache maintenance,
        // including the high address words, before ringing the doorbell.
        if(!idle(base,1) || w[0]!=0x05000000 || w[1] || w[2]!=15 || w[3] ||
           w[4]!=base+1024 || w[5] || w[6]!=0x80010 || w[7]!=0x180001 ||
           w[280]!=base+4096 || w[281] || w[282] || w[283]!=n-1 ||
           w[256]!=0x4001 || w[257] || w[258] || w[259]!=__builtin_bswap32(n) ||
           q[16]!=(capacity?0x25:0x28) || q[17] || q[22] || q[23] ||
           q[24]!=(capacity?0:pages) || (w[262]&0xffffff00u) || w[263])return stop(0x41);
        for(unsigned i=0;i<4;i++)
            if(q[18+i]!=uint8_t((capacity?0:lba)>>(24-8*i)))return stop(0x41);
        io.write(0x58,1);
        // Give runtime reads a short completion window before sleeping a full tick.
        // Preserve the previous 488 sleeping polls and the startup probe timing.
        const unsigned fast=requested?24:0;
        for(unsigned i=0;i<fast+(requested?488u:500u);i++){
            r.door=rd(0x58);r.status=rd(0x20);r.note=rd(0x64);
            if(!valid(base,1,!requested) || (r.door&~1u) || (r.note&~1u) ||
               (r.status&~0x401u))return stop(0x42);
            if(!r.door && r.note==1 && r.status==0x401){
                io.sync();
                r.ocs=w[2]&255;r.header=w[264];r.reply=(p[6]<<8)|p[7];
                if(r.ocs || p[0]!=0x21 || p[2] || p[3] || p[6] || p[8] || p[10])
                    return stop(0x43);
                if(p[7]==2 && p[11]>=16 && p[11]<=32 && !p[32] && p[33]>=14 && p[33]+2<=p[11])
                    r.sense=(uint32_t(p[34])<<24)|(p[36]<<16)|(p[46]<<8)|p[47];
                bool attention=(r.sense&0x7fffff00)==0x70062900;
                if(!attention && (p[1] || p[7] || p[11] || w[265]))return stop(0x44);
                if(!valid(base,1) || rd(0x58) || rd(0x64)!=1 || rd(0x20)!=0x401)return stop(0x45);
                io.write(0x64,1);io.write(0x20,1);
                if(!idle(base,1,!requested))return stop(0x46);
                if(attention){
                    if(!capacity || r.attention)return stop(0x47);
                    r.attention=1;return;
                }
                if(capacity){
                    r.last=__builtin_bswap32(data[0]);r.size=__builtin_bswap32(data[1]);
                    if(r.last!=124637183 || r.size!=4096)return stop(0x48);
                }else if(!requested){
                    unsigned crc=~0u;
                    for(unsigned j=0;j<1024;j++){
                        crc^=data[j];
                        for(unsigned k=0;k<32;k++)crc=(crc>>1)^(0xedb88320u&-(crc&1u));
                    }
                    r.crc=~crc;
                }
                return;
            }
            if(i<fast)io.shortWait();
            else io.wait();
        }
        stop(0x49);
    };
    if(requested){readBlock(false,requested);}
    else{
    io.progress(r);
    readBlock(true,0);
    if(!r.error && r.attention)readBlock(true,0);
    for(auto &sample:samples){
        if(r.error)break;
        readBlock(false,sample[0]);
        if(!r.error && r.crc!=sample[1])stop(0x4a);
        if(!r.error)++r.checked;
    }
    }
}
