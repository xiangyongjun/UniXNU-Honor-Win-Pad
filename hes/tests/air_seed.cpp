// Exercise the runtime reader and clone ownership with an A840 desktop seed.
#include "air_to_nir/air_cache_cabi.h"
#include "air_to_nir/desktop_profiles.hpp"
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <thread>
#include <vector>
#include <string>

// Rebuild requests from the OS slices. A file count cannot detect a
// wrong runtime flag, an alias between tuples or a lost tile binding.
static bool tileBindings(const NmAirCompiledShader &shader, std::string_view name) {
    const bool writes = name.starts_with("tile_simd_blur_");
    const bool implicit = writes || name.starts_with("tile_downsample_") ||
                          name.starts_with("tile_average_luma");
    const bool shared = name.starts_with("backdrop_capture_compute_tile_");
    if (!implicit && !shared) return true;
    unsigned table = 0, texture = 0;
    for (unsigned i = 0; i < shader.reflection.binding_count; ++i) {
        auto &b = shader.reflection.bindings[i];
        if (!strcmp(b.name, "__nm_buf_va_table")) {
            ++table;
            unsigned stride = shared ? (name.ends_with("_lph") ? 8 : 16) : 0;
            if (b.kind != NM_AIR_BIND_BUFFER_CONSTANT || b.metal_index != 31 || b.desc_slot != 31 ||
                b.buffer_size != 400 || b.type_size != stride) return false;
        }
        if (b.kind == NM_AIR_BIND_TEXTURE && b.metal_index == 127) {
            ++texture;
            if (strcmp(b.name, "__nm_tile_rt0") || b.desc_slot != 159 || b.tex_dim != 2 ||
                b.access != (writes ? NM_AIR_ACCESS_WRITE : NM_AIR_ACCESS_READ)) return false;
        }
    }
    return table == 1 && texture == unsigned(implicit);
}

static bool lookup(const char *pack, const char *path, unsigned functions, unsigned ordinary,
                   unsigned variants) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f || f.tellg() <= 0) return false;
    std::vector<uint8_t> mtlb(static_cast<size_t>(f.tellg()));
    f.seekg(0);
    if (!f.read(reinterpret_cast<char *>(mtlb.data()), mtlb.size())) return false;
    NmAirFunctionDesc *entries = nullptr;
    uint32_t count = 0;
    if (nm_air_metallib_list_functions(mtlb.data(), mtlb.size(), 0, &entries, &count) != NM_AIR_OK)
        return false;
    std::set<std::string> found;
    unsigned plain = 0, typed = 0, tile = 0, high = 0, shapes = 0;
    bool ok = count == functions;
    for (unsigned i = 0; i < count && ok; ++i) {
        auto &e = entries[i];
        NmAirCompileRequest req{};
        req.metallib_bytes = mtlb.data();
        req.metallib_size = mtlb.size();
        req.function_name = e.name;
        req.flags = NM_AIR_FLAG_ALLOW_FP16 | NM_AIR_FLAG_BINDLESS |
                    NM_AIR_FLAG_SINGLE_SAMPLE | NM_AIR_FLAG_TIER2_ARGBUF;
        if (e.stage == NM_AIR_STAGE_FRAGMENT) req.flags |= NM_AIR_FLAG_FS_DESC_SET_1;
        auto lookupKey = [&](const nm::air::desktop::Tuple &fc, bool expect) {
            req.func_constants = fc.empty() ? nullptr : fc.data();
            req.func_constant_count = static_cast<uint32_t>(fc.size());
            NmAirCacheKey key{};
            NmAirCompiledShader result{};
            if (nm_air_cache_compute_key(NM_AIR_CHIP_ADRENO_840, &req, &key) != NM_AIR_OK) return false;
            auto status = nm_air_cache_load_pack_ex(pack, NM_AIR_CHIP_ADRENO_840, &key, 1, &result);
            bool valid = !expect && status == NM_AIR_CACHE_MISS;
            if (status == NM_AIR_CACHE_HIT) {
                valid = expect && result.ir3_byte_count && result.reflection.stage == e.stage &&
                        found.insert(key.hex).second && tileBindings(result, e.name);
                unsigned supplied = 0;
                for (unsigned j = 0; j < result.reflection.func_constant_count; ++j) {
                    const auto &item = result.reflection.func_constants[j];
                    if (item.required && !item.specialized) valid = false;
                    if (!item.specialized) continue;
                    ++supplied;
                    valid &= std::any_of(fc.begin(), fc.end(), [&](const auto &v) {
                        return v.index == item.index && v.type == item.type && v.size == 1;
                    });
                }
                valid &= supplied == fc.size();
                nm_air_shader_free(&result);
            }
            return valid;
        };
        auto tuples = nm::air::desktop::profiles(mtlb.data(), mtlb.size(), e.name);
        ok = lookupKey({}, tuples.empty());
        if (tuples.empty()) {
            ++plain;
            const std::string_view fn = e.name;
            if (fn.starts_with("tile_simd_blur_") || fn.starts_with("tile_downsample_") ||
                fn.starts_with("tile_average_luma")) ++tile;
            if (fn == "tile_downsample_4" || fn == "tile_downsample_8" || fn == "tile_average_luma_quad") {
                unsigned dim = (fn == "tile_downsample_4") ? 16 : 8;
                req.local_size_override[0] = req.local_size_override[1] = dim;
                req.local_size_override[2] = 1;
                ok &= lookupKey({}, true);
                req.local_size_override[0] = dim / 2;
                ok &= lookupKey({}, false);
                ++shapes;
            }
        } else {
            ++typed;
            high += std::any_of(tuples[0].begin(), tuples[0].end(), [](auto &v) { return v.index == 69; });
            for (auto &tuple : tuples) {
                std::reverse(tuple.begin(), tuple.end());
                ok &= lookupKey(tuple, true);
            }
            // Dropping a required constant may never retrieve another binary.
            tuples[0].pop_back();
            ok &= lookupKey(tuples[0], false);
        }
        if (!ok) fprintf(stderr, "A840 key/reflection mismatch for %s\n", e.name);
    }
    nm_air_metallib_free_functions(entries);
    printf("A840 MTLB %u ordinary + %u specialized functions, %zu binaries, %u implicit tile kernels\n",
           plain, typed, found.size(), tile);
    return ok && plain == ordinary && typed == functions - ordinary &&
           found.size() == ordinary + variants + shapes && tile == (functions == 240 ? 13 : 0) &&
           shapes == (functions == 240 ? 3 : 0) &&
           high == (functions == 240 ? 2 : 0);
}

