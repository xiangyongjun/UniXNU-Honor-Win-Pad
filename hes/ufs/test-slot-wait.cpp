#include "slot_wait.h"
#include <cassert>
using namespace hesufs;
struct Sim {
    SlotWait w;
    unsigned sleeps=0,wakes=0,drains=0,mode=0;
    uint64_t time=10;
    static Sim &get(void *c){return *static_cast<Sim *>(c);}
    SlotScheduler ops(){
        return {this,[](void*)->uint64_t{return 42;},
            [](void *c,unsigned ms){return get(c).time+ms;},
            [](void *c){return get(c).time;},
            [](void *c,void *event,uint64_t end){
                auto &s=get(c);
                assert(event==&s.w && end==5010);
                ++s.sleeps;
                s.time+=1000;
                if(s.mode==1)return false;
                if(s.sleeps==3 && s.mode!=2)s.w.signal(s.mode==3?7:42,s.mode!=4);
                return true;
            },
            [](void *c,void *event){assert(event==&get(c).w);++get(c).wakes;},
            [](void *c,uint64_t id,uint64_t end){
                auto &s=get(c);
                assert(id==42 && end==5010);
                ++s.drains;
                if(s.mode==6)s.time=end;
                return s.mode!=5;
            }};
    }
};
int main(){
    SlotIds ids,edge(UINT64_MAX-1);
    assert(ids.next()==1 && ids.next()==2);
    assert(edge.next()==UINT64_MAX && !edge.next() && !edge.next());
    for(unsigned i=0;i<=8;i++){
        Sim s;s.mode=i;
        assert(!s.w.arm() && !s.w.bind({}));
        assert(s.w.bind(s.ops()) && !s.w.bind(s.ops()));
        assert(s.w.arm()==42 && !s.w.arm());
        if(i==7)s.w.signal(42,true);
        assert(s.w.wait(i==8?1:42,5000)==(i==0 || i==7));
        if(i==2)assert(s.sleeps==5 && !s.drains);
        if(i>=7)assert(!s.sleeps);
        if(i==0)assert(s.sleeps==3 && s.wakes==1 && s.drains==1);
        s.w.signal(42,true);
        assert(!s.w.wait(42,5000) && !s.w.arm());
    }
}
