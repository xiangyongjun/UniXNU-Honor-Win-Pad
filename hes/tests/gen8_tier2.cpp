// Gen8-specific checks for the NativeMetal Tier-2 descriptor and IB split fixes.
#define NM_PM4_GEN 8
#define nm nm_g8
#include "pm4_a740/pm4_gen_symbols.h"
#include "pm4_a740/a8xx_config.hpp"
#include "pm4_a740/ib_writer.hpp"
#include "pm4_a740/descriptors_a740.h"
#include "a8xx_enums.xml.h"
#include "a8xx_descriptors.xml.h"
#include <cassert>
#include <cstdio>
#include <string>
#include "native_metal/command_batch.h"
#include "adreno_pm4.xml.h"

static uint32_t lastWrite(const nm::pm4::SegmentedBatch &batch, uint32_t reg) {
    const auto &s = batch.segments.at(1);
    const auto *words = batch.words.data() + s.word_offset;
    bool written = false;
    uint32_t result = 0;
    for (unsigned i = 0; i < s.word_count;) {
        const uint32_t header = words[i++];
        const unsigned type = header >> 28;
        assert(type == 4 || type == 7);
        const unsigned n = header & (type == 4 ? 127u : 0x7fffu);
        assert(n <= s.word_count - i);
        const unsigned delta = reg - ((header >> 8) & 0x3ffffu);
        if (type == 4 && delta < n) {
            result = words[i + delta];
            written = true;
        }
        i += n;
    }
    assert(written);
    return result;
}

static void testUbwcBarrier() {
    // Isolate the dependency itself. Do not count a clean at the end of the
    // submission after the consumer has already sampled the wrong clear color.
    for(unsigned dst:{unsigned(NM_STAGE_COMPUTE),unsigned(NM_STAGE_FRAGMENT),
                      unsigned(NM_STAGE_COLOR_OUTPUT),unsigned(NM_STAGE_DEPTH_STENCIL)}){
     nm::pm4::IbLimits lim{};
     lim.emit_ib1_preamble=false;lim.chip_id=NM_ADRENO840_CHIP_ID;
     nm::pm4::IbWriter w(lim);
     const uint32_t cs[]={0,1,1,1};
     assert(w.ensure_budget(192,0,0,0)==NM_EMIT_OK);
     assert(w.emit_a740_barrier(true,true,true)==NM_EMIT_OK);
     assert(w.emit_pkt7(CP_EXEC_CS,cs,4)==NM_EMIT_OK);
     w.mark_dirty(nm::pm4::IbWriter::NM_DIRTY_IMAGE_WRITE);
     assert(w.emit_a740_barrier_ex(true,true,true,NM_STAGE_COMPUTE,dst,1u|2u)==NM_EMIT_OK);
     assert(w.emit_pkt7(CP_EXEC_CS,cs,4)==NM_EMIT_OK);
     nm::pm4::SegmentedBatch out;
     assert(w.finish(out)==NM_EMIT_OK);
     unsigned markers=0;std::string in;
     for(size_t i=0;i<out.words.size();){
        const uint32_t h=out.words[i++];
        const uint32_t op=(h>>16)&127,n=(h>>28)==7?h&32767:h&127;
        assert(((h>>28)==4 || (h>>28)==7) && i+n<=out.words.size());
        if((h>>28)==7 && op==CP_EXEC_CS)++markers;
        if((h>>28)==7 && markers==1){
           if(op==CP_EVENT_WRITE7 && n){
              const auto ev=out.words[i]&63;
              if(ev==CACHE_CLEAN)in+='C';
              if(ev==CACHE_FLUSH7)in+='F';
              if(ev==CACHE_INVALIDATE7)in+='I';
              if(ev==CCU_CLEAN_COLOR)in+='b';
              if(ev==CCU_INVALIDATE_COLOR)in+='x';
              if(ev==CCU_CLEAN_DEPTH)in+='d';
              if(ev==CCU_INVALIDATE_DEPTH)in+='y';
           }
           if(op==CP_WAIT_FOR_IDLE)in+='W';
           if(op==CP_WAIT_MEM_WRITES)in+='M';
           if(op==CP_CCHE_INVALIDATE)in+='H';
        }
        i+=n;
     }
     fprintf(stderr,"HES UBWC compute to %u dependency %s\n",dst,in.c_str());
     assert(markers==2 && in.find('F')==std::string::npos);
     const auto expected=dst==NM_STAGE_COLOR_OUTPUT ? "bCMWxIW" :
                         dst==NM_STAGE_DEPTH_STENCIL ? "dCMWyIW" : "CMWIW";
     assert(in.find(expected)!=std::string::npos);
    }
}

