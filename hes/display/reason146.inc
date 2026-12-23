extern "C++" {
#include "row.h"
#include "reason146.h"
}
extern "C" vm_offset_t ml_io_map(vm_offset_t,vm_size_t);
extern volatile uint32_t hes_frame_count, hes_frame_state;
#ifdef HES_SYSTEM_ROOT
extern "C" unsigned hes_pid1_seq, hes_pid1_fcntl, hes_pid1_code, hes_gui_events, hes_message_ready;
extern "C" char hes_first_message[391];
extern "C" unsigned hes_panic_sent;
extern "C" uint64_t hes_irq_peak;
extern "C" unsigned hes_irq_slow;
extern "C" unsigned hes_preempt_slow, hes_preempt_first[6];
extern "C" unsigned hes_take(char *);
extern "C" unsigned hes_drops;
extern "C" volatile int native_owner_data_stage, native_owner_data_status, native_owner_boot_shim_stage, native_owner_boot_shim_status, native_gpu_addon_files, native_gpu_addon_failed;
extern volatile int native_owner_root_accepted,native_owner_root_decision;
extern volatile int native_owner_cache_stage,native_owner_cache_status;
#endif
static void hesReason146(volatile uint32_t *screen){
    static unsigned once;
    if(__atomic_exchange_n(&once,1u,__ATOMIC_RELAXED))return;
    Reason146 r;
    auto sync=[](){__asm__ volatile("dsb sy" ::: "memory");};
    auto show=[&](unsigned err){
#ifdef HES_RAM_RETURN
        for(unsigned i=panelW*1780;i<panelW*1890;i++)screen[i]=0xff081433;
        hesRow(screen,1790,'F',r.remaining,err);
#ifdef HES_SYSTEM_ROOT
        for(unsigned i=panelW*1310;i<panelW*1394;i++)screen[i]=0xff101d32;
        for(unsigned i=panelW*1416;i<panelW*1500;i++)screen[i]=0xff101d32;
        hesRow(screen,1310,'B',native_owner_root_accepted,native_owner_root_decision);
        hesRow(screen,1416,'C',native_owner_cache_stage,native_owner_cache_status);
#endif
#else
        for(unsigned i=panelW*340;i<panelW*1200;i++)screen[i]=0xff081433;
        cardText(screen,panelW,85,370,"D146",20,0xffffbd4a);
        hesRow(screen,540,'A',err,r.status);
        hesRow(screen,680,'B',r.feature,r.kid);
        hesRow(screen,820,'C',r.before,r.after);
        hesRow(screen,960,'D',r.remaining,hes_frame_count);
#endif
        sync();
    };
    if(hes_frame_state!=8||hes_frame_count!=hesBootFrames){show(20);return;}
    auto psci=[](unsigned fid,unsigned arg)->unsigned{
        register uint64_t x0 __asm__("x0")=fid,x1 __asm__("x1")=arg,x2 __asm__("x2")=0,x3 __asm__("x3")=0;
        __asm__ volatile("smc #0" : "+r"(x0),"+r"(x1),"+r"(x2),"+r"(x3) :: "memory","cc","x4","x5","x6","x7","x8","x9","x10","x11","x12","x13","x14","x15","x16","x17");
        return unsigned(x0);
    };
    unsigned err=r.run([](unsigned pa,unsigned size){
        return reinterpret_cast<volatile uint32_t *>(ml_io_map(pa,size));
    },sync,[](unsigned ms){IOSleep(ms);},psci,show);
    show(err);
    IOLog("HES D146 err %u status %x before %x after %x\n",err,r.status,r.before,r.after);
}
