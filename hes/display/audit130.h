#pragma once
#include <stdint.h>
struct Audit130 {
    uint32_t tr,tm,run,task,hcs,ie,cbar,sctlr,base,memory,is,fsr;
    unsigned diff(const Audit130 &b) const {
        return (tr!=b.tr || tm!=b.tm) |
            ((run!=b.run || task!=b.task)<<1) |
            ((hcs!=b.hcs || ie!=b.ie)<<2) |
            ((cbar!=b.cbar || sctlr!=b.sctlr)<<3) |
            ((base!=b.base || memory!=b.memory)<<4) |
            ((is!=b.is || fsr!=b.fsr)<<5);
    }
};
