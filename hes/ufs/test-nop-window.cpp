#include "bootstrap_nop.h"
#include <algorithm>
#include <cassert>
using namespace hesufs;
static void event(NopWindow &w,unsigned e,uint64_t id){
    switch(e){
    case 0:w.submit(id);break;
    case 1:w.irq(id,1);break;
    case 2:w.callback(id);break;
    case 3:w.finish(id);break;
    case 4:w.timeout();break;
    }
}
int main(){
    unsigned order[]={0,1,2,3,4},count=0,passed=0;
    do {
        NopWindow w;
        assert(!w.arm(0) && w.arm(7) && !w.arm(8));
        for(unsigned e:order)event(w,e,7);
        bool ok=w.close().decode(0x20,0,0).valid();
        assert(ok==std::is_sorted(order,order+5));
        ++count;
        passed+=ok;
        assert(w.close().busy);
        assert(!w.arm(9));
    }while(std::next_permutation(order,order+5));
    assert(count==120 && passed==1);
    for(unsigned i=0;i<4;i++){
        for(unsigned kind=0;kind<3;kind++){
            NopWindow w;
            assert(w.arm(8));
            for(unsigned j=0;j<4;j++){
                if(i==j && kind==0)event(w,j,8);
                if(i==j && kind==1)assert(w.close().busy);
                event(w,j,i==j && kind==2?7:8);
            }
            assert(w.close().busy);
        }
    }
    NopWindow w;
    assert(w.arm(7) && w.submit(7) && !w.irq(7,3));
    assert(w.close().busy);
}
