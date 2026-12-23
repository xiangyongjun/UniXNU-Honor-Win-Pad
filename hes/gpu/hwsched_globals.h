// SPDX-License-Identifier: MIT
#pragma once
namespace HesSched {
// START finishes before any client can be opened. The scheduling firmware
// still fetches its privileged ring and records after TTBR0 changes.
constexpr unsigned globalSlots=32;
constexpr uint64_t globalBase=0x80000000ull, globalStride=0x200000ull;
template<class Block,class Vm>
bool mapGlobals(Block *const (&slots)[globalSlots],Vm &kernel,Vm &process,
                uint64_t *handles,unsigned &mapped,unsigned &skipped) {
    mapped=skipped=0;
    if (&kernel==&process || !handles) return false;
    for (unsigned i=0;i<globalSlots;++i) if (handles[i]) return false;
    for (unsigned i=0;i<globalSlots;++i) {
        auto *b=slots[i];
        if (!b) continue;
        const uint64_t addr=globalBase+globalStride*i;
        if (!b->used || b->gpuVA!=addr || !b->gpuHandle || !(b->flags&1) ||
            (b->flags&~0x37fu) || b->kind==5 || !b->bytes ||
            b->bytes>b->memory.bytes() || b->memory.bytes()>globalStride) return false;
        // Never make an unprivileged mapping of firmware data in a client.
        if (!(b->flags&2)) { ++skipped; continue; }
        const unsigned prot=9u|((b->flags&4)?2u:0u);
        auto matches=[&](Vm &vm,uint64_t handle) {
            uint64_t va=0; size_t bytes=0; unsigned perm=0;
            return !vm.describe(handle,&va,&bytes,&perm) && va==addr &&
                bytes==b->memory.bytes() && perm==prot;
        };
        if (!matches(kernel,b->gpuHandle) ||
            process.map(&b->memory,0,addr,prot,0,2,&handles[i]) ||
            !handles[i] || !matches(process,handles[i])) return false;
        ++mapped;
    }
    return mapped!=0;
}
}
