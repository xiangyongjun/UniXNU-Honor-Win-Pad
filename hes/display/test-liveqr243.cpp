#include "liveqr243.h"
#include <cstdio>
#include <vector>
#include <cassert>
int main(int argc,char **argv){
    std::vector<uint32_t> frame(panelW*panelH,0xff081433);
    uint32_t words[10]={0x38,0xa5030085,0,0x24300000,0,0,0xd0038071,0xbc4c8280,0xbfbff00a,0x8000800f};
    Qr154(Report154(words,243)).drawPair(frame.data(),false);
    Checkpoint243 c;
    LiveQr243 live;
    c.open(frame.data());
    c.mark(1); c.mark(22); c.mark(38);
    c.sample(3,0x8005); c.sample(10,0x801a);
    c.irq(1); c.irq(12); c.dma(15,0); c.side(15,1);
    c.progress(0,false); c.progress(1,false);
    live.refresh(c);
    c.progress(2,argc>1);
    for(unsigned y=1654;y<1666;y++)for(unsigned x=1200;x<1392;x++){
        unsigned start=argc>1?1312:1200;
        unsigned color=argc>1?0xffffbd4a:0xff68fff0;
        assert(frame[y*panelW+x]==(x>=start && x<start+80?color:0xff081433));
    }
    if(argc==1){c.progress(3,false);c.sample(5,0);}
    unsigned trace=(3u<<24)|(argc>1?48u:((1u<<26)|32u|(32u<<6)|(32u<<12)|(34u<<18)));
    live.refresh(c,trace);
    auto prior=frame;
    live.refresh(c,trace);
    c.close(); live.refresh(c);
    assert(prior==frame);
    printf("P5\n%u %u\n255\n",panelW,panelH);
    for(auto v:frame)putchar((v>>8)&255);
}
