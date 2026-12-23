#pragma once
#include "HesBoard.h"
namespace hes {
// Four separate single-finger holds, clockwise from the top left. Observe
// the raw corner order, then change orientation only after the last lift.
struct Orientation {
    bool swap=false,flipX=false,flipY=false,done=false;
    unsigned first=0,second=0,step=0,current=4,held=0;
    void observe(const HesFinger *p,unsigned n){
        if(done)return;
        if(n){
            unsigned corner=4;
            if(n==1 && (p->x<maxX/8 || p->x>maxX*7/8) && (p->y<maxY/8 || p->y>maxY*7/8))
                corner=(p->x>maxX/2?1u:0u)|(p->y>maxY/2?2u:0u);
            if(current!=corner){held=0;current=corner;}
            if(corner==4)step=0;
            else if(held<6)++held;
            return;
        }
        if(current==4)return;
        unsigned c=current;current=4;
        if(held<6){step=0;return;}
        if(step==1 && ((c^first)==1 || (c^first)==2)){second=c;step=2;return;}
        if(step==2 && c==(first^3)){step=3;return;}
        if(step==3 && c==(second^3)){
            swap=(first^second)==2;
            flipX=(first&(swap?2:1))!=0;
            flipY=(first&(swap?1:2))!=0;
            done=true;
            return;
        }
        first=c;step=1;
    }
    void apply(HesFinger &p)const{
        unsigned x=p.x,y=p.y;
        if(swap){p.x=y*maxX/maxY;p.y=x*maxY/maxX;}
        if(flipX)p.x=maxX-p.x;
        if(flipY)p.y=maxY-p.y;
    }
};
}
