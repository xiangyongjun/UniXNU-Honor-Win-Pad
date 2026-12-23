#include "tables.h"
#include "geometry.h"
#include <cassert>
using namespace hesufs;
struct Fixture {
    alignas(4096) uint64_t words[4][512]{};
    Tables::Page pool[4]{};
    Tables t;
    Fixture() {
        for (unsigned i = 0; i < 4; i++)
            pool[i] = {words[i], 0x400000 + i * 4096};
    }
};
int main() {
    // HES D132 P1/P2. Exercise the highest window, not a real allocation.
    {
        Geometry live{0x5211, 1, 0, 0x60};
        auto widths = live.summary();
        assert(widths == 0x282424);
        unsigned input = widths >> 16, output = (widths >> 8) & 255;
        uint64_t end = 1ULL << input, top = 1ULL << output;
        uint64_t start = end - Aperture::length();
        Fixture f;
        assert(!f.t.build(f.pool, 3, input, output, start));
        assert(!f.t.build(f.pool, 4, input, output, end));
        assert(f.t.build(f.pool, 4, input, output, start));
        assert(f.words[0][1] == 0x401003);
        assert(!f.t.mapCoherentRW(end, 4096));
        assert(!f.t.mapCoherentRW(start, top));
        uint64_t pa = 0;
        for (unsigned j = 1; j <= 28; ++j) {
            auto bus = end - j * 4096;
            assert(f.t.mapCoherentRW(bus, top - j * 4096));
            assert(f.t.translateRW(bus, pa) && pa == top - j * 4096);
        }
    }
    auto ok = [](uint64_t, size_t) { return true; };
    for (unsigned width = 32; width <= 48; width++) {
        Fixture f;
        auto &t = f.t;
        unsigned n = width <= 39 ? 3 : 4;
        uint64_t b = (1ULL << width) - Aperture::length();
        assert(t.build(f.pool, n, width, 40, b));
        assert(t.root() == 0x400000 && t.window() == b);
        assert(!t.mapCoherentRW(b, 0x400000) && !t.mapCoherentRW(b, 1ULL << 40));
        assert(!t.mapCoherentRW(b - 4096, 4096) && !t.mapCoherentRW(b + 28 * 4096, 4096));
        uint64_t pa = 0;
        for (unsigned j = 0; j < 28; j++) {
            uint64_t p = 0x800000000ULL + j * 8192;
            assert(t.mapCoherentRW(b + j * 4096, p));
            assert(!t.mapCoherentRW(b + j * 4096, p));
            assert(t.translateRW(b + j * 4096, pa) && pa == p);
        }
        assert(f.words[n - 1][484] == 0x0060000800000f47ULL);
        assert(t.update(b, 28 * 4096, false, ok));
        f.words[n - 1][511] ^= 128;
        assert(!t.update(b, 28 * 4096, true, ok) && t.translateRW(b, pa));
        f.words[n - 1][511] ^= 128;
        assert(t.update(b, 28 * 4096, true, ok) && !t.translateRW(b, pa));
        assert(t.mapCoherentRW(b, 0x10000) && !t.mapCoherentRW(b + 4096, 0x10000));
        assert(!t.update(b, 4096, true, [](uint64_t, size_t) { return false; }));
        assert(!t.root() && !t.mapCoherentRW(b, 0x10000));
    }
    Fixture f;
    assert(!f.t.build(f.pool, 3, 36, 40, 0x1ff000));
    f.words[2][123] = 1;
    assert(!f.t.build(f.pool, 3, 36, 40, 0x200000) && !f.words[0][0]);
    f.words[2][123] = 0;
    assert(f.t.build(f.pool, 3, 36, 40, 0x200000));
    assert(f.words[0][0] == 0x401003 && f.words[1][1] == 0x402003);
    f.words[0][0] = 0;
    assert(!f.t.mapCoherentRW(0x200000, 4096));
}
