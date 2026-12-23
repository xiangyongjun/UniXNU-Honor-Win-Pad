#define HES_PRE124 1
#include "check118.h"
#include <cassert>
int main(){
    uint32_t base=0,bad=0,words[16384];
    for(unsigned slot=0;slot<=2049;slot++){
        unsigned state=hesDecode117(true,slot,base);
        if(slot!=0x522){assert(state==1 && !base);continue;}
        assert(state==8 && base==0xbd210000);
        for(unsigned i=0;i<16384;i++)words[i]=((i&1)?7:base)^(0x9e3779b9u*i);
        assert(hesCheck118(words,base,7,bad)==8 && !bad);
        assert(hesCheck118(words,0xb8000000,7,bad)==5 && bad==8192);
    }
    assert(!hesDecode117(false,0x522,base) && !base);
}
