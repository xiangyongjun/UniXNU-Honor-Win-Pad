#include "hold117.h"
#include <cassert>
int main(){
    uint32_t b=1;
    assert(!hesDecode117(false,1,b)&&!b);
    for(unsigned i=1;i<=2048;i++)
        assert(hesDecode117(true,i,b)==8 && b==0xb8000000u+(i-1)*65536);
    assert(hesDecode117(true,0,b)==1&&!b);
    assert(hesDecode117(true,2049,b)==1&&!b);
    assert(hesDecode117(true,UINT32_MAX,b)==1&&!b);
}
