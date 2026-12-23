#pragma once
#include "host.h"
namespace hesufs {
// A dedicated, already leased window for the four descriptor pools only.
// The domain owner excludes all other reservations before granting the lease.
class Aperture {
    uint64_t base = 0;
    unsigned used = 0;
    static constexpr size_t offset(unsigned i) {
        size_t n = 0;
        for (unsigned j = 0; j < i; ++j)
            n += rounded(j);
        return n;
    }

  public:
    Aperture() = default;
    Aperture(const Aperture &) = delete;
    static constexpr size_t length() { return offset(Count); }
    bool attach(uint64_t start, size_t size, const Domain &d) {
        if (base || !d.ready() || (start & 4095) || start < 4096 || size != length() ||
            start > d.mask || size - 1 > d.mask - start)
            return false;
        base = start;
        return true;
    }
    uint64_t reserveIova(size_t size) {
        if (!base)
            return 0;
        for (unsigned i = 0; i < Count; i++) {
            if (rounded(i) == size && !(used & (1u << i))) {
                used |= 1u << i;
                return base + offset(i);
            }
        }
        return 0;
    }
    bool freeIova(uint64_t bus, size_t size) {
        for (unsigned i = 0; i < Count; i++) {
            if ((used & (1u << i)) && bus == base + offset(i) && size == rounded(i)) {
                used &= ~(1u << i);
                return true;
            }
        }
        return false;
    }
};
static_assert(Aperture::length() == 28 * 4096);
} // namespace hesufs
