#include <initializer_list>
#include "reset_time243.h"
#include <cassert>
using R=hesusb::ResetTime243;
int main(){
    constexpr unsigned bit=1u<<30;
    R r{};
    assert(r.photo()==R::unavailable && !r.ticket());
    assert(r.begin());
    unsigned early=r.ticket();
    assert(!early);
    r.finish(1000,1250,1000);
    assert(r.photo()==0xbb0fa000);
    r.sample(early,2,1900,bit);
    r.sample(r.ticket(),2,1249,bit);
    r.sample(r.ticket(),1,2049,bit);
    r.sample(r.ticket(),2,2049,~0u);
    assert(r.photo()==0xbb0fa000);
    auto prior=r.ticket();
    r.sample(prior,2,2049,bit);
    r.sample(prior,3,4050,0);
    assert(r.photo()==0xbb0faa00);
    r.sample(r.ticket(),2,2100,0);
    r.sample(r.ticket(),3,4050,0);
    assert(r.photo()==0xbb0faa1d);
    assert(!r.begin() && r.photo()==R::multiple && !r.ticket());
    R overlap{};
    assert(overlap.begin() && !overlap.begin());
    overlap.finish(0,100,1000);
    assert(overlap.photo()==R::multiple);
    R raced{};
    assert(raced.begin());
    raced.finish(0,100,1000);
    prior=raced.ticket();
    assert(!raced.begin());
    raced.sample(prior,3,200,bit);
    assert(raced.photo()==R::multiple);
    for(unsigned hz:{0u,1000u}){
        R bad{};
        assert(bad.begin());
        bad.finish(1000,hz?999:1000,hz);
        assert(bad.photo()==R::badClock && !bad.ticket());
    }
    for(unsigned t=0;t<5200;t++){
        R s{};
        assert(s.begin());
        const uint64_t ticks=uint64_t(t)*19200;
        s.finish(0,ticks,19200000);
        unsigned expected=0xbb000000|((t<4095?t:4095)<<12);
        assert(s.photo()==expected);
        s.sample(s.ticket(),2,ticks*2,0);
        s.sample(s.ticket(),3,ticks*2,bit);
        unsigned code=t<3000?1+t/100:31;
        assert(s.photo()==(expected|(code<<6)|32|code));
    }
    assert(R::ms(~uint64_t(0),19200000)==4095);
}
