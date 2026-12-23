#include "check118.h"
#include <cassert>
int main(){
    uint32_t words[16384],bad;
    for(unsigned i=0;i<16384;i++)words[i]=((i&1)?123u:0xb8000000u)^(0x9e3779b9u*i);
    assert(hesCheck118(words,0xb8000000,123,bad)==8&&!bad);
    assert(hesCheck118(words,0xb8010000,123,bad)==5&&bad==8192);
    assert(hesCheck118(words,0xb8000000,125,bad)==5&&bad==8192);
    words[0]++; words[16383]++;
    assert(hesCheck118(words,0xb8000000,123,bad)==5&&bad==2);
}
