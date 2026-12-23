// Included inside CanoeDispatch. Shared power/route transitions take the
// exclusive lease. Ring owners never take diskLock while servicing their CQ.
    thread_call_t peer=nullptr;
    unsigned cores[2]{},served[2]{},live=0,peak=0,stop=0;
    bool joined=false,acceptPeer=false,waiting=false,primaryActive=false;
    struct Lane {
        CanoeDispatch *host;
        hesufs::CanoeMcq state;
        unsigned q,first,base;
        volatile unsigned *mem;
        unsigned pop(hesufs::CanoePool::Job &job){
            if(__atomic_load_n(&host->stop,__ATOMIC_ACQUIRE))return host->pool.slots;
            if(first==host->pool.slots)return host->pop(job);
            unsigned id=first;first=host->pool.slots;job=host->pool.job[id];return id;
        }
        void ready(unsigned id){
            __atomic_sub_fetch(&host->live,1u,__ATOMIC_RELAXED);
            __atomic_add_fetch(&host->served[q],1u,__ATOMIC_RELAXED);
            host->ready(id);
        }
        bool current(){
            return !__atomic_load_n(&host->stop,__ATOMIC_ACQUIRE) && canoeIO.current();
        }
        bool held(){return current() && !diskIO.load(hesGrPage+0x48);}
        unsigned rd(unsigned a){return canoeIO.rd(a);}
        unsigned snapshotRead(unsigned a){return canoeIO.snapshotRead(a);}
        void snapshotEnd(){canoeIO.snapshotEnd();}
        void wr(unsigned a,unsigned v){
            if(a>=state.op(0) && a<state.op(state.rings) && (a&255)==4){
                unsigned n=__atomic_add_fetch(&host->live,1u,__ATOMIC_RELAXED);
                unsigned old=__atomic_load_n(&host->peak,__ATOMIC_RELAXED);
                while(n>old && !__atomic_compare_exchange_n(&host->peak,&old,n,false,
                      __ATOMIC_RELAXED,__ATOMIC_RELAXED)){}
            }
            canoeIO.wr(a,v);
        }
        void syncData(unsigned off,unsigned len){canoeIO.syncData(off,len);}
        void wait(unsigned attempt,bool poll){canoeIO.waitQueue(q,state.pos[q],attempt,poll);}
        void execute(){
            uint64_t mpidr;
            __asm__ volatile("mrs %0, mpidr_el1":"=r"(mpidr));
            // HES DT: six CPUs at 0..0x500, two at 0x10000..0x10100.
            unsigned cpu=((mpidr>>16)&255)*6+((mpidr>>8)&255);
            if(cpu<8)__atomic_fetch_or(&host->cores[q],1u<<cpu,__ATOMIC_RELAXED);
            if(!state.pump(*this,*this,q)){
                // A peer aborting in current() reports cancellation (10).
                // Preserve the fault that actually stopped the controller.
                unsigned none=0;
                __atomic_compare_exchange_n(&host->stop,&none,state.failed,false,
                                            __ATOMIC_RELEASE,__ATOMIC_RELAXED);
            }
        }
    } lanes[2]{};
    static void other(thread_call_param_t ctx,thread_call_param_t){
        auto &s=*static_cast<CanoeDispatch *>(ctx);
        s.lanes[1].execute();
        IOLockLock(s.gate);
        s.joined=true;
        if(s.primaryActive && s.lanes[1].state.completed<s.lanes[1].state.budgetFor(1) &&
           !__atomic_load_n(&s.stop,__ATOMIC_ACQUIRE)){
            s.acceptPeer=true;
            s.launchPeer();
        }
        if(s.waiting)IOLockWakeup(s.gate,&s.joined,true);
        IOLockUnlock(s.gate);
    }
    // Under gate, reserve the next job before it can be consumed by SQ0.
    // A second reader may arrive after the first doorbell has already rung.
    void launchPeer(){
        if(!acceptPeer || !pool.n)return;
        acceptPeer=false;
        joined=false;
        lanes[1].first=take();
        thread_call_enter(peer);
    }
    bool concurrent(){
        auto &io=canoeIO;
        auto &e=io.engine;
        if((io.base&(pool.bytes-1)) || io.base<0xbd220000 ||
           io.base>0xc0000000-pool.bytes || !e.drained(io,true,3u))return e.fault(17);
        IOLockLock(gate);
        joined=true;stop=live=peak=0;
        for(unsigned q=0;q<2;q++){
            lanes[q]={this,e,q,q?pool.slots:take(),io.base,io.mem};
            auto &local=lanes[q].state;
            local.completedMask=local.pollCompleted=local.completed=local.peak=local.refills=0;
        }
        IOLockUnlock(gate);
        IOLockLock(io.signal);
        io.split=io.interrupts;
        if(!io.arm(2)){
            io.split=false;io.disarm(2);IOLockUnlock(io.signal);return e.fault(9);
        }
        IOLockUnlock(io.signal);
        hesRingsActive=true;
        IOLockUnlock(diskLock);
        IOLockLock(gate);
        primaryActive=acceptPeer=true;launchPeer();
        IOLockUnlock(gate);
        lanes[0].execute();
        IOLockLock(gate);
        primaryActive=acceptPeer=false;
        // Let SQ0 service late demand while CQ1 drains, without extending
        // the per-lane command budget or reacquiring the shared lease.
        while(!joined){
            if(pool.n && lanes[0].state.completed<e.budgetFor(0) && !__atomic_load_n(&stop,__ATOMIC_ACQUIRE)){
                lanes[0].first=take();
                IOLockUnlock(gate);
                lanes[0].execute();
                IOLockLock(gate);
            }else{
                waiting=true;
                IOLockSleep(gate,&joined,THREAD_UNINT);
                waiting=false;
            }
        }
        IOLockUnlock(gate);
        IOLockLock(diskLock);
        hesRingsActive=false;
        if(hesDiskWaiters)IOLockWakeup(diskLock,&hesRingsActive,false);
        IOLockLock(io.signal);
        io.split=false;
        io.misses+=io.queueTimeouts[0]+io.queueTimeouts[1];
        io.queueTimeouts[0]=io.queueTimeouts[1]=0;
        bool ok=io.disarm(2);
        IOLockUnlock(io.signal);
        if(stop)return e.fault(stop);
        if(!ok || live || !io.held())return e.fault(12);
        // Both IRQs were armed, but an unused polling CQ has no producer.
        unsigned touched=3u|lanes[0].state.completedMask|lanes[1].state.completedMask;
        for(unsigned q=0;q<e.rings;q++){
            if(!(touched&(1u<<q)))continue;
            unsigned a=e.op(q)+192;
            if(io.rd(a)&1)io.wr(a,1);
            e.pos[q]=lanes[q&1].state.pos[q];
            if(q>=2)continue;
            e.pollCompleted+=lanes[q].state.pollCompleted;
            e.completedMask|=lanes[q].state.completedMask;
            e.completed+=lanes[q].state.completed;
            e.refills+=lanes[q].state.refills;
        }
        if(io.rd(0x20)&e.event)io.wr(0x20,e.event);
        if(peak>e.peak)e.peak=peak;
        if(lanes[1].state.completed && peak>=2)++e.pairs;
        return e.drained(io,false,touched,false) || e.fault(14);
    }
