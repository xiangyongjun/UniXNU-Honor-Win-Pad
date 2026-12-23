#pragma once
#include <stdint.h>
// One-based 64 KiB slot in [0xb8000000, 0xc0000000).
static unsigned hesDecode117(bool found, uint32_t slot, uint32_t &base) {
    base=0;
    if (!found) return 0;
    if (!slot || slot>2048) return 1;
#ifdef HES_PRE126
    if(slot<0x523)return 1;
#elif defined(HES_PRE124)
    if(slot!=0x522)return 1; // D123 zero-based slot 0x521.
#endif
    base=0xb8000000u+((slot-1)<<16);
    return 8;
}
