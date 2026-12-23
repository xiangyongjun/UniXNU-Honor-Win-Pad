#include "event154.h"
#include <cassert>
using namespace hesusb;
int main(){
    alignas(4096) uint32_t p[1024]{};
    EventRing ring;
    EventRing::Batch b;
    unsigned acks=0;
    auto ack=[&](unsigned n){acks+=n;return true;};
    auto unchanged=[&](){assert(!b.words&&!b.devices&&!b.endpoints&&!b.last&&!acks&&!ring.position());};
    assert(ring.poll(p,0,b,ack)==EventRing::empty);
    for(uint32_t n=1;n<65536;++n){
        if(n<=4096 && !(n&3))continue;
        assert(ring.poll(p,n,b,ack)==EventRing::invalidCount);
    }
    assert(ring.poll(p,0x80000004,b,ack)==EventRing::invalidCount);
    assert(ring.poll(p+1,4,b,ack)==EventRing::invalidCount);
    assert(ring.poll(nullptr,4,b,ack)==EventRing::invalidCount);
    unchanged();
    p[0]=0x101;
    const struct Case{unsigned word; EventRing::Result result;} cases[]={
          {0xb01,EventRing::overflow},{0x901,EventRing::busError},{0x1040,EventRing::busError},
          {0x7,EventRing::unsupported},{0xc01,EventRing::unsupported},{0,EventRing::unsupported}};
    for(auto pair : cases){
        p[1]=pair.word;
        assert(ring.poll(p,8,b,ack)==pair.result);
        unchanged();
    }
    assert(ring.poll(p,4,b,[](unsigned){return false;})==EventRing::failedAck);
    unchanged();
    for(auto &word:p)word=0x201;
    assert(ring.poll(p,4092,b,ack)==EventRing::consumed && b.words==1023 && ring.position()==4092);
    p[1023]=0x101;p[0]=0x7e;p[1]=0x40;
    assert(ring.poll(p,12,b,ack)==EventRing::consumed && ring.position()==8);
    assert(b.devices==2 && b.endpoints==0x80000001 && b.words==3 && b.last==0x40);
    assert(ring.poll(p,4096,b,ack)==EventRing::consumed && b.words==1024 && ring.position()==8);
    assert(acks==8200);
}
