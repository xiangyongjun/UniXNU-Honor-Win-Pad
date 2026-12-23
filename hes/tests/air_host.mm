// This translation unit is built only by test-air-tiles.py. Resolve the
// recorded draw-state reference against a live host PSO, never an arbitrary
// address in the PM4 stream.
#if !NM_V2_HOST_TEST
#error Host mock required
#endif
#include "NativeAdrenoMetalV2.mm"

extern "C" const uint32_t *hes_air_draw_state(id<MTLRenderPipelineState> state,
                                               uint64_t va, uint32_t words) {
    if (![state isKindOfClass:[NMV2RenderPipelineState class]]) return nullptr;
    NMV2RenderPipelineState *pso = (NMV2RenderPipelineState *)state;
    if (!words || (va & 3) || !pso->_sdsSlab || pso->_sdsVa != va || pso->_sdsDwords != words)
        return nullptr;
    const auto &res = pso->_sdsSlab->_res;
    if (!res.cpu_ptr || va < res.gpu_va) return nullptr;
    const uint64_t offset = va - res.gpu_va;
    if (offset > res.size_bytes || words > (res.size_bytes-offset)/4) return nullptr;
    return (const uint32_t *)((const uint8_t *)res.cpu_ptr + offset);
}
