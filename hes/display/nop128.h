#pragma once
#include <stdint.h>
// CPU-only scratch. Numeric addresses model an identity mapping; never submit.
struct HesNop128 {
    uint32_t trd[8];
    uint8_t request[32], response[32];
};
static_assert(sizeof(HesNop128)==96,"scratch layout");
static unsigned hesPlan128(HesNop128 &n,unsigned state,unsigned memory,
                           uint32_t base,uint64_t transfer,uint64_t task){
    n={};
    if(state!=7 && state!=8)return 1;
    if(memory!=8 || base<0xbd220000u || base>=0xc0000000u || (base&65535))return 2;
    for(unsigned i=0;i<2;i++){
        uint64_t q=i?task:transfer;
        if(!q || (q&1023) || (q<base+65536ULL && q+1024>base))return 3;
    }
    if(task==transfer)return 3;
    // Model slot 0, UCD at +4096, response at +512. Offsets in DWORDs.
    n.trd[0]=0x11000000u;
    n.trd[2]=15;
    n.trd[4]=base+4096;
    n.trd[6]=(128u<<16)|8u;
    for(unsigned i=0;i<32;i++)n.response[i]=0xff;
    return 4; // constructed only
}
enum class HesPoll128 { Pending, Timeout, ControllerError, InvalidResponse, Complete };
static inline HesPoll128 hesPoll128(const HesNop128 &n,bool pending,bool fault,
                                     uint64_t elapsed,uint64_t limit){
    if(fault)return HesPoll128::ControllerError;
    if(pending)return elapsed>=limit?HesPoll128::Timeout:HesPoll128::Pending;
    const uint8_t *p=n.response;
    if((n.trd[2]&255)!=0 || p[0]!=0x20 || p[3]!=n.request[3] ||
       p[6] || p[7] || p[8] || p[10] || p[11])return HesPoll128::InvalidResponse;
    return HesPoll128::Complete;
}
