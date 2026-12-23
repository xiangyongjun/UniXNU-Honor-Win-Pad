#include "route109.h"
extern "C" {
#include "hes_read.h"
}

static bool mapped(uint64_t page) {
    uint64_t el, saved, par;
    asm volatile("mrs %0, CurrentEL" : "=r"(el));
    if(el!=4)return false;
    asm volatile("mrs %0, par_el1\n"
                 "at s1e1r, %2\n"
                 "isb\n"
                 "mrs %1, par_el1\n"
                 "msr par_el1, %0\n"
                 "isb" : "=&r"(saved),"=&r"(par) : "r"(page) : "memory");
    return devicePage(par,page);
}
extern "C" uint64_t hes_compare_route(struct hes_reader *r) {
#ifndef HES_REPORT
#define HES_REPORT Summary
#endif
    auto ready=[](){return mapped(gr0Base);};
    auto read=[](unsigned off) {
        uint32_t v=*reinterpret_cast<volatile const uint32_t *>(gr0Base+off);
        asm volatile("dsb sy" ::: "memory");
        return v;
    };
    auto result=compareRoute<Report::HES_REPORT>(ready, read, [r](){return hes_test_windows(r);});
#ifdef HES_BANK_MODE
    if(result==0x41098800002d0406ULL && ready()) {
        HesRoute s={};
        if(hesRoute(s,read)==8)return bankMode(s,mapped,read);
    }
    return 0x410c000000000004ULL;
#else
    return result;
#endif
}
