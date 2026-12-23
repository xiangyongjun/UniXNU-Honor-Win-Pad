#include "../usb/trial192.h"
#include "../usb/cb3_243.h"
#include <cassert>
#include <initializer_list>

using namespace hesusb;

struct TestPort {
    unsigned count=0,fail=0,events=0;
    unsigned pending(){return events;}
    bool next(){return ++count!=fail;}
    bool halt(){assert(count==1);return next();}
    bool halted(){assert(count==2 || count==6);return next();}
    bool arm(){assert(count==8);return next();}
};
int main(){
    ControlDeadline243 deadline;
    assert(deadline.limit==40000 && !deadline.canSleep(31999,10));
    assert(deadline.canSleep(32000,10) && !deadline.canSleep(33900,17));
    deadline.observe(39000,0,0);
    assert(!deadline.addressed && deadline.limit==40000);
    deadline.observe(39980,28,0);
    assert(deadline.canSleep(39981,0x41) && deadline.limit==79980);
    deadline.observe(43100,0,0);
    deadline.observe(43120,29,0);
    assert(deadline.limit==79980 && !deadline.configured);
    deadline.observe(45120,29,1);
    deadline.observe(47120,29,0);
    deadline.observe(47121,29,1);
    assert(deadline.limit==2445120 && deadline.configured && deadline.canSleep(50000,0x51));
    alignas(4096) volatile uint32_t ring[1024]{};
    Trb162::Page page{};
    for(unsigned event:{0u,1u,0x101u,0x201u,0x40u,0x901u,0xb01u,0x103u}){
        for(unsigned stage:{10u,14u,12u,13u,0x63u,0x68u}){
            for(unsigned attempt=0;attempt<3;attempt++){
                for(unsigned fault=0;fault<=10;fault++){
                    TestPort port{0,fault};
                    auto current=[&](){return port.next();};
                    auto reset=[&](){assert(port.count==4);return port.next();};
                    for(auto &w:ring)w=~0u;
                    page.ctrl=0xc23;page.lo=4;page.hi=1;page.size=96;
                    for(auto &c:page.bytes)c=0xaa;
                    assert(restartStream243(stage,event,0,attempt,port,current,reset,ring,page)==stage && !port.count);
                    if(stage==10){
                        page.ctrl=0;
                        assert(restartStream243(stage,event,126,attempt,port,current,reset,ring,page)==stage && !port.count);
                        for(unsigned pending:{4u,~0u}){
                            port.events=pending;
                            assert(restartStream243(stage,event,0,attempt,port,current,reset,ring,page)==stage && !port.count);
                        }
                        port.events=0;
                    }
                    auto ret=restartStream243(stage,event,stage==10?0:126,attempt,port,current,reset,ring,page);
                    const bool allowed=stage==10 ? !event && !attempt :
                        stage==14 && (event==1 || event==0x101) && attempt<2;
                    if(!allowed)assert(ret==stage && !port.count);
                    else if(fault)assert(ret==(fault<=3?0x71u:fault<=7?0x72u:0x73u) && port.count==fault);
                    else assert(!ret && port.count==10);
                    bool cleared=allowed && (!fault || fault>=8);
                    for(auto &w:ring)assert(w==(cleared?0:~0u));
                    for(auto &c:page.bytes)assert(c==(cleared?0:0xaa));
                    assert(page.ctrl==(cleared || stage==10?0u:0xc23u) && page.size==(cleared?0u:96u));
                }
            }
        }
    }
}
