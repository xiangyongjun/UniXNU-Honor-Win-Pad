#include "apps193.h"
#include <atomic>
#include <cassert>
#include <thread>
using namespace hesufs;

int main(){
    using Gate=Apps193;
    std::atomic<unsigned> phase{0};
    Registry owner{};
    Start152 startup;
    uint64_t pages[6]{};
    std::thread worker([&](){
        auto result=Gate::observe([&](){
            phase.store(1);
            while(phase.load()!=2)std::this_thread::yield();
        });
        assert(result==Gate::checked);
    });
    while(!phase.load())std::this_thread::yield();
    assert(Gate::observe([](){assert(false);})==Gate::contention);
    assert(Gate::ufs(owner).status==Gate::contention);
    assert(Gate::usb(startup,owner,{},0,0,nullptr,pages)==Gate::contention);
    phase.store(2);
    worker.join();
    assert(Gate::ufs(owner).status==Gate::unavailable);
    assert(Gate::observe([](){})==Gate::checked);
}
