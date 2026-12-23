"""Inject only into the private HES copy, after the CPU presenter transformation."""
from pathlib import Path

def inject(text):
    def one(a,b):
        nonlocal text
        if text.count(a)!=1:raise ValueError('DPU presenter anchor '+a)
        text=text.replace(a,b)
    one('    void startVsync() {','''    void startVsync() {
        if(primary && bootMapping){
            PE_Video v={};
            if(!PE_current_console(&v) && !v.v_rotate && v.v_depth==32 &&
               v.v_baseAddr==bootMapping->getPhysicalAddress() && bootMapping->getLength()>=1440ull*2304*4)
                hes_dpu_start(v.v_baseAddr,v.v_width,v.v_height,v.v_rowBytes);
        }''')
    a='        const uint64_t now=mach_absolute_time();\n        native_legacy_vsync_notify(this,now,mach_continuous_time(),vsyncInterval);'
    one(a,'''        const uint64_t now=mach_absolute_time();
        const unsigned sync=primary?hes_dpu_sync(now,vsyncInterval):0;
        if(sync){
            if(sync==2){
                native_legacy_vsync_notify(this,now,mach_continuous_time(),vsyncInterval);
                native_legacy_vsync_observed(1,vsyncHz);
                vsyncNext=now+vsyncInterval;
            }
            vsyncArmed=true;
            // No edge can be delivered inside the rate limit. Poll tightly
            // only as the next permissible delivery approaches.
            vsyncTimer->wakeAtTime(now+(sync==2?vsyncInterval*7/8:vsyncInterval/16));
            if(sync==2 && timedKickDeferred){timedKickDeferred=false;kickSwapQueue();}
            return;
        }
        native_legacy_vsync_notify(this,now,mach_continuous_time(),vsyncInterval);''')
    # A synchronous retirement reenters the kick. Never drain a backlog of
    # conversions under one work-loop gate. The validated head still belongs
    # to the original family and must be looked up again after the yield.
    one('        if(kicking){rekick=true;return;}','''        if(kicking){rekick=true;return;}
        if(primary && vsyncTimer && vsyncArmed && timedKickDeferred)return;''')
    one('        } while(rekick && !transferred);','''            if(rekick && !transferred && primary && vsyncTimer && vsyncInterval){
                const auto *next=pendingSwapRequest();
                if(next && isValidated(next)){
                    timedKickDeferred=true;
                    armVsync();
                    break;
                }
            }
        } while(rekick && !transferred);''')
    one('            d->directToBoot();','            if(d->primary)hes_dpu_boot();\n            d->directToBoot();')
    # Prepare the blank GOP, including its boot overlay, before selecting it.
    blank='(hes_boot_blank(reinterpret_cast<volatile unsigned *>(bootMapping->getVirtualAddress()),bw,bh,blank.v_rowBytes),'
    one(blank,blank+'hes_dpu_boot(),')
    one('        startVsync();startDirect();return true;', '        startVsync();return true;')
    one('        if(nativeFull && !gpuBypass && native_legacy_gpu_offer(', '        if(!primary && nativeFull && !gpuBypass && native_legacy_gpu_offer(')
    # Retain the exact submitted surface until a later confirmed flip. Do
    # not use the ordinary CPU copy's early-release path for either format.
    one('        noteScanTaken(request,&scanBlank);\n        stat(7);','        stat(7);')
    flush='        flush_dcache64((addr64_t)source->getVirtualAddress(),(unsigned)source->getLength(),false);'
    # Even debug samples must not read a descriptor while the GPU writes it.
    begin=text.index('        if(half) {\n            // Every 32nd half-float frame:')
    end=text.index('        if(nativeFull && directOn && !half && !gpuBypass && latchRequest)',begin)
    center=text[begin:end]
    one(center,'')
    one(flush,flush+'\n'+center+'''
        const bool fullLinear=primary && nativeFull && !gpuBypass && !planes &&
           width==1440 && height==2304 && surfW==width && surfH==height &&
           video.v_rowBytes==5760 && source->getLength()>=allocation;
        auto hesBands=[&](const uint32_t *copy){
            if(!fullLinear || !hessample::sampleTrio(copyId) ||
               (!half && format!=0x42475241) || sourceStride!=(half?11520:5760))return;
            static hessample::Trio trio{};
            hessample::Points points{};
            if(hessample::measure(reinterpret_cast<const void *>(source->getVirtualAddress()),
                    source->getLength(),unsigned(sourceStride),half,half?halfTable():nullptr,
                    copy,length,hes_dpu_front(),points) && trio.push(copyId,points)){
                char line[96];
                const auto &a=trio.a,&b=trio.b,&c=trio.c;
                snprintf(line,sizeof line,"MARK TRIO %u s=%u%u%u grid=%u/%u/%u mid=%u/%u/%u diff=%u/%u/%u",
                    copyId,a.slot,b.slot,c.slot,a.grid,b.grid,c.grid,a.mid,b.mid,c.mid,
                    a.different,b.different,c.different);
                hes_record(line);
            }
            if(!hessample::sampleBands(copyId))return;
            hessample::Bands b{};
            if(!hessample::bands(reinterpret_cast<const void *>(source->getVirtualAddress()),
                    source->getLength(),unsigned(sourceStride),half,half?halfTable():nullptr,
                    copy,length,b))return;
            char line[96];
            snprintf(line,sizeof line,"MARK BAND %u %s lit=%u/%u/%u edge=%u/%u/%u diff=%u",copyId,
                     copy?"COPY":"DIRECT",b.lit[0],b.lit[1],b.lit[2],b.edges[0],b.edges[1],b.edges[2],
                     b.different);
            hes_record(line);
        };
        if(half && hesSample){
            char line[96];
            snprintf(line,sizeof line,"MARK DPU INPUT %x %x %x",unsigned(fullLinear),
                     unsigned(sourceStride),unsigned(allocation));
            hes_record(line);
        }
        if(fullLinear && ((half && sourceStride==11520 && allocation==length*2 &&
                           hes_dpu_rgba16(surface,memory)) ||
                          (format==0x42475241 && allocation==length && sourceStride==5760 &&
                           hes_dpu_bgra(surface,memory)))){
            // Only after a confirmed direct flip, with the source mapping
            // still held and before notifying the producer of retirement.
            if(hesSample || (copyId>256 && !(copyId&(copyId-1)))){
                hessample::Counts points{};
                if(hessample::read(reinterpret_cast<const void *>(source->getVirtualAddress()),
                        source->getLength(),unsigned(sourceStride),half,points)){
                    char sampleLine[96];
                    snprintf(sampleLine,sizeof sampleLine,"MARK SCAN %u %s corner=%u grid=%u",
                             copyId,half?"RGhA":"BGRA",points.corner,points.grid);
                    hes_record(sampleLine);
                }
            }
            hesBands(nullptr);
            hesStage.invalidate();
            noteScanTaken(request,memory);
            OSSafeReleaseNULL(source);
            shadowValid=false;transferred=true;countFormat(5);
            hes_note_frame(12);
            native_legacy_transfer_observed(kIOReturnSuccess,request,length);
            finishTransfer(request,true,mach_absolute_time());
            return;
        }
        noteScanTaken(request,&scanBlank);''')
    # The upstream scaler fills all margins and writes the entire destination
    # rectangle. It can therefore use either inactive CPU slot without reading
    # a previous frame. Only use the boot mapping if there is no usable slot.
    one('''            const int blitted=native_legacy_blit_scaled(
                reinterpret_cast<volatile void *>(bootMapping->getVirtualAddress()),
                bootMapping->getLength(),video.v_rowBytes,width,height,''','''            uint32_t *scaledScan=(primary && width==1440 && height==2304 &&
                                  video.v_rowBytes==5760)?hes_dpu_target():nullptr;
            auto *scaledBoot=reinterpret_cast<volatile uint32_t *>(bootMapping->getVirtualAddress());
            volatile uint32_t *scaledOut=scaledScan?scaledScan:scaledBoot;
            const uint64_t scaledBytes=scaledScan?length:bootMapping->getLength();
            const int blitted=native_legacy_blit_scaled(
                scaledOut,scaledBytes,video.v_rowBytes,width,height,''')
    fail='''            if(!blitted) {
                OSSafeReleaseNULL(source);native_legacy_transfer_observed(kIOReturnBadArgument,request,0);return;
            }'''
    one(fail,fail+'''
            if(!scaledScan || !hes_dpu_commit(scaledScan)){
                if(scaledScan){
                    for(unsigned k=0;k<1440u*2304;k++)scaledBoot[k]=scaledScan[k];
                    scaledOut=scaledBoot;
                }
                if(primary)hes_dpu_boot();
            }''')
    sample='hes_scanout_sample(reinterpret_cast<const volatile unsigned *>(bootMapping->getVirtualAddress()),bootMapping->getLength(),width,height,video.v_rowBytes,!nativeFull?1u:half?2u:3u)'
    if text.count(sample)!=2:raise ValueError('HES scaled sample anchor')
    text=text.replace(sample,'hes_scanout_sample(scaledOut,scaledBytes,width,height,video.v_rowBytes,1u)',1)
    one('            uint32_t *hesScratch=hesStage.acquire','''            uint32_t *scan=(primary && width==1440 && height==2304 && video.v_rowBytes==5760)?hes_dpu_target():nullptr;
            if(scan)hesStage.invalidate();
            else if(primary)hes_dpu_boot();
            uint32_t *hesScratch=scan?nullptr:hesStage.acquire''')
    one('hesTarget=hesScratch?hesScratch:hesOut;', 'hesTarget=scan?scan:(hesScratch?hesScratch:hesOut);')
    one('            const unsigned hesBytes=hesScratch?hesStage.present(hesOut):0;', '''            bool scanned=false;
            if(scan){
                if(hesAudit)hes_black_frame(scan,1440ull*2304*4,width,height,video.v_rowBytes,
                    copyId,hesRaw,hesAlpha,hesLit,hesFenceRow,hesBounds);
                scanned=hes_dpu_commit(scan);
                if(scanned)hesBands(scan);
                if(!scanned){
                    hes_dpu_boot();
                    for(unsigned k=0;k<1440u*2304;k++)hesOut[k]=scan[k];
                }
            }
            const unsigned hesBytes=hesScratch?hesStage.present(hesOut):0;''')
    one('snprintf(line,sizeof(line),"MARK PRESENT %u staged=%u us=%llu",','''if(scan)snprintf(line,sizeof(line),"MARK DPU PRESENT %u ok=%u us=%llu",
                    hesTiming,scanned?1u:0u,(unsigned long long)(ns/1000));
                else snprintf(line,sizeof(line),"MARK PRESENT %u staged=%u us=%llu",''')
    one('            hes_compare_half(reinterpret_cast<const volatile unsigned *>(bootMapping->getVirtualAddress()),','            if(!scanned)hes_compare_half(reinterpret_cast<const volatile unsigned *>(bootMapping->getVirtualAddress()),')
    one('if(hesAudit)hes_black_frame(reinterpret_cast<volatile unsigned *>','if(hesAudit && !scan)hes_black_frame(reinterpret_cast<volatile unsigned *>')
    # Keep the current image visible during full-screen BGRA copies too.
    # A differential GOP shadow never describes either rotating CPU slot.
    one('        uint64_t stored=UINT64_MAX;', '''        uint32_t *bgraScan=(primary && width==1440 && height==2304 &&
                            video.v_rowBytes==5760)?hes_dpu_target():nullptr;
        if(bgraScan){
            shadowValid=false;
            if(!native_legacy_copy_pixels(bgraScan,length,video.v_rowBytes,
                reinterpret_cast<const void *>(source->getVirtualAddress()),
                source->getLength(),sourceStride,width,height)){
                OSSafeReleaseNULL(source);native_legacy_transfer_observed(kIOReturnBadArgument,request,0);return;
            }
            if(hes_dpu_commit(bgraScan)){
                uint64_t copyEnd;
                __asm__ volatile("isb; mrs %0, cntpct_el0":"=r"(copyEnd));
                native_legacy_copy_timing_observed(copyEnd-copyStart,length);
                hesBands(bgraScan);
                OSSafeReleaseNULL(source);transferred=true;countFormat(8);obsPath(4);
                hes_note_frame(12);
                native_legacy_transfer_observed(kIOReturnSuccess,request,length);
                finishTransfer(request,false,mach_absolute_time());
                return;
            }
        }
        if(primary)hes_dpu_boot();
        uint64_t stored=UINT64_MAX;''')
    header=Path(__file__).resolve().with_name('HesSourceSample.h')
    return '#include "'+str(header)+'"\n'+'''class IOMemoryDescriptor;
class OSObject;
extern "C" void hes_dpu_start(unsigned long long,unsigned,unsigned,unsigned);
extern "C" unsigned hes_dpu_sync(unsigned long long,unsigned long long);
extern "C" void hes_dpu_boot();
extern "C" unsigned hes_dpu_front();
extern "C" bool hes_dpu_bgra(OSObject *,IOMemoryDescriptor *);
extern "C" bool hes_dpu_rgba16(OSObject *,IOMemoryDescriptor *);
extern "C" unsigned *hes_dpu_target();
extern "C" bool hes_dpu_commit(unsigned *);
''' + text
