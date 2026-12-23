#pragma once
#include "hes_read.h"
// Called immediately after hes_open, whose final read verified the pinned header.
static unsigned window123(struct hes_reader *r, uint8_t *base) {
    if(!r || !r->ready || !r->page || !r->sector || !base || ((uintptr_t)base&65535))return 2;
    volatile uint8_t *p=base;
    for(unsigned i=0;i<65536;i++)p[i]=(uint8_t)~r->page[i%4096];
    for(unsigned page=0;page<16;page++){
        if(r->sector(r->context,57510400ULL,base+page*4096))return 0x10+page;
        for(unsigned i=0;i<65536;i++){
            uint8_t expected=r->page[i%4096];
            if(i/4096>page)expected=(uint8_t)~expected;
            if(p[i]!=expected)return 0x20+page;
        }
    }
    return 8;
}
