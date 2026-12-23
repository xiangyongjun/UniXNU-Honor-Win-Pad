#include "nop128.h"
#include <cassert>
#include <cstring>
static void testTimeline();
int main(){
    testTimeline();
    HesNop128 n;
    auto plan=[&](unsigned s,unsigned m,uint32_t base,uint64_t q){
        return hesPlan128(n,s,m,base,q,0xc2382000);
    };
    assert(plan(2,8,0xbf510000,0xc2381000)==1);
    assert(plan(7,0,0xbf510000,0xc2381000)==2);
    assert(plan(7,8,0xbf510001,0xc2381000)==2);
    assert(plan(7,8,0xbf510000,0xbf51fc00)==3);
    assert(plan(7,8,0xbf510000,0xc2382000)==3);
    assert(plan(7,8,0xbf510000,0xc2381000)==4);
    const uint32_t expected[8]={0x11000000,0,15,0,0xbf511000,0,0x00800008,0};
    assert(!memcmp(n.trd,expected,32));
    for(auto b:n.request)assert(!b);
    using R=HesPoll128;
    assert(hesPoll128(n,true,false,99,100)==R::Pending);
    assert(hesPoll128(n,true,false,100,100)==R::Timeout);
    assert(hesPoll128(n,false,true,2,100)==R::ControllerError);
    assert(hesPoll128(n,false,false,2,100)==R::InvalidResponse);
    memset(n.response,0,32);n.response[0]=0x20;
    assert(hesPoll128(n,false,false,2,100)==R::InvalidResponse);
    n.trd[2]=0;
    assert(hesPoll128(n,false,false,2,100)==R::Complete);
    for(unsigned i=0;i<12;i++)if(i==0||i==3||i==6||i==7||i==8||i>=10){
        n.response[i]^=1;
        assert(hesPoll128(n,false,false,2,100)==R::InvalidResponse);
        n.response[i]^=1;
    }
}

// Synthetic controller timeline. Never reuse a timed-out request.
struct Timeline128 {
    HesNop128 n{};
    HesPoll128 result=HesPoll128::Pending;
    Timeline128(){
        assert(hesPlan128(n,7,8,0xbf510000,0xc2381000,0xc2382000)==4);
    }
    void tick(unsigned time,bool done,bool fault){
        if(result!=HesPoll128::Pending)return;
        if(done){
            memset(n.response,0,sizeof(n.response));
            n.response[0]=0x20;
            n.trd[2]=0;
        }
        result=hesPoll128(n,!done,fault,time,100);
    }
};
static void testTimeline(){
    using R=HesPoll128;
    Timeline128 ok,late,error;
    for(unsigned t=0;t<=110;t++){
        ok.tick(t,t==75,false);
        late.tick(t,t==101,false);
        error.tick(t,t==75,t==75);
    }
    assert(ok.result==R::Complete);
    assert(late.result==R::Timeout && late.n.trd[2]==15);
    assert(error.result==R::ControllerError);
}
