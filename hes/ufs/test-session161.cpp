#include "../usb/ep161.h"
#include "../usb/session161.h"
#include <cassert>
#include <cstring>
using namespace hesusb;
struct Model {
    alignas(4096) uint32_t page[1024]{0x101,0x201,0x40,0x42,0x40,0x42,0x40,0x42,0x40};
    Ep161 ep;
    unsigned mode,phase=0,acks=0,waits=0,checks=0;
    bool fenced=false,held=false,freed=false,halted=false,detached=false;
    bool owns(const volatile uint32_t *p){assert(p==page);return mode!=1 && !(mode==2 && ++checks>=5);}
    unsigned count(){return mode==3?0:mode==4?4097:mode==5?40:36;}
    void acquire(){}
    void releaseFence(){fenced=true;}
    void waitOneMs(){++waits;}
    bool cancel(){phase=0;return mode!=6;}
    bool connect(){return mode!=7;}
    bool onEndpoint(unsigned word,Control160 &c,bool &done){
        if(mode==8)return false;
        assert(word==(phase%2?0x42u:0x40u));
        uint8_t requests[][8]={{0,5,12},{0,9,1},{0xc0,0x5a,0x45,0x48,0,0,96}};
        if(phase%2 || phase==6){
            if(!ep.finish(c,word==0x42,phase==5?(mode==14?95:96):0,done))return false;
            assert(done==(phase==6));
        }else{
            uint32_t words[10]{};
            Report154 report(words,159);
            ep.begin(c,requests[phase/2],8,0x1234,1,&report);
            auto &r=ep.response();
            if(phase==4)assert(r.size==96 && !memcmp(r.bytes,report.text,96));
            else assert(r.action==Control160::status);
        }
        ++phase;
        return true;
    }
    bool ack(unsigned n){assert(fenced && n==count());++acks;return mode!=9;}
    bool halt(unsigned n){assert(n==100);return halted=mode!=10;}
    bool detachAndSync(unsigned n){assert(n==100 && halted);return detached=mode!=11;}
    void freeDetached(){assert(detached && !held);freed=true;}
    void retain(){assert(!freed);held=true;}
};
int main(){
    using S=Session161;
    for(unsigned m=0;m<15;m++){
        Model io{};io.mode=m;
        if(m==5)io.page[9]=0xb01;
        if(m==12)io.page[2]=0x44;
        if(m==13)io.page[1]=0x901;
        S s;
        assert(s.run(io,io.page+1,3)==S::refused);
        auto out=s.run(io,io.page,3);
        assert(s.run(io,io.page,3)==S::refused);
        assert(io.freed!=io.held && io.held==s.quarantined);
        if(m==1 || m==2 || m==10 || m==11)assert(out==S::lost && io.held);
        else if(m==3)assert(out==S::timeout && io.waits==3);
        else if(m==4 || m==5 || m==13)assert(out==S::malformed && !io.acks && !s.events);
        else if(m)assert(out==S::transferError);
        else assert(out==S::delivered && s.events==9 && s.resets==1 && io.acks==1);
    }
}
