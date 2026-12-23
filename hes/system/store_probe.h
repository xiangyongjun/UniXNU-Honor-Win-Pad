#pragma once
#include "../ufs/store_command.h"
namespace hesstore {
// A zero first block says nothing about ownership of the rest of the window.
enum Probe : unsigned { Match=0, Foreign=1, Damaged=2, OtherSeed=3,
                        ReadFailed=4, ZeroHeader=5, Unavailable=6 };
inline bool headerReadOnly(const Command &cmd,uint32_t bytes,const uint8_t *dst,const uint8_t *src){
    Command wanted{};
    return dst && !src && bytes==4096 && wanted.build(first,1,false) &&
           !memcmp(wanted.bytes,cmd.bytes,sizeof wanted.bytes);
}
template<class Reader>
unsigned probeHeader(Reader &reader,const uint8_t *seed,uint8_t (&header)[4096]){
    unsigned nonzero=0;
    for(unsigned i=0;i<32;i++)nonzero|=seed[i];
    if(!nonzero)return Unavailable;
    if(!reader.read(first,1,header))return ReadFailed;
    for(unsigned i=0;i<4096;i++)if(header[i])
        return unsigned(persist::checkHeader(header,pages,seed,nullptr));
    return ZeroHeader;
}
}
