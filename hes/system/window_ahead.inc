// cacheLock_ protects the predictor and the existing stream slots. One
// low-priority job across all volumes may borrow one spare DMA slot.
    unsigned nextRead_=0, sequential_=0, runPages_=0, generation_=0;
    unsigned readEnd_=0, target_=0, covered_=0;
    bool stopping_=false;
    unsigned trackBegin(UInt64 block,UInt64 nblks){
        IOLockLock(cacheLock_);
        unsigned start=unsigned(block/8);
        if(((block|nblks)&7) || start!=nextRead_){
            ++generation_;sequential_=runPages_=target_=covered_=0;
        }
        if(!((block|nblks)&7)){
            nextRead_=unsigned((block+nblks)/8);
            if(sequential_<3)++sequential_;
            if(runPages_<512)runPages_+=unsigned(nblks/8);
        }else nextRead_=~0u;
        unsigned token=generation_;
        IOLockUnlock(cacheLock_);
        return token;
    }
    void trackEnd(unsigned token,UInt64 end,bool success){
        IOLockLock(cacheLock_);
        if(!success){
            ++generation_;sequential_=runPages_=target_=covered_=0;
        }
        if(stopping_ || token!=generation_ || end!=UInt64(nextRead_)*8 ||
           sequential_<3 || runPages_<16 || nextRead_>=capacityBlks_/8){
            IOLockUnlock(cacheLock_);return;
        }
        unsigned left=unsigned(capacityBlks_/8)-nextRead_;
        unsigned width=runPages_>=256?512:runPages_>=128?224:runPages_>=64?112:56;
        // Outstanding speculation is charged once and repaid only on
        // first use. Keep one probe extent so a new stream can recover.
        if(backgroundDebt_>=512)width=capacity_;
        else if(backgroundDebt_>=256)width/=2;
        unsigned ceiling=hesAheadCeiling();
        if(width>ceiling)width=ceiling;
        readEnd_=nextRead_;
        target_=readEnd_+(width<left?width:left);
        if(covered_>=target_ || (target_-covered_<capacity_/2 && target_<capacityBlks_/8)){
            IOLockUnlock(cacheLock_);return;
        }
        unsigned free=0;
        if(!__atomic_compare_exchange_n(&hesAheadBusy,&free,1u,false,__ATOMIC_ACQUIRE,__ATOMIC_RELAXED)){
            IOLockUnlock(cacheLock_);return;
        }
        retain();
        IOLockUnlock(cacheLock_);
        if(!hesAheadCall)hesAheadCall=thread_call_allocate_with_priority(
            runAhead,nullptr,THREAD_CALL_PRIORITY_LOW);
        if(hesAheadCall)thread_call_enter1(hesAheadCall,this);
        else{
            __atomic_store_n(&hesAheadBusy,0u,__ATOMIC_RELEASE);
            release();
        }
    }
    static void runAhead(thread_call_param_t,thread_call_param_t arg){
        auto *win=static_cast<HesWindow *>(arg);
        win->fillAhead();
        __atomic_store_n(&hesAheadBusy,0u,__ATOMIC_RELEASE);
        win->release();
    }
    void fillAhead(){
        IOLockLock(cacheLock_);
        __atomic_add_fetch(hesAheadStats,1u,__ATOMIC_RELAXED);
        const unsigned token=generation_;
        unsigned at=readEnd_;
        // Limit each callback even if demand keeps extending the window.
        for(unsigned issued=0;issued<20 && !stopping_ && token==generation_ && at<target_;){
            if(at<nextRead_)at=nextRead_;
            if(at>=target_)break;
            unsigned count=target_-at;
            if(count>capacity_)count=capacity_;
            if(count>512-at%512)count=512-at%512;
            unsigned skip=0;
            for(unsigned i=0;i<streamCount_;i++){
                auto &s=streams_[i];
                unsigned distance=at-s.start;
                if(distance<s.count && s.count-distance>skip)skip=s.count-distance;
                if(s.count && s.start>at && s.start-at<count)count=s.start-at;
            }
            if(skip){at+=skip;covered_=at;continue;}
            // Avoid submitting a tiny tail on each single-page cache hit.
            if(!issued && count<capacity_/2 && at+count==target_ && target_<capacityBlks_/8)break;
            IOLockUnlock(cacheLock_);
            unsigned id=hesWideSpare(spec_.first+at,count);
            if(id>=dmaSlots_){
                __atomic_add_fetch(hesAheadStats+4,1u,__ATOMIC_RELAXED);return;
            }
            ++issued;
            const unsigned char *data=hesWideWait(id);
            if(!data){
                __atomic_add_fetch(hesAheadStats+6,1u,__ATOMIC_RELAXED);return;
            }
            __atomic_add_fetch(hesAheadStats+1,count,__ATOMIC_RELAXED);
            __atomic_add_fetch(&hesAheadPages,count,__ATOMIC_RELAXED);
            IOLockLock(cacheLock_);
            backgroundDebt_+=count;
            if(backgroundDebt_>1024)backgroundDebt_=1024;
            unsigned victim=streamCount_,age=0;
            if(!stopping_ && generation_==token && nextRead_<at+count){
                // Demand may have advanced while the spare DMA was in flight.
                // Charge the whole transfer, publish only the unconsumed suffix.
                if(nextRead_>at){
                    unsigned prefix=nextRead_-at;
                    data+=prefix*4096;
                    at+=prefix;
                    count-=prefix;
                    __atomic_add_fetch(hesAheadStats+5,prefix,__ATOMIC_RELAXED);
                }
                for(unsigned i=0;i<streamCount_;i++){
                    const auto &s=streams_[i];
                    if(s.count && s.start<at+count && s.start+s.count>at){
                        victim=streamCount_;break;
                    }
                    if(s.count && s.start<target_ && s.start+s.count>readEnd_)continue;
                    if(!s.count && s.stamp)continue; // foreground fill in progress
                    unsigned elapsed=s.stamp?clock_-s.stamp:~0u;
                    if(elapsed>age){victim=i;age=elapsed;}
                }
            }
            if(victim<streamCount_){
                // Untrusted until the normal read path verifies each page.
                auto &s=streams_[victim];
                memcpy(ahead_+victim*capacity_*4096,data,count*4096);
                __atomic_add_fetch(hesAheadStats+2,count,__ATOMIC_RELAXED);
                covered_=at+count;
                s=Stream{};s.start=at;s.count=count;s.stamp=++clock_;
                s.speculative=(1u<<count)-1;
            }
            IOLockUnlock(cacheLock_);
            hesWideRelease(id);
            if(victim==streamCount_){
                __atomic_add_fetch(hesAheadStats+5,count,__ATOMIC_RELAXED);return;
            }
            at+=count;
            IOLockLock(cacheLock_);
        }
        IOLockUnlock(cacheLock_);
    }
