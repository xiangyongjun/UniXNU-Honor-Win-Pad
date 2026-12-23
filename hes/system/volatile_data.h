#pragma once
#include "SeedDisk.h"

// HES boots a 16 GiB logical APFS Data image without a backing store. Move
// its imported pages into the ordinary writable RAM disk after seedIdentity,
// before publishing the media. Only the page index (32 MiB) is dense.
template<class Ops>
static bool hesVolatileData(SeedDisk &seed, RamSparseDisk &disk, Ops &ops)
{
    if (seed.bytes != (1ULL << 34) || disk.bytes != seed.bytes || disk.pages ||
        disk.resident || !seed.index || !seed.page || seed.count > seed.capacity ||
        seed.count > seed.bytes / 4096 || seed.resident != seed.count * 4096)
        return false;
    const uint64_t slots = seed.bytes / 4096;
    for (uint64_t i = 0; i < seed.count; ++i) {
        if (!seed.page[i] || seed.index[i] >= slots ||
            (i && seed.index[i - 1] >= seed.index[i]))
            return false;
    }
    auto pages = static_cast<uint8_t **>(ops.zero(slots * sizeof(uint8_t *)));
    if (!pages) return false;
    for (uint64_t i = 0; i < seed.count; ++i)
        pages[seed.index[i]] = seed.page[i];
    disk.pages = pages;
    disk.resident = seed.resident;
    const uint64_t capacity = seed.capacity ? seed.capacity : 1;
    ops.release(seed.index, capacity * sizeof(uint64_t));
    ops.release(seed.page, capacity * sizeof(uint8_t *));
    seed = {};
    return true;
}
