#include "card.h"
#include <cassert>
#include <vector>
int main(){
    std::vector<uint32_t> mem(panelW*panelH+2,0x12345678);
    auto *p=mem.data()+1;
    for(unsigned frame=1;frame<=frames;frame++){
        paintPanel(p,frame);
        assert(p[1090*panelW+79+53*frame]==0xff49e5cb);
        assert(p[1090*panelW+80+53*frame]==0xff0c1729);
        assert(p[800*panelW+80]!=p[800*panelW+1359]);
        statusCard(p+100*panelW,frame==frames?8:7,frame);
        assert(p[100*panelW]==(frame==frames?0xff006653:0xff9f303a));
        assert(p[99*panelW]==0xff0c1729 && p[300*panelW]==0xff0c1729);
        assert(p[236*panelW+628]==0xffffffff);
        assert(p[236*panelW+916]!=0xffffffff);
        assert(p[140*panelW+1180]==(frame==frames?0xffffffff:0xff9f303a));
        assert(mem.front()==0x12345678 && mem.back()==mem.front());
    }
}
