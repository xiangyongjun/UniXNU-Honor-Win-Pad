#include "../display/boot_poll.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>

int main(){
    constexpr unsigned pauses=HesBootPoll::handoffMs+HesBootPoll::controllerMs+
                              HesBootPoll::routeMs+HesBootPoll::registryMs;
    static_assert(pauses==5);
    for(unsigned budget:{1250u,12000u,30000u}){
        unsigned cap=budget==30000?500:100;
        HesBootPoll p{budget,cap};
        unsigned total=0,rounds=0;
        while(p.left){
            unsigned step=p.delay();
            assert(step && step<=cap);
            total+=step;
            assert(total+p.left==budget);
            ++rounds;
        }
        assert(total==budget && !p.delay() && rounds<budget/cap+10);
    }
    unsigned tries=0,elapsed=0;
    auto sleep=[&](unsigned d){assert(d && d<=100);elapsed+=d;};
    for(unsigned c:{0u,1u,2u,5u,7u})
        assert(HesBootPoll::observer(c,[]{assert(false);return 1u;},sleep,tries)==c);
    assert(!tries && !elapsed);
    unsigned reads=0;
    assert(HesBootPoll::observer(3,[&](){return ++reads==1?4u:reads==2?6u:1u;},sleep,tries)==1);
    assert(tries==3 && reads==3 && elapsed==7);
    for(unsigned c:{3u,4u,6u}){
        tries=elapsed=0;
        assert(HesBootPoll::observer(c,[c](){return c;},sleep,tries)==c);
        assert(elapsed==1250 && tries<21);
    }
    puts("HES quiet boot: 5 ms fixed sample gaps, ready, delayed, iterator change, mismatch and timeout OK");
}
