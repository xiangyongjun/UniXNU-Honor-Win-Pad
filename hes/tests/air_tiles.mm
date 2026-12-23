// macOS host-only integration with the driver, the mock transport and real AIR.
#import <Metal/Metal.h>
#import <Foundation/Foundation.h>
#import <IOSurface/IOSurface.h>
#include "air_to_nir/desktop_profiles.hpp"
#include "pm4_a740/mesa_a740_regs.hpp"
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "air_to_nir/air_to_nir_cabi.h"

extern "C" id<MTLDevice> nm_v2_create_host_test_device(void);
extern "C" uint32_t nm_v2_host_test_set_chip_id(id<MTLDevice>, uint32_t);
extern "C" BOOL nm_v2_host_test_emit_last_batch_pm4(id<MTLDevice>, uint32_t *, uint32_t, uint32_t *);
extern "C" uint32_t nm_v2_host_test_hes_cache_count(bool);
extern "C" void nm_v2_host_test_hes_ci(const char *);
extern "C" const uint32_t *hes_air_draw_state(id<MTLRenderPipelineState>,uint64_t,uint32_t);

static void require(bool ok, const char *what, NSError *err = nil) {
    if (ok) return;
    fprintf(stderr, "%s failed (%s)\n", what, err ? err.description.UTF8String : "no description");
    exit(1);
}

static id<MTLLibrary> library(id<MTLDevice> dev, const char *path) {
    NSData *data = [NSData dataWithContentsOfFile:@(path)];
    require(data && data.length, path);
    auto buf = dispatch_data_create(data.bytes, data.length, nullptr, DISPATCH_DATA_DESTRUCTOR_DEFAULT);
    NSError *err = nil;
    id<MTLLibrary> lib = [dev newLibraryWithData:buf error:&err];
    require(lib != nil, path, err);
    return lib;
}

