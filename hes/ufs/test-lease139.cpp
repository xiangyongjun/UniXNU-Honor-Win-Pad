#include "lease139.h"
#include <atomic>
#include <cassert>
#include <thread>
using namespace hesufs;
int main(){
    Slot139 slot;
    assert(!slot.take(0) && !slot.drop(0));
    for(unsigned round=0;round<32;++round){
        std::atomic<unsigned> waiting{0},winner{0};
        auto compete=[&](unsigned id){
            waiting.fetch_add(1);
            while(waiting.load()!=2)std::this_thread::yield();
            if(slot.take(id)){
                assert(winner.exchange(id)==0);
                assert(slot.owns(id));
            }else assert(!slot.drop(id));
        };
        std::thread first(compete,1),second(compete,2);
        first.join();second.join();
        assert(winner.load() && slot.drop(winner.load()));
    }
}
