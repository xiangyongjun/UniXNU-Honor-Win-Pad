#include "../package/HesThp.h"
#include "../package/HesTouch.h"
#include <cassert>
#include <cstdio>
using hes::TouchA;
static void point(TouchA &d,int id,int x,int y) {
    d.push(3,0x35,x); d.push(3,0x36,y); d.push(3,0x39,id); d.push(0,2,0);
}
int main(int argc,char **argv) {
    TouchA d;
    uint8_t tx[hes::maxFrame+8];
    assert(hes::readHeader(tx,8192,0x12345678) && tx[0]==0xf1 && tx[1]==0x12 && tx[2]==0x34 && tx[3]==0x56 && tx[4]==0x78 && tx[7]==0xff && tx[8199]==0xff);
    assert(!hes::readHeader(tx,8193,1) && !hes::readHeader(tx,2,UINT32_MAX));
    point(d,0,0,0); point(d,1,23039,36863);
    assert(d.push(0,0,0)==TouchA::Frame && d.count==2); d.consume();
    point(d,1,1,2); assert(d.push(0,0,0)==TouchA::Frame && d.count==1 && d.points[0].id==1); d.consume();
    d.push(0,2,0); assert(d.push(0,0,0)==TouchA::Frame && !d.count);
    point(d,2,1,2); point(d,2,3,4); assert(d.push(0,0,0)==TouchA::Cancelled && !d.count);
    d.push(3,0x35,0); assert(d.push(0,0,0)==TouchA::Cancelled);
    d.push(0,3,0); point(d,1,0,1); assert(d.push(0,0,0)==TouchA::Cancelled);
    for(int i=0;i<10;i++) point(d,i,1,1);
    assert(d.push(0,0,0)==TouchA::Frame && d.count==10); d.consume();
    d={};
    point(d,42,5,7); point(d,298,9,2);
    assert(d.push(0,0,0)==TouchA::Frame && hes::valid(d.points,2));
    const unsigned a=d.points[0].id,b=d.points[1].id;
    d.consume();
    point(d,298,10,20); point(d,42,20,30);
    assert(d.push(0,0,0)==TouchA::Frame && d.points[0].id==b && d.points[1].id==a);
    d.consume();
    point(d,0,4,4); point(d,42,6,7);
    assert(d.push(0,0,0)==TouchA::Frame && d.points[1].id==a && d.points[0].id!=b && d.points[0].id!=a);
    d.consume();
    point(d,42,1,2); point(d,42,3,4);
    assert(d.push(0,0,0)==TouchA::Cancelled && !d.active);
    point(d,-1,0,1);
    assert(d.push(0,0,0)==TouchA::Cancelled);
    for(int r=0;r<2;r++) {
        for(int i=0;i<10;i++) point(d,100+r*10+i,i,i);
        assert(d.push(0,0,0)==TouchA::Frame && d.count==10 && hes::valid(d.points,10));
        d.consume();
    }
    d.push(0,3,0);
    assert(d.push(0,0,0)==TouchA::Cancelled && !d.active);
    point(d,INT32_MAX,0,0);
    assert(d.push(0,0,0)==TouchA::Frame && d.count==1);
    d.consume();
    assert(d.push(0,0,0)==TouchA::Frame && !d.active);
    puts("HES type A touch tests passed");
    if(argc==2) {
        FILE *f=fopen(argv[1],"r"); assert(f);
        unsigned t,c,v,frames=0,max=0,releases=0,invalid=0;
        while(fscanf(f,"%x %x %x",&t,&c,&v)==3) {
            auto r=d.push(t,c,int32_t(v));
            if(r==TouchA::More) continue;
            if(r==TouchA::Cancelled) invalid++;
            else {frames++; if(d.count>max)max=d.count; if(!d.count)releases++;}
            d.consume();
        }
        fclose(f);
        printf("frames=%u max_contacts=%u releases=%u rejected=%u\n",frames,max,releases,invalid);
        return !frames || invalid || !max || !releases;
    }
}
