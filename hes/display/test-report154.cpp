#include "report154.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
int main(){
    uint32_t words[10]={0x67,0x80007,2,0,0x340,5,0x100ff,0xe0,0x400,15};
    Report154 r(words);
    Qr154 qr(r);
    puts(r.text);
    for(unsigned y=0;y<37;y++){
        for(unsigned x=0;x<37;x++)putchar(qr.dark(x,y)?'1':'0');
        putchar('\n');
    }
    constexpr unsigned width=1440,height=2304;
    auto frame=static_cast<uint32_t*>(calloc(width*height,4));
    assert(frame);
    qr.draw(frame,width,height);
    for(unsigned y=0;y<height;y++)for(unsigned x=0;x<width;x++){
        unsigned i=x-(width-585)/2,j=y-1250;
        auto val=frame[y*width+x];
        if(i>=585 || j>=585)assert(val==0);
        else if(i<52 || i>=533 || j<52 || j>=533)assert(val==0xffffffff);
        else assert(val==(qr.dark(i/13-4,j/13-4)?0xff000000u:0xffffffffu));
    }
    free(frame);
}