struct Target {
    MTLPixelFormat format;
    uint16_t w, h;
};
static constexpr Target edge = {MTLPixelFormatBGRA8Unorm, 97, 65};
static id<MTLTexture> texture(id<MTLDevice> dev, Target target = edge) {
    auto td = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:target.format
        width:target.w height:target.h mipmapped:NO];
    td.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite | MTLTextureUsageRenderTarget;
    td.storageMode = MTLStorageModePrivate;
    auto t = [dev newTextureWithDescriptor:td];
    require(t != nil, "create texture");
    return t;
}
static void runPass(id<MTLDevice> dev, id<MTLCommandQueue> q, id<MTLRenderPipelineState> p,
                    id<MTLRenderPipelineState> draw, NSString *name, Target target,
                    id<MTLTexture> color, id<MTLTexture> other) {
    const uint16_t nx = (target.w + 31) / 32, ny = (target.h + 31) / 32;
    const NSUInteger outBytes = 256 + nx * ny * 8 * sizeof(float);
    auto args = [dev newBufferWithLength:MAX(outBytes, 8192u) options:MTLResourceStorageModeShared];
    require(args != nil, "tile constants");
    auto rp = [MTLRenderPassDescriptor renderPassDescriptor];
    rp.tileWidth = rp.tileHeight = 32;
    rp.colorAttachments[0].texture = color;
    rp.colorAttachments[0].loadAction = MTLLoadActionClear;
    rp.colorAttachments[0].storeAction = MTLStoreActionStore;
    rp.colorAttachments[0].clearColor = MTLClearColorMake(0.05, 0.25, 0.8, 1);
    auto cb = [q commandBuffer];
    auto enc = [cb renderCommandEncoderWithDescriptor:rp];
    require(enc && enc.tileWidth == 32 && enc.tileHeight == 32, "begin render", cb.error);
    [enc setRenderPipelineState:draw];
    [enc setVertexBuffer:args offset:0 atIndex:0];
    [enc setVertexBuffer:args offset:0 atIndex:1];
    [enc setFragmentBuffer:args offset:0 atIndex:0];
    [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
    require(!cb.error, "initial draw", cb.error);
    [enc setRenderPipelineState:p];
    NSUInteger group = 16;
    if ([name hasPrefix:@"tile_simd_blur_"]) group = 32;
    if ([name isEqualToString:@"tile_average_luma_quad"] || [name isEqualToString:@"tile_downsample_8"])
        group = 8;
    if (![name hasPrefix:@"tile_average_luma"]) [enc setTileTexture:other atIndex:0];
    if ([name hasPrefix:@"tile_simd_blur_"]) {
        uint16_t uniform[] = {0, 0, 32, 0, 1, 0x3c00};
        [enc setTileBytes:uniform length:sizeof(uniform) atIndex:0];
        [enc setTileBuffer:args offset:0 atIndex:1];
    } else if ([name hasPrefix:@"tile_downsample_"]) {
        uint16_t bias[] = {0, 0}, alpha = 0x3c00;
        [enc setTileBytes:bias length:sizeof(bias) atIndex:9];
        [enc setTileBytes:&alpha length:sizeof(alpha) atIndex:6];
    } else {
        uint16_t dims[] = {target.w, target.h, nx, 0};
        [enc setTileBytes:dims length:sizeof(dims) atIndex:0];
        [enc setTileBuffer:args offset:256 atIndex:2];
    }
    for (int i = 0; i < 2; ++i) {
        [enc dispatchThreadsPerTile:MTLSizeMake(group, group, 1)];
        require(!cb.error, "encode tile", cb.error);
        [enc setRenderPipelineState:draw];
        [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
        require(!cb.error, "draw after tile", cb.error);
        [enc setRenderPipelineState:p];
    }
    [enc endEncoding];
    require(!cb.error, "resume", cb.error);
    [cb commit];
    [cb waitUntilCompleted];
    require(cb.status == MTLCommandBufferStatusCompleted, "commit", cb.error);
    std::vector<uint32_t> pm4(65536);
    uint32_t words = 0;
    require(nm_v2_host_test_emit_last_batch_pm4(dev, pm4.data(), pm4.size(), &words) && words,
            "A840 packet encoding");
    std::string ops, sync;
    uint32_t dims[3]{};
    const uint32_t reg = SP_CS_NDRANGE_0(A8XX, .dword = 0u).reg;
    for (uint32_t i = 0; i < words;) {
        const auto header = pm4[i++];
        const auto type = header >> 28u;
        require(type == 4 || type == 7, "valid PM4 packet");
        const uint32_t n = header & (type == 7 ? 0x7fffu : 0x7fu);
        require(n <= words - i, "PM4 payload");
        if (type == 4) {
            const uint32_t addr = (header >> 8) & 0x3ffffu;
            for (unsigned j = 0; j < 3; ++j) {
                uint32_t pos = reg + 2*j + 1 - addr;
                if (pos < n) dims[j] = pm4[i + pos];
            }
        } else {
            const auto op = (header >> 16) & 0x7fu;
            if (op == CP_EVENT_WRITE7 && n) {
                switch (pm4[i] & 63) {
                    case CACHE_CLEAN: sync += 'C'; break;
                    case CACHE_FLUSH7: sync += 'F'; break;
                    case CACHE_INVALIDATE7: sync += 'I'; break;
                    case CCU_CLEAN_COLOR: sync += 'b'; break;
                    case CCU_INVALIDATE_COLOR: sync += 'x'; break;
                }
            }
            if (op == CP_WAIT_FOR_IDLE) sync += 'W';
            if (op == CP_WAIT_MEM_WRITES) sync += 'M';
            if (op == CP_DRAW_INDX_OFFSET) { ops += 'D'; sync += 'D'; }
            if (op == CP_EXEC_CS) {
                ops += 'C';
                sync += 'K';
                require(n == 4 && pm4[i + 1] == nx && pm4[i + 2] == ny && pm4[i + 3] == 1,
                        "one group per tile, including partial right and bottom edges");
                require(dims[0] == group * nx && dims[1] == group * ny && dims[2] == 1,
                        "tile thread dimensions");
                dims[0] = dims[1] = dims[2] = 0;
            }
        }
        i += n;
    }
    if (ops != "DCDCD") fprintf(stderr, "actual PM4 %s\n", ops.c_str());
    require(ops == "DCDCD", "render, tile, render, tile, render");
    // Check each hazard between its producer and consumer. A matching
    // writeback at command-buffer close would be too late to save RT0.
    size_t drawPos = sync.find('D');
    for (unsigned pass = 0; pass < 2; ++pass) {
        const size_t computePos = sync.find('K', drawPos + 1);
        const size_t nextDraw = sync.find('D', computePos + 1);
        require(drawPos < computePos && computePos < nextDraw && nextDraw < sync.size(),
                "draw/compute boundaries");
        auto before = sync.substr(drawPos + 1, computePos - drawPos - 1);
        auto after = sync.substr(computePos + 1, nextDraw - computePos - 1);
        if (before != "bxIMW" || after != "bCMWxIW")
            fprintf(stderr, "unexpected tile barriers %s\n", sync.c_str());
        require(before == "bxIMW", "clean color before invalidating CCU and shader cache");
        require(after == "bCMWxIW", "clean color and drain shader writes before resuming draws");
        drawPos = nextDraw;
    }
    fprintf(stderr, "%s threads=%zux%zu grid=%ux%u words=%u\n", name.UTF8String,
            (size_t)group, (size_t)group, nx, ny, words);
}

static id<MTLFunction> profileAt(id<MTLLibrary> library, NSData *data, NSString *name, unsigned index) {
    const auto variants = nm::air::desktop::profiles(static_cast<const uint8_t *>(data.bytes), data.length,
                                                       name.UTF8String);
    require(index < variants.size(), "missing typed profile");
    auto fc = [MTLFunctionConstantValues new];
    for (auto &v : variants[index]) {
        MTLDataType type = v.type == NM_AIR_FC_BOOL ? MTLDataTypeBool : MTLDataTypeUChar;
        [fc setConstantValue:v.data type:type atIndex:v.index];
    }
    NSError *error = nil;
    auto fn = [library newFunctionWithName:name constantValues:fc error:&error];
    require(fn != nil, name.UTF8String, error);
    return fn;
}

static void linkPair(id<MTLDevice> dev, id<MTLLibrary> library, NSData *data, NSString *fs,
                     unsigned profile, id<MTLFunction> fn) {
    id<MTLFunction> vs = nil;
    if ([fs hasPrefix:@"fixed_frag_"]) {
        auto vtx = [NSString stringWithFormat:@"fixed_vert_%@_%@",
            [fs hasPrefix:@"fixed_frag_lph"] ? @"lph" : @"lpf", profile ? @"gen" : @"spc"];
        vs = profileAt(library, data, vtx, 0);
    } else if ([fs hasPrefix:@"UberResample"] || [fs isEqualToString:@"ShadowCompositeFragment"]) {
        vs = [library newFunctionWithName:@"SimpleVertex"];
    } else if ([fs isEqualToString:@"UberCompositeFragment"]) {
        vs = profileAt(library, data, @"UberCompositeVertex",
                       profile == 5);
    } else if ([fs isEqualToString:@"BlurComposite"]) {
        vs = [library newFunctionWithName:@"BlurCompositeVertex"];
    } else if ([fs isEqualToString:@"StyledDebugFillFragment"]) {
        vs = [library newFunctionWithName:@"StyledDebugFillVertex"];
    } else {
        vs = [library newFunctionWithName:@"SimpleVertexShadow"];
    }
    require(vs != nil, "paired vertex");
    auto pd = [MTLRenderPipelineDescriptor new];
    pd.vertexFunction = vs;
    pd.fragmentFunction = fn;
    pd.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;
    NSError *err = nil;
    auto pso = [dev newRenderPipelineStateWithDescriptor:pd error:&err];
    require(pso != nil, fs.UTF8String, err);
}
static void checkConstants(id<MTLDevice> dev, id<MTLLibrary> library, const char *path, size_t expected) {
    NSData *data = [NSData dataWithContentsOfFile:@(path)];
    unsigned functions = 0, tuples = 0;
    for (NSString *name in library.functionNames) {
        auto profiles = nm::air::desktop::profiles(static_cast<const uint8_t *>(data.bytes), data.length, name.UTF8String);
        if (profiles.empty()) continue;
        ++functions;
        for (auto &profile : profiles) {
            @autoreleasepool {
                auto fc = [MTLFunctionConstantValues new];
                for (auto it = profile.rbegin(); it != profile.rend(); ++it) {
                    MTLDataType type = it->type == NM_AIR_FC_BOOL ? MTLDataTypeBool : MTLDataTypeUChar;
                    [fc setConstantValue:it->data type:type atIndex:it->index];
                }
                NSError *error = nil;
                auto fn = [library newFunctionWithName:name constantValues:fc error:&error];
                require(fn != nil, name.UTF8String, error);
                if (fn.functionType == MTLFunctionTypeKernel) {
                    auto state = [dev newComputePipelineStateWithFunction:fn error:&error];
                    require(state != nil, name.UTF8String, error);
                    const NSUInteger bytes = [state imageblockMemoryLengthForDimensions:MTLSizeMake(32,32,1)];
                    require(bytes == ([name hasSuffix:@"_lph"] ? 8192 : 16384), "backdrop shared bytes");
                }
                if (fn.functionType == MTLFunctionTypeFragment)
                    linkPair(dev, library, data, name, (unsigned)(&profile - profiles.data()), fn);
                ++tuples;
            }
        }
    }
    fprintf(stderr,"specialized %u functions / %u profiles\n", functions, tuples);
    require(tuples == expected, "typed profiles");
}
static id<MTLRenderPipelineState> drawState(id<MTLDevice> dev, id<MTLLibrary> lib, MTLPixelFormat format) {
    auto pd = [MTLRenderPipelineDescriptor new];
    pd.vertexFunction = [lib newFunctionWithName:@"SimpleColorVertex"];
    pd.fragmentFunction = [lib newFunctionWithName:@"SimpleColorFragment"];
    pd.colorAttachments[0].pixelFormat = format;
    NSError *error = nil;
    auto pso = [dev newRenderPipelineStateWithDescriptor:pd error:&error];
    require(pso != nil, "SkyLight draw PSO", error);
    return pso;
}

// CA submits differently sized offscreen layers and the desktop in one
// command buffer. Check the actual register state at each draw. A successful
// PSO or a valid final fence says nothing about the inherited clipping rect.
static void checkDesktopChain(id<MTLDevice> dev, id<MTLCommandQueue> q, id<MTLLibrary> sky,
                              MTLPixelFormat fmt, bool shared) {
    const bool mixed = fmt==MTLPixelFormatInvalid;
    const auto half = mixed ? MTLPixelFormatRGBA16Float : fmt;
    const auto bgra = mixed ? MTLPixelFormatBGRA8Unorm : fmt;
    const auto srgb = mixed ? MTLPixelFormatBGRA8Unorm_sRGB : fmt;
    const Target layers[] = {{bgra,768,640}, {half,1440,2304}, {srgb,432,36},
                             {bgra,1440,2304}, {half,791,133}, {srgb,1440,2304}};
    auto draw = drawState(dev, sky, half);
    auto drawBgra = mixed ? drawState(dev, sky, bgra) : draw;
    auto drawSrgb = mixed ? drawState(dev, sky, srgb) : draw;
    auto args = [dev newBufferWithLength:8192 options:MTLResourceStorageModeShared];
    auto cb = [q commandBuffer];
    for (auto target : layers) {
        const uint32_t bpp = target.format==MTLPixelFormatRGBA16Float ? 8 : 4;
        id<MTLTexture> color = nil;
        if (shared) {
            NSDictionary *props = @{
                (id)kIOSurfaceWidth:@(target.w), (id)kIOSurfaceHeight:@(target.h),
                (id)kIOSurfaceBytesPerElement:@(bpp),
                (id)kIOSurfaceBytesPerRow:@((target.w*bpp+63u)&~63u),
                (id)kIOSurfacePixelFormat:@((uint32_t)(bpp==8?'RGhA':'BGRA')),
            };
            auto surface = IOSurfaceCreate((__bridge CFDictionaryRef)props);
            require(surface != nullptr, "desktop IOSurface");
            auto td = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:target.format
                   width:target.w height:target.h mipmapped:NO];
            td.usage = MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget;
            td.storageMode = MTLStorageModeShared;
            color = [dev newTextureWithDescriptor:td iosurface:surface plane:0];
            require(color && color.iosurface==surface, "import desktop IOSurface");
            CFRelease(surface);
        } else color = texture(dev,target);
        auto rp = [MTLRenderPassDescriptor renderPassDescriptor];
        rp.colorAttachments[0].texture = color;
        rp.colorAttachments[0].loadAction = MTLLoadActionLoad;
        rp.colorAttachments[0].storeAction = MTLStoreActionStore;
        auto enc = [cb renderCommandEncoderWithDescriptor:rp];
        require(enc != nil, "start desktop layer", cb.error);
        [enc setRenderPipelineState:target.format==half ? draw : target.format==bgra ? drawBgra : drawSrgb];
        [enc setVertexBuffer:args offset:0 atIndex:0];
        [enc setVertexBuffer:args offset:0 atIndex:1];
        [enc setFragmentBuffer:args offset:0 atIndex:0];
        [enc setScissorRect:MTLScissorRect{1,1,NSUInteger(target.w-2),NSUInteger(target.h-2)}];
        [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
        [enc endEncoding];
        require(!cb.error, "encode desktop layer", cb.error);
    }
    [cb commit];
    [cb waitUntilCompleted];
    require(cb.status==MTLCommandBufferStatusCompleted, "commit desktop layers", cb.error);
    std::vector<uint32_t> pm4(65536);
    uint32_t words=0, draws=0, legacy=0, groups=0;
    require(nm_v2_host_test_emit_last_batch_pm4(dev,pm4.data(),pm4.size(),&words) && words,
            "desktop packet emission");
    // Keep the A840 reference independent of the emitter. Unknown state
    // starts poisoned so an omitted register cannot pass as a zero write.
    std::vector<uint32_t> regs(0xb000,~0u);
    auto reg = [&](uint32_t r,uint32_t v) {
        if (r<regs.size()) regs[r]=v;
        if (r==0x80f0 || r==0x80f1 || r==0x8004 || r==0x80a0) ++legacy;
    };
    uint64_t previous=0;
    auto decode = [&](auto &&self,const uint32_t *p,unsigned count,bool indirect) -> void {
        for (unsigned i=0; i<count;) {
            uint32_t packet=p[i++], kind=packet>>28, op=(packet>>16)&127u;
            if(kind!=4 && kind!=7)
                fprintf(stderr,"PM4 indirect=%u word=%u/%u packet=%08x previous=%08x\n",
                        indirect,i-1,count,packet,i>1?p[i-2]:0);
            require(kind==4 || kind==7, "desktop PM4 header");
            uint32_t n=packet & (kind==4 ? 127u : 0x7fffu);
            require(n<=count-i, "desktop PM4 payload");
            if (kind==4) {
                for (unsigned j=0;j<n;++j) reg(((packet>>8)&0x3ffffu)+j,p[i+j]);
            } else if (op==CP_CONTEXT_REG_BUNCH) {
                require(!(n&1), "context register pairs");
                for (unsigned j=0;j<n;j+=2) reg(p[i+j],p[i+j+1]);
            } else if (op==CP_SET_DRAW_STATE) {
                require(!indirect && n%3==0,"draw-state payload");
                for (unsigned j=i;j<i+n;j+=3) {
                    const uint32_t ctl=p[j], len=ctl&0xffff;
                    if (!len || (ctl&0x3f060000) || !(ctl&0x400000)) continue;
                    require(draws<std::size(layers),"draw-state target");
                    auto format=layers[draws].format;
                    auto pipeline=format==half ? draw : format==bgra ? drawBgra : drawSrgb;
                    uint64_t va=p[j+1]|(uint64_t(p[j+2])<<32);
                    auto state=hes_air_draw_state(pipeline,va,len);
                    require(state!=nullptr,"current draw-state slab and extent");
                    ++groups;
                    self(self,state,len,true);
                }
            } else if (op==CP_DRAW_INDX_OFFSET) {
                require(!indirect && draws<std::size(layers),"desktop draw count");
                const auto target=layers[draws++];
                uint32_t expect=(uint32_t(target.h-1)<<16)|(target.w-1);
                uint32_t br=regs[0x8236];
                if (br!=expect || regs[0x8204] || legacy)
                    fprintf(stderr,"layer %u expected %ux%u, actual %ux%u array=%x lrz=%x legacy=%u\n",
                            draws,target.w,target.h,1+(br&65535),1+(br>>16),regs[0x8204],regs[0x8103],legacy);
                require(!regs[0x8235] && br==expect && !regs[0x8204] && !legacy,"A840 layer clip");
                require(!regs[0x8270] && regs[0x8271]==expect && regs[0x8240]==0x10001 &&
                        regs[0x8241]==expect-0x10001,"A840 viewport and screen scissor");
                const bool fp16=target.format==MTLPixelFormatRGBA16Float;
                const uint32_t hw=fp16 ? 0x62 : 0x30;
                require(regs[0x8103]==hw && (regs[0x8822]&255)==hw,"A840 color format");
                uint32_t pitch=(target.w*(fp16?8u:4u)+63)/64;
                require(regs[0x8823]>=pitch && regs[0x8823]<pitch+8 &&
                        (!shared || regs[0x8823]==pitch),"A840 row pitch");
                uint64_t base=regs[0x8825]|(uint64_t(regs[0x8826])<<32);
                require(base && base!=~0ULL && base!=previous,"A840 attachment changed");
                previous=base;
                uint32_t srgbBit=target.format==MTLPixelFormatBGRA8Unorm_sRGB;
                require(regs[0x880f]==srgbBit && regs[0xa98a]==srgbBit,"A840 RB/SP sRGB");
            }
            i+=n;
        }
    };
    decode(decode,pm4.data(),words,false);
    require(getenv("NM_DISABLE_SDS") ? groups==0 : groups>0,"expected pipeline state path");
    require(draws==std::size(layers),"all desktop layer draws emitted");
    fprintf(stderr,"A840 %s format=%zu: %u layer/desktop transitions OK\n",
            shared?"IOSurface":"private",(size_t)fmt,draws);
}
static void checkRejections(id<MTLDevice> dev, id<MTLCommandQueue> queue,
                            id<MTLRenderPipelineState> state, id<MTLFunction> function) {
    auto invalid = [MTLTileRenderPipelineDescriptor new];
    invalid.tileFunction = function;
    invalid.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;
    invalid.rasterSampleCount = 4;
    NSError *err = nil;
    auto rejected = [dev newRenderPipelineStateWithTileDescriptor:invalid
                             options:MTLPipelineOptionNone reflection:nullptr error:&err];
    require(rejected == nil && err, "reject unsupported sample count");
    auto color = texture(dev);
    auto source = texture(dev);
    for (unsigned mode = 0; mode < 4; ++mode) {
        auto rp = [MTLRenderPassDescriptor renderPassDescriptor];
        rp.tileWidth = rp.tileHeight = 32;
        rp.colorAttachments[0].texture = color;
        rp.colorAttachments[0].storeAction = MTLStoreActionStore;
        auto cb = [queue commandBuffer];
        auto enc = [cb renderCommandEncoderWithDescriptor:rp];
        require(enc && !cb.error, "negative pass setup", cb.error);
        [enc setRenderPipelineState:state];
        uint16_t bias[] = {0, 0}, alpha = 0x3c00;
        [enc setTileBytes:bias length:sizeof(bias) atIndex:9];
        if (mode != 0) [enc setTileBytes:&alpha length:sizeof(alpha) atIndex:6];
        [enc setTileTexture:mode == 1 ? color : source atIndex:0];
        if (mode == 3) [enc setTileTexture:source atIndex:127];
        [enc dispatchThreadsPerTile:MTLSizeMake(mode == 2 ? 32 : 16, 16, 1)];
        require(cb.error != nil, "reject missing binding, feedback, geometry or reserved slot");
        [enc endEncoding];
    }
}

int main(int argc, char **argv) {
    @autoreleasepool {
        if (argc != 3) return 2;
        unsetenv("CI_ENABLE_MPS");
        nm_v2_host_test_hes_ci("ci-mps=00 not-ci-mps=0 ci-mps=1");
        require(!getenv("CI_ENABLE_MPS"), "Core Image exact token");
        nm_v2_host_test_hes_ci("vsync=60 ci-mps=0 ca-triple-buffer=1");
        require(getenv("CI_ENABLE_MPS") && !strcmp(getenv("CI_ENABLE_MPS"),"0"), "Core Image blur");
        setenv("CI_ENABLE_MPS","1",1);
        nm_v2_host_test_hes_ci("ci-mps=0");
        require(!strcmp(getenv("CI_ENABLE_MPS"),"1"), "explicit Core Image preference");
        unsetenv("CI_ENABLE_MPS");
        id<MTLDevice> dev = nm_v2_create_host_test_device();
        require(dev != nil, "device");
        nm_v2_host_test_set_chip_id(dev, NM_AIR_CHIP_ADRENO_840);
        auto qc = library(dev, argv[1]);
        auto sky = library(dev, argv[2]);
        fprintf(stderr, "QC %zu SkyLight %zu\n", (size_t)qc.functionNames.count, (size_t)sky.functionNames.count);
        checkConstants(dev, qc, argv[1], 18);
        checkConstants(dev, sky, argv[2], 37);
        auto q = [dev newCommandQueue];
        for (bool shared : {true,false})
            for (auto fmt : {MTLPixelFormatRGBA16Float,MTLPixelFormatBGRA8Unorm,MTLPixelFormatInvalid})
                @autoreleasepool {checkDesktopChain(dev,q,sky,fmt,shared);}
        const Target targets[] = {
            edge, {MTLPixelFormatRGBA8Unorm, 1, 1}, {MTLPixelFormatRGBA32Float, 33, 32},
            {MTLPixelFormatBGRA8Unorm, 1440, 2304}, {MTLPixelFormatRGBA16Float, 1440, 2304}
        };
        for (Target target : targets) @autoreleasepool {
            auto draw = drawState(dev, sky, target.format);
            auto color = texture(dev, target);
            auto other = texture(dev, target);
            unsigned tileCount = 0;
            for (NSString *name in qc.functionNames) @autoreleasepool {
                if (![name hasPrefix:@"tile_downsample"] && ![name hasPrefix:@"tile_average_luma"] &&
                    ![name hasPrefix:@"tile_simd_blur"]) continue;
                auto fn = [qc newFunctionWithName:name];
                require(fn != nil, name.UTF8String);
                MTLTileRenderPipelineDescriptor *desc = [MTLTileRenderPipelineDescriptor new];
                desc.tileFunction = fn;
                desc.colorAttachments[0].pixelFormat = target.format;
                NSError *err = nil;
                auto pipeline = [dev newRenderPipelineStateWithTileDescriptor:desc options:MTLPipelineOptionNone reflection:nullptr error:&err];
                require(pipeline != nil, name.UTF8String, err);
                ++tileCount;
                runPass(dev, q, pipeline, draw, name, target, color, other);
                if (target.w == edge.w && [name isEqualToString:@"tile_downsample_1"])
                    checkRejections(dev, q, pipeline, fn);
            }
            require(tileCount == 13, "all implicit tile kernels");
            fprintf(stderr, "A840 %ux%u format=%zu: %u tile kernels\n", target.w, target.h,
                    (size_t)target.format, tileCount);
        }
        unsigned hits=nm_v2_host_test_hes_cache_count(true);
        unsigned lookups=nm_v2_host_test_hes_cache_count(false);
        fprintf(stderr,"A840 AIR pack hits=%u writable lookups=%u\n",hits,lookups);
        require(hits>=55 && lookups==0,"bundled programs avoid cold opens");
    }
}
