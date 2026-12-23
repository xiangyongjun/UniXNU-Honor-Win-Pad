extern "C++" {
#include "../ufs/canoe_perf.h"
// PDP channel 0 has a single writer in HES. No I/O or queue lock is
// acquired by this worker. Firmware retains its own thermal/level limits.
struct HesPerfWorker {
    hesufs::CanoePerf perf{};
    struct Window {
        IOMemoryMap *mapping=nullptr;
        volatile unsigned *base=nullptr;
        bool open(uint64_t pa,unsigned size){
            IODeviceMemory *mem=IODeviceMemory::withRange(pa,size);
            if(!mem)return false;
            mapping=mem->map(kIOMapAnywhere|kIOMapInhibitCache);
            mem->release();
            if(!mapping || mapping->getLength()<size)return false;
            base=reinterpret_cast<volatile unsigned *>(mapping->getVirtualAddress());
            return base!=nullptr;
        }
        void close(){if(mapping)mapping->release();mapping=nullptr;base=nullptr;}
    } sram,tx,temp[2];
    thread_call_t task=nullptr;
    unsigned stats[7]{},scheduled=0,last=0,idle=0,previous=0;
    hesufs::CanoeGovernor policy{};
    unsigned read(unsigned off){
        unsigned v=sram.base[(256+off)/4];
        __asm__ volatile("dsb ld" ::: "memory");return v;
    }
    void write(unsigned off,unsigned v){sram.base[(256+off)/4]=v;}
    void ring(){
        __asm__ volatile("dsb sy" ::: "memory");
        tx.base[0x104/4]=1;
        __asm__ volatile("dsb sy" ::: "memory");
    }
    void delay(unsigned us){if(us>=1000)IOSleep((us+999)/1000);else IODelay(us);}
    int temperature(){
        int peak=-1000;
        for(unsigned d=0;d<2;d++){
            int domain=-1000;
            for(unsigned i=0;i<(d?4u:12u);i++){
                unsigned raw=temp[d].base[0xa0/4+i];
                if(raw==~0u || !(raw&(1u<<21)))continue;
                int t=int((raw&4095)^2048)-2048;
                if(t>domain)domain=t;
            }
            if(domain<0)return -1000;
            if(domain>peak)peak=domain;
        }
        return peak;
    }
    void report(unsigned target,int peak){
        unsigned values[]={perf.version,perf.error,target,perf.cpu[0].frequency(perf.cpu[0].current),
            perf.cpu[1].frequency(perf.cpu[1].current),perf.changes,unsigned(peak)};
        for(unsigned j=0;j<7;j++)__atomic_store_n(stats+j,values[j],__ATOMIC_RELEASE);
    }
    void stop(){
        sram.close();tx.close();temp[0].close();temp[1].close();
        // Leave scheduled set. No retry on a mailbox of uncertain ownership.
    }
    void kick(){
        if(!task || __atomic_load_n(&scheduled,__ATOMIC_ACQUIRE) ||
           __atomic_exchange_n(&scheduled,1u,__ATOMIC_ACQ_REL))return;
#if defined(HES_STORE_PROBE) && defined(HES_UFS_IDLE_OPP)
        if(__atomic_load_n(hes_dock_snapshot,__ATOMIC_ACQUIRE)){
            uint64_t end=0;clock_interval_to_deadline(5,1000000,&end);
            thread_call_enter_delayed(task,end);
            return;
        }
#endif
        thread_call_enter(task);
    }
    void sample(){
        if(!sram.base){
            if(!sram.open(0x81f08000,512) || !tx.open(0x19980000,768) ||
               !temp[0].open(0xc22a000,512) || !temp[1].open(0xc22c000,512))perf.fail(12);
            else perf.probe(*this);
            if(perf.error){report(0,-1000);stop();return;}
        }
        unsigned ops=__atomic_load_n(&canoeIO.submittedCommands,__ATOMIC_ACQUIRE);
        unsigned delta=ops-last;last=ops;
        bool desktop=false;
#if defined(HES_STORE_PROBE) && defined(HES_UFS_IDLE_OPP)
        desktop=__atomic_load_n(hes_dock_snapshot,__ATOMIC_ACQUIRE)!=0;
#endif
        idle=delta?0:idle+1;
        int peak=temperature();
        unsigned mode=policy.select(desktop,delta,peak,__atomic_load_n(&storageFail,__ATOMIC_ACQUIRE)!=0);
        if(mode!=previous || (!mode && (perf.cpu[0].owned || perf.cpu[1].owned))){
            perf.apply(*this,mode);
        }
        previous=mode;
        report(mode,peak);
        if(perf.error){stop();return;}
        if(idle && !perf.cpu[0].owned && !perf.cpu[1].owned){
            __atomic_store_n(&scheduled,0u,__ATOMIC_RELEASE);
            if(__atomic_load_n(&canoeIO.submittedCommands,__ATOMIC_ACQUIRE)!=ops)kick();
            return;
        }
        uint64_t end=0;clock_interval_to_deadline(desktop?5:50,1000000,&end);
        thread_call_enter_delayed(task,end);
    }
    static void run(thread_call_param_t p,thread_call_param_t){
        static_cast<HesPerfWorker *>(p)->sample();
    }
    void start(){
        task=thread_call_allocate_with_options(run,this,THREAD_CALL_PRIORITY_KERNEL,THREAD_CALL_OPTIONS_ONCE);
        if(!task){perf.fail(13);report(0,-1000);}
    }
};
static HesPerfWorker hesPerf{};
}
#define HES_PDP_READ_ACTIVITY() hesPerf.kick()
