#pragma once
#include "checkpoint243.h"
#include "report154.h"

// Owned by the existing fallback worker. No bus reads, no waits in callbacks.
// Each published field is atomic; the collection is a best-effort snapshot.
struct LiveQr243 {
    uint32_t last[10]{};
    __attribute__((noinline)) void refresh(const Checkpoint243 &state,unsigned trace=0){
        auto base=__atomic_load_n(&state.screen,__ATOMIC_ACQUIRE);
        if(!base)return;
        uint32_t words[10];
        state.snapshot(words);
        // Before EP0 keep all checkpoints. Later replace the low 32 marks.
        if(trace){words[6]|=1u<<29;words[7]=trace;}
        bool changed=false;
        for(unsigned i=0;i<10;i++){
            changed|=last[i]!=words[i];
            last[i]=words[i];
        }
        if(!changed)return;
        Report154 record(words,0xde00);
        Qr154(record).drawPair(base,true);
        __atomic_thread_fence(__ATOMIC_SEQ_CST);
    }
};
