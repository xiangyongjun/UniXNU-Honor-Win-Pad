#pragma once
#include "volatile_data.h"

static const uint8_t hesRamZero[4096] = {};

// Only the HES volatile 16 GiB disk uses this pool. Its gate serializes
// requests, and no pointer into a page survives an I/O. Keep the slots
// packed so a discard can always free the last batch, even for random LBAs.
class HesRamPages {
    struct Slot {
        uint8_t data[4096];
        uint32_t index;
        uint8_t pad[60]; // cache-line stride, 63 slots per 256 KiB
    };
    struct Batch {
        Slot slots[63];
        Batch *prev;
    };
    static_assert(sizeof(Batch) <= 256 * 1024 && sizeof(Batch) > 32 * 1024, "large allocation");
    static_assert(offsetof(Slot, data) == 0, "page address identifies its slot");
    Batch *tail = nullptr;
    Batch *spare = nullptr; // retained only within one write request
    unsigned used = 0;
    unsigned peakBand = 0;
    unsigned reclaimedBand = 0;

    void pop(bool reuse = false) {
        if (--used) return;
        Batch *old = tail;
        tail = old->prev;
        used = tail ? 63 : 0;
        if (reuse && !spare) spare = old;
        else IOFree(old, sizeof(Batch));
    }

    void drop(RamSparseDisk &disk, uint32_t index, bool reuse = false) {
        auto *page = disk.pages[index];
        Slot &last = tail->slots[used - 1];
        if (page != last.data) {
            // The disk contains only pointers to the first field of a Slot.
            auto *dst = reinterpret_cast<Slot *>(page);
            memcpy(dst->data, last.data, sizeof(last.data));
            dst->index = last.index;
            disk.pages[last.index] = dst->data;
        }
        disk.pages[index] = nullptr;
        disk.resident -= 4096;
        pop(reuse);
    }

public:
    bool enabled = false;
    unsigned trims = 0, zeros = 0;

    // seedImportSparse immediately overwrites all 4096 bytes. For a write,
    // zero a new partial page before it can become visible to another I/O.
    uint8_t *allocate() {
        if (!tail || used == 63) {
            auto *next = spare ? spare : static_cast<Batch *>(IOMalloc(sizeof(Batch)));
            spare = nullptr;
            if (!next) return nullptr;
            next->prev = tail;
            tail = next;
            used = 0;
        }
        return tail->slots[used++].data;
    }

    void indexSeed(const SeedDisk &seed) {
        for (uint64_t i = 0; i < seed.count; ++i)
            reinterpret_cast<Slot *>(seed.page[i])->index = static_cast<uint32_t>(seed.index[i]);
    }

    void clear() {
        while (tail) {
            used = 1;
            pop();
        }
    }

    template<class Ops>
    uint64_t write(RamSparseDisk &disk, uint64_t offset, uint64_t length, Ops &ops, bool &oom) {
        oom = false;
        if (!disk.pages || offset > disk.bytes || length > disk.bytes - offset) return 0;
        uint64_t done = 0;
        while (done < length) {
            const uint64_t at = offset + done;
            const uint32_t i = at / 4096, skip = at & 4095;
            const uint64_t n = length - done < 4096 - skip ? length - done : 4096 - skip;
            const bool fresh = !disk.pages[i];
            uint8_t *page = fresh ? allocate() : disk.pages[i];
            if (!page) { oom = true; break; }
            if (fresh && n != 4096) memset(page, 0, 4096);
            const uint64_t got = ops.read(done, page + skip, n);
            if (!got || got > n) {
                if (fresh) pop();
                break;
            }
            if (fresh) {
                if (n == 4096 && got < n) memset(page + got, 0, n - got);
                tail->slots[used - 1].index = i;
                disk.pages[i] = page;
                disk.resident += 4096;
            }
            if (!page[skip] && !memcmp(page, hesRamZero, 4096)) {
                drop(disk, i, true);
                ++zeros;
            }
            done += got;
            if (got != n) break;
        }
        if (spare) {
            IOFree(spare, sizeof(Batch));
            spare = nullptr;
        }
        return done;
    }

    template<class Extent>
    bool unmap(RamSparseDisk &disk, const Extent *ranges, uint32_t count) {
        if (!disk.pages || (count && !ranges)) return false;
        const uint64_t limit = disk.bytes / 512;
        for (uint32_t k = 0; k < count; ++k) {
            if (ranges[k].blockStart > limit ||
                ranges[k].blockCount > limit - ranges[k].blockStart) return false;
        }
        for (uint32_t k = 0; k < count; ++k) {
            const uint64_t end = ranges[k].blockStart + ranges[k].blockCount;
            for (uint64_t b = ranges[k].blockStart; b < end;) {
                uint32_t i = b / 8, sector = b & 7;
                uint64_t n = end - b < 8 - sector ? end - b : 8 - sector;
                if (disk.pages[i]) {
                    if (n != 8) memset(disk.pages[i] + sector * 512, 0, n * 512);
                    if (n == 8 || !memcmp(disk.pages[i], hesRamZero, 4096)) {
                        drop(disk, i);
                        ++trims;
                    }
                }
                b += n;
            }
        }
        return true;
    }

    // Emit at most once per new 64 MiB band for growth or reclamation.
    bool sample(uint64_t bytes) {
        unsigned band = static_cast<unsigned>(bytes >> 26);
        unsigned freed = (trims + zeros) >> 14;
        if (band <= peakBand && freed <= reclaimedBand) return false;
        if (band > peakBand) peakBand = band;
        reclaimedBand = freed;
        return true;
    }
};