void test_hes_tier2() {
    testUbwcBarrier();
    using namespace nm::pm4;
    uint32_t desc[16];
    memset(desc, 0xff, sizeof(desc));
    assert(nm_a740_pack_null_texture_descriptor(nullptr) == NM_EMIT_ERR_INVALID_ARGUMENT);
    assert(nm_a740_pack_null_texture_descriptor(desc) == NM_EMIT_OK);
    for (unsigned i = 0; i < 16; ++i) if (i != 1 && i != 3) assert(!desc[i]);
    assert(desc[1] == (uint32_t(A6XX_TEX_BUFFER) << A8XX_TEX_MEMOBJ_1_TYPE__SHIFT));
#define FIELD3(k) ((desc[3] & A8XX_TEX_MEMOBJ_3_##k##__MASK) >> A8XX_TEX_MEMOBJ_3_##k##__SHIFT)
    assert(FIELD3(FMT) == FMT6_8_8_8_8_UNORM);
    assert(FIELD3(SWIZ_X) == A8XX_SWIZ_ZERO && FIELD3(SWIZ_Y) == A8XX_SWIZ_ZERO);
    assert(FIELD3(SWIZ_Z) == A8XX_SWIZ_ZERO && FIELD3(SWIZ_W) == A8XX_SWIZ_ZERO);
#undef FIELD3
    IbLimits limits{};
    limits.max_dwords_per_ib = 768;
    limits.chip_id = NM_ADRENO840_CHIP_ID;
    IbWriter writer(limits);
    assert(writer.ensure_budget(64, 2, 0, NM_IB_SEG_CONTAINS_RENDER_PASS) == NM_EMIT_OK);
    const uint64_t addresses[2] = {0x12340004000ull, 0x23450008000ull};
    for (unsigned i = 0; i < 2; ++i) {
        const NmResourceToken resource{901u + i, 1u, NM_RES_DESCRIPTOR_POOL, 0u};
        assert(writer.add_bo_ref(resource) == NM_EMIT_OK);
        assert(emit_graphics_bindless(writer, 2 + i, addresses[i], true) == NM_EMIT_OK);
        writer.set_graphics_bindless(2 + i, addresses[i], resource);
    }
    assert(writer.prepare_segment_for_pass(700, 2, 0, NM_IB_SEG_CONTAINS_RENDER_PASS) == NM_EMIT_OK);
    SegmentedBatch batch{};
    assert(writer.finish(batch) == NM_EMIT_OK && batch.segments.size() == 2);
    assert(batch.segments[1].bo_ref_count == 2);
    for (unsigned i = 0; i < 2; ++i) {
        auto expected = __SP_GFX_BINDLESS_BASE_DESCRIPTOR<NM_PM4_CHIP>(
            2 + i, {.desc_size = BINDLESS_DESCRIPTOR_64B, .qword = addresses[i]});
        assert((lastWrite(batch, expected.reg) |
                (uint64_t(lastWrite(batch, expected.reg + 1)) << 32)) == expected.value);
    }
    puts("A840 Tier-2 null RGBA, texture and sampler restore after IB split passed");
}