static bool check(const char *root, const std::string &name, const char *pack, int allowMap) {
    NmAirCacheKey key{};
    if (name.size()!=64) return false;
    memcpy(key.hex,name.c_str(),65);
    for(unsigned i=0;i<32;++i)
        if(sscanf(key.hex+2*i,"%2hhx",&key.bytes[i])!=1) return false;
    NmAirCompiledShader a{},b{},reference{};
    if(nm_air_cache_load(root,NM_AIR_CHIP_ADRENO_840,&key,&reference)!=NM_AIR_CACHE_HIT) return false;
    bool ok=pack ? nm_air_cache_load_pack_ex(pack,NM_AIR_CHIP_ADRENO_840,&key,allowMap,&a)==NM_AIR_CACHE_HIT
                 : nm_air_shader_clone(&reference,&a)==NM_AIR_OK;
    ok=ok && a.ir3_byte_count && a.ir3_byte_count==reference.ir3_byte_count &&
        !memcmp(a.ir3_bytes,reference.ir3_bytes,a.ir3_byte_count) && nm_air_shader_clone(&a,&b)==NM_AIR_OK &&
        a.ir3_byte_count==b.ir3_byte_count && a.ir3_bytes!=b.ir3_bytes &&
        !memcmp(a.ir3_bytes,b.ir3_bytes,a.ir3_byte_count);
    nm_air_shader_free(&reference);
    nm_air_shader_free(&a);
    nm_air_shader_free(&b);
    return ok;
}
int main(int argc,char **argv) {
    if(argc==5 && !strcmp(argv[1],"--mtlb"))
        return lookup(argv[2],argv[3],33,23,37) && lookup(argv[2],argv[4],240,231,18) ? 0:1;
    if(argc!=2 && argc!=4) return 2;
    const char *pack=argc==4?argv[2]:nullptr;
    int allowMap=pack && !strcmp(argv[3],"1");
    std::vector<std::string> names;
    for(auto &entry:std::filesystem::recursive_directory_iterator(argv[1]))
        if(entry.path().extension()==".nmir3") names.push_back(entry.path().stem().string());
    if(names.empty()) return 1;
    std::vector<std::thread> workers;
    for(unsigned i=0;i<8;i++) workers.emplace_back([&]{
        for(auto &name:names) if(!check(argv[1],name,pack,allowMap)) std::abort();
    });
    for(auto &thread:workers) thread.join();
    printf("A840 cache read and clone passed, %zu entries x 8 threads\n",names.size());
}
