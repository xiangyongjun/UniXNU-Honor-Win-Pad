"""Generate the HES Gen8 ring source for both the build and offline tests."""


def adapt_ring(s: str, *, render: bool) -> str:
    def check(condition, message):
        if not condition:
            raise ValueError(message)

    # Gen8 KGSL gen8_rb_context_switch issues BOTH SRAM clears before the
    # existing RBBM_PERFCTR_SRAM_INIT_STATUS wait. Offsets from Mesa a6xx.xml.
    def ring_replace(a,b):
        nonlocal s
        check(s.count(a)==1,'Gen8 ring anchor: '+a)
        s=s.replace(a,b)
    ring_replace('RingResetWords = 26,','RingResetWords = 28,\n    RingSlicePerfctrSramInit = 0x05e8,')
    init='        if(n && AdrenoPM4Type4(RingPerfctrSramInit,1,&words[n])==AdrenoPM4Success) {words[n+1]=1;n+=2;} else n=0;'
    ring_replace(init,init+'\n'+init.replace('RingPerfctr','RingSlicePerfctr'))
    # Match gen8_ringbuffer_submitcmd: a single pair around the whole IB1
    # list, inside the IFPC markers. Leave internal packets and replay NOPs alone.
    ring_replace('    const uint32_t extra=framed?RingPrologueWords+',
                 '''    uint32_t marker_header=0,ib_header=0;
    bool ib_list=framed && !(word_count%4);
    if(ib_list) {
        if(AdrenoPM4Type7(0x3f,3,&ib_header)!=AdrenoPM4Success ||
           AdrenoPM4Type7(RingSetMarker,1,&marker_header)!=AdrenoPM4Success)return poison();
        if(word_count>size_words)return kIOReturnNoResources;
        for(size_t i=0;i<word_count;i+=4)if(words[i]!=ib_header){ib_list=false;break;}
    }
    const uint32_t extra=framed?(ib_list?4u:0u)+RingPrologueWords+''')
    # Keep boundaries only. Read pointers may have prefetched past a packet.
    ring_replace('extern "C" {volatile uint32_t native_adreno_ring_log[',
                 'extern "C" {volatile uint32_t hes_ring_ts[3],hes_ring_bounds[4][6];volatile uint32_t native_adreno_ring_log[')
    # Both words are in the existing memptrs mapping. Record the final fence on
    # either side of the BV read so readers can reject a moving sample.
    end_stall='    return kIOReturnSuccess;\n}\nIOReturn NativeAdrenoRing::kick()'
    ring_replace(end_stall,'''    hes_ring_ts[0]=0;
    if(attached_ && fence_ && fence_bytes_>=RingBvFenceOffset+4 &&
       !cache_.acquire(cache_.cookie,fence_,fence_bytes_)) {
        const uint32_t before=fence_[1];
        hes_ring_ts[1]=fence_[RingBvFenceOffset/4];
        hes_ring_ts[2]=fence_[1];
        if(before==hes_ring_ts[2])hes_ring_ts[0]=1;
    }
'''+end_stall)
    ring_replace('    for(size_t i=0;i<word_count;++i)ring_[(at+i)&mask]=words[i];',
                 '''    if(ib_list) {
        ring_[at]=marker_header;ring_[(at+1)&mask]=0x0d;at=(at+2)&mask;
    }
    const uint32_t body_start=at;
    for(size_t i=0;i<word_count;++i)ring_[(at+i)&mask]=words[i];''')
    ring_replace('    at=(at+(uint32_t)word_count)&mask;', '''    at=(at+(uint32_t)word_count)&mask;
    const uint32_t body_end=at;
    if(ib_list) {
        ring_[at]=marker_header;ring_[(at+1)&mask]=0x0e;at=(at+2)&mask;
    }''')
    ring_replace('        volatile uint32_t *record=native_adreno_ring_log[slot];',
                 '''        volatile uint32_t *bounds=hes_ring_bounds[slot];
        bounds[0]=number;bounds[1]=next_;bounds[2]=body_start;bounds[3]=body_end;bounds[4]=end;
        bounds[5]=unsigned(reset)|(unsigned(table)<<1)|(unsigned(framed)<<2);
        volatile uint32_t *record=native_adreno_ring_log[slot];''')
    if render:
        ring_replace('#include "NativeAdrenoRing.h"', '''#include "NativeAdrenoRing.h"
extern "C" bool hesGmuSubmit(const uint32_t *,unsigned,unsigned,bool);''')
        ring_replace('    IOReturn status=program();\n    if(status)return status;\n    seqno_=0;',
                     '    next_=rptr_shadow_=0;\n    seqno_=0;')
        # Neither a restart request nor an unframed caller can take the CP away from the GMU.
        for name in ('program','writeWptr','submitUnfenced'):
            anchor='IOReturn NativeAdrenoRing::'+name+'('
            check(s.count(anchor)==1,'AP path '+name)
            start=s.index('\n{',s.index(anchor))+2
            s=s[:start]+'\n    return kIOReturnUnsupported;'+s[s.index('\n}',start):]
        start=s.index('    const uint32_t size_words=',s.index('IOReturn NativeAdrenoRing::submitWords('))
        end=s.index('NativeAdrenoRingFence NativeAdrenoRing::observeFence',start)
        s=s[:start]+'''    if(!framed || !give_wptr || preempt_ || table_pending_ || !number ||
       word_count>0xffffffffu)return kIOReturnUnsupported;
    if(!hesGmuSubmit(words,unsigned(word_count),number,reset_pending_))return poison();
    // Translate a fully retired firmware timestamp to the native fence page.
    if(io_.barrier(io_.cookie))return poison();
    seqno_=number;
    fence_[1]=number;
    if(io_.barrier(io_.cookie))return poison();
    reset_pending_=false;*fence=number;++submissions_;
    return kIOReturnSuccess;
}
'''+s[end:]
    return s
