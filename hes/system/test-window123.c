#include "window123.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static uint8_t storage[131072], *area;
static uint8_t header[4096];
static unsigned calls,fail,corrupt;
static int read123(void *ctx,uint64_t lba,uint8_t *out){
    (void)ctx;
    assert(lba==57510400 && out==area+4096*calls);
    if(calls++==fail)return 1;
    memcpy(out,header,4096);
    if(corrupt<65536)area[corrupt]^=1;
    return 0;
}
int main(void){
    area=(uint8_t *)(((uintptr_t)storage+65535)&~(uintptr_t)65535);
    struct hes_reader r={.sector=read123,.page=header};
    for(unsigned i=0;i<4096;i++)header[i]=(uint8_t)(i*37);
    assert(window123(&r,area)==2);
    r.ready=1;
    assert(window123(&r,area+1)==2 && !calls);
    corrupt=65536;
    for(fail=0;fail<16;fail++){
        calls=0;assert(window123(&r,area)==0x10+fail);
    }
    calls=0;assert(window123(&r,area)==8 && calls==16);
    calls=0;corrupt=65535;assert(window123(&r,area)==0x20);
    calls=0;corrupt=0;assert(window123(&r,area)==0x20);
    puts("D123 page destinations, failed reads and corruption OK");
}
