#include "card.h"
#include "ufs107.h"
#include <cassert>
#include <vector>
int main(){
    constexpr unsigned offsets[]={8,0,0x34,0x30,0x300,0x60,0x58,0x50,0x54,0x58};
    uint32_t data[]={0x400,0xd5c7031f,1,0x10f,0,1,0,0x10004000,1,0};
    std::vector<uint32_t> pixels(panelW*panelH,0x12345678);
    for(unsigned j=0;j<=10;j++){
        unsigned n=0;
        HesUfsSample s={};
        unsigned result=hesSample(s,[&](unsigned off){
            assert(n<10 && off==offsets[n]);
            uint32_t v=data[n];
            return n++==j?(j==8?0xffffffffU:v^1):v;
        });
        assert(n==(j<5?j+1:10));
        assert(result==(j<6?j+1:(j==6||j==9)?7:j==10?9:8));
        for(unsigned pass=1;pass<=2;pass++)
            hesPanel(pixels.data(),pass==1?340:1060,pass,result,s);
        assert(pixels[339*panelW]==0x12345678 && pixels[1760*panelW]==0x12345678);
        assert(pixels[360*panelW+85]==(result==9?0xff50efbc:0xffffbd4a));
    }
}
