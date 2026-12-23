#pragma once
#include "hold117.h"
static unsigned hesCheck118(const volatile uint32_t *words,uint32_t base,uint32_t tag,uint32_t &bad){
    bad=0;
#ifdef HES_EXIT_RECORD
    constexpr unsigned count=16384-16;
#else
    constexpr unsigned count=16384;
#endif
    for(uint32_t i=0;i<count;i++){
        uint32_t expected=(i&1 ? tag : base) ^ (0x9e3779b9u*i);
        if(words[i]!=expected) ++bad;
    }
    return bad?5:8;
}
