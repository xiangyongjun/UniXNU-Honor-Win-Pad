#pragma once
// Quiet HES boot still takes both samples and compares the handoff, HCI,
// route and ownership state. No register writes occur between observations.
struct HesBootPoll {
    static constexpr unsigned handoffMs=1, controllerMs=1, routeMs=2, registryMs=1;
    unsigned left, cap, next=1;
    unsigned delay(){
        const unsigned ms=left<next ? left : next;
        left-=ms;
        next=next*2<cap ? next*2 : cap;
        return ms;
    }
    // The node may already exist. Retry an empty or concurrently changed
    // iterator, never accept a mismatched property or a different provider.
    template<class Read,class Sleep>
    static unsigned observer(unsigned code,Read read,Sleep sleep,unsigned &tries){
        HesBootPoll poll{1250,100};
        while(poll.left && (code==3 || code==4 || code==6)){
            sleep(poll.delay());
            ++tries;
            code=read();
        }
        return code;
    }
};
