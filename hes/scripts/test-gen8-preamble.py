"""Compile the actual NativeMetal gfx policy with stub device properties."""
from pathlib import Path
import subprocess
import tempfile

src = (Path(__file__).resolve().parents[2] /
       'NativeMetal/cpp/air-to-nir/src/air_to_nir_cabi.cpp').read_text()
start = src.index('#ifdef NM_HES_A840_ONLY', src.index('NmAirStatus nm_air_compiler_create('))
gate = src[start:src.index('    auto *ctx =',start)]
start = src.index('#ifdef NM_HES_A840_ONLY',src.index('fd_dev_info_raw(&ctx->dev_id)'))
gen = src[start:src.index('    if (!info',start)]
start = src.index('if (!preamble_consts_disabled()')
policy = src[start:src.index('struct ir3_compiler_options', start)]
code = """
#include <cassert>
enum { NM_AIR_CHIP_ADRENO_740=740, NM_AIR_CHIP_ADRENO_750=750,
       NM_AIR_CHIP_ADRENO_810=810, NM_AIR_CHIP_ADRENO_840=840 };
enum { NM_AIR_ERR_UNSUPPORTED_CHIP = -1 };
int generation(int chip_id) {
""" + gate + gen + """
    return want_gen;
}
struct Device { struct { bool load_shader_consts_via_preamble; } props; };
struct Context { Device dev_info, dev_info_gfx; };
int main() {
    int chips[] = {740,750,810,840};
#ifdef NM_HES_A840_ONLY
    assert(generation(0)==-1);
    for (int id : chips) assert(generation(id)==(id==840 ? 8 : -1));
#else
    for (int id : chips) assert(generation(id)==(id>=800 ? 8 : 7));
#endif
    for (int chip_id : chips) for (int flags=0; flags<4; ++flags) {
        int want_gen=generation(chip_id);
        if(want_gen<0) continue;
        Context c{}, *ctx=&c;
        auto preamble_consts_disabled = [&]{return flags & 1;};
        auto a740_preamble_consts_enabled = [&]{return flags & 2;};
""" + policy + """
        assert(!c.dev_info.props.load_shader_consts_via_preamble);
        assert(c.dev_info_gfx.props.load_shader_consts_via_preamble ==
               (!(flags&1) && (chip_id!=740 || (flags&2))));
    }
}
"""
with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp)/'policy'
    for opts in ([], ['-DNM_HES_A840_ONLY=1']):
        subprocess.run(['c++','-std=c++17',*opts,'-x','c++','-','-o',exe],
                       input=code, text=True, check=True)
        subprocess.run([exe], check=True)
print('Generic and HES-only AIR chip gates and graphics policies passed')
