#include <initializer_list>
#include <cassert>
#include <cstddef>
#include "../ufs/wired.h"
#include "trial187.h"
using namespace hesusb;
int main(){
    alignas(4096) uint32_t ring[1024]{};
    Trb162::Page page{};
    uint32_t data[10]{};
    Replay187 host{ring,page,Report154(data,187)};
    Session161 session;
    assert(session.run(host,ring,32)==Session161::delivered);
    assert(host.commands==19 && host.pos==28 && host.released);
    for(unsigned pos:{3u,10u,14u,18u,25u}){
        host.pos=pos;
        host.direction=1;
        page.ctrl=0x853;
        page.size=pos==3?8:pos==14?9:pos==25?96:18;
        uint8_t device[]={18,1,0,2,0,0,0,64,0x34,0x12,1,0,0,1,0,0,0,1};
        uint8_t config[]={9,2,18,0,1,1,0,0x80,50,9,4,0,0,0,255,0,0,0};
        for(unsigned i=0;i<page.size;i++)
            page.bytes[i]=pos==25?host.report.text[i]:pos<=10?device[i]:config[i];
        auto original=page.bytes[0];
        page.bytes[0]=0xff;
        assert(host.count()==~0u && host.pos==pos);
        page.bytes[0]=original;
        host.direction=0;
        assert(host.count()==~0u);
        host.direction=1;
        assert(host.count()==4);
    }
}
