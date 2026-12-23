// Called under the submit lock, only on copied IB1 data.
// Decode the first linear stream, never follow pointers or export payloads.
struct HesIbSummary {
    uint32_t size,seen,skip,status,draw,blit,compute,indirect,idle,event;
    uint32_t cpu,read_status;
    uint32_t pending_op,thread_count,last_thread;
    char tail[17];
    uint32_t ccu_at,ccu840,ccu_other;
    uint32_t resolve,group,clean;
    uint32_t next_reg, solid, dest, first_blit, first_draw, blit_flags, wait_reg, wait_ts;
    // First direct A2D and resolve rectangles only. No addresses or pixel data.
    uint32_t a2d_tl,a2d_br,a2d_pitch,res_tl,res_br,res_pitch,res_fmt,geometry;
    // Last explicit MRT0 and window registers before the first draw in IB1.
    // No inherited state, indirect streams, attachment addresses or texture contents.
    uint32_t target_mask, target_info, target_pitch, window_tl, window_br;
    uint32_t clip_mask,screen_tl,screen_br,viewport_tl,viewport_br;
    uint32_t bunch, bunch_reg;
    void target(uint32_t reg,uint32_t value){
        if(draw)return;
        switch(reg){
            // A840 GRAS screen and viewport scissors, index 0.
            case 0x8240:screen_tl=value;clip_mask|=1;break;
            case 0x8241:screen_br=value;clip_mask|=2;break;
            case 0x8270:viewport_tl=value;clip_mask|=4;break;
            case 0x8271:viewport_br=value;clip_mask|=8;break;
            case 0x8822:target_info=value&0x16fff;target_mask|=1;break;
            case 0x8823:if(value<=0x3ffffff){target_pitch=value<<6;target_mask|=2;}
                        else {target_pitch=0;target_mask&=~2u;}break;
            case 0x8235:window_tl=value&0x3fff3fff;target_mask|=4;break;
            case 0x8236:window_br=value&0x3fff3fff;target_mask|=8;break;
        }
    }
    void note(char kind) {
        for(unsigned k=0;k<15;++k)tail[k]=tail[k+1];
        tail[15]=kind;
    }
    const char *events() const {
        unsigned i=0;
        while(i<16 && !tail[i])++i;
        return i==16?"-":tail+i;
    }
    void feed(uint32_t offset,const uint32_t *words,uint32_t count) {
        if(offset!=seen || status!=1)return;
        for(uint32_t i=0;i<count && seen<size;++i) {
            if(seen>=8192){status=3;return;}
            if(skip){
                if(bunch==1){bunch_reg=words[i];bunch=2;}
                else if(bunch==2){target(bunch_reg,words[i]);bunch=1;}
                if(next_reg) {
                    target(next_reg,words[i]);
                    if(next_reg==0x8c00)solid=1+((words[i]>>7)&1);
                    if(next_reg==0x8c17)dest=0x10000|(words[i]&0xffff);
                    if(!blit){
                        if(next_reg==0x8505){a2d_tl=words[i]&0x3fff3fff;geometry|=1;}
                        if(next_reg==0x8506){a2d_br=words[i]&0x3fff3fff;geometry|=2;}
                        if(next_reg==0x8c1a){a2d_pitch=(words[i]&65535)<<6;geometry|=4;}
                    }
                    if(!resolve){
                        if(next_reg==0x88d1){res_tl=words[i]&0x3fff3fff;geometry|=8;}
                        if(next_reg==0x88d2){res_br=words[i]&0x3fff3fff;geometry|=16;}
                        if(next_reg==0x88da){res_pitch=(words[i]&65535)<<6;geometry|=32;}
                        if(next_reg==0x88d7){res_fmt=(words[i]>>7)&255;geometry|=64;}
                    }
                    ++next_reg;
                }
                if(ccu_at && seen==ccu_at) {
                    if(words[i]==0xced00ff0u)++ccu840;
                    else ++ccu_other;
                    ccu_at=0;
                }
                // Keep categories only, including across 1024-word chunks.
                if(pending_op==0x46) {
                    switch(words[i]&0xff) {
                        case 0x18:note('d');break;
                        case 0x19:note('c');break;
                        case 0x1a:++clean;note('R');break;
                        case 0x1e:++resolve;note('E');break;
                        case 0x1f:++group;note('E');break;
                        case 0x20:note('D');break;
                        case 0x21:note('C');break;
                        case 0x31:note('K');break;
                        case 0x32:note('F');break;
                        case 0x33:note('I');break;
                        default:note('E');break;
                    }
                } else if(pending_op==0x17) {
                    ++thread_count;
                    last_thread=words[i];
                    note("0ABT"[last_thread&3]);
                }
                pending_op=0;--skip;++seen;continue;
            }
            const uint32_t h=words[i],type=h>>28,op=(h>>16)&127;
            next_reg=0;
            uint32_t expected=0;
            if(type==7) {
                skip=h&0x3fff;
                if(AdrenoPM4Type7(op,skip,&expected)!=AdrenoPM4Success){status=2;return;}
            } else if(type==4) {
                skip=h&127;
                const unsigned reg=(h>>8)&0x3ffff;
                if(AdrenoPM4Type4(reg,skip,&expected)!=AdrenoPM4Success){status=2;return;}
                next_reg=reg;
                if(reg<=0x88e5 && reg+skip>0x88e5)ccu_at=seen+1+(0x88e5-reg);
            } else {status=2;return;}
            if(expected!=h || skip>=size-seen){status=2;return;}
            bunch=(type==7 && op==0x5c && !(skip&1))?1u:0u;
            ++seen;
            if(type!=7)continue;
            if(skip && (op==0x46 || op==0x17))pending_op=op;
            if(op==0x26)note('W');
            if(op==0x12)note('M');
            switch(op) {
                case 0x22:case 0x24:case 0x28:case 0x29:case 0x2a:case 0x38:
                    if(!draw)first_draw=seen;
                    ++draw;break;
                case 0x2c:
                    if(!blit){first_blit=seen;blit_flags=(solid<<20)|dest;}
                    ++blit;break;
                case 0x3c:++wait_reg;break;
                case 0x14:++wait_ts;break;
                case 0x33:case 0x41:++compute;break;
                case 0x37:case 0x3f:case 0x57:++indirect;break;
                case 0x26:++idle;break;
                case 0x46:++event;break;
            }
        }
        if(seen==size)status=0;
    }
};
static HesIbSummary hes_ib;

// Only split known flat FP16 and mixed A2D passes at complete packet boundaries.
// Reject unknown control flow, nested IBs, and a changed pipeline shape.
[[maybe_unused]] static bool hesDrawCuts(const HesIbSummary &a,const uint32_t *w,unsigned *cuts,unsigned *why=nullptr) {
    auto reject=[&](unsigned code){if(why)*why=code;return false;};
    if(why)*why=0;
    const bool fp16=a.draw==2 && !a.blit && a.resolve==1 && a.res_fmt==0x62;
    const bool mixed=a.draw==6 && a.blit==2 && !a.resolve &&
                     a.first_draw>1 && a.first_draw<a.first_blit;
    if(a.status || a.size!=a.seen || a.size>8192 || (!fp16 && !mixed) || a.indirect ||
       a.last_thread!=0x08000001 || a.wait_ts || a.wait_reg || a.compute)
        return reject(1);
    unsigned n=0;
    bool resolved=false;
    for(unsigned i=0;i<a.size;) {
        unsigned h=w[i],type=h>>28,op=(h>>16)&127;
        unsigned len=type==7?h&0x3fff:h&127;
        if(len>=a.size-i)return reject(2);
        unsigned end=i+len+1;
        if(type==7) switch(op) {
            case 0x46:
                if(len && (w[i+1]&255)==0x1e)resolved=true;
                break;
            case 0x2c:
                if(!mixed || len!=1)return reject(7);
                if(i+1==a.first_blit){
                    if(n!=2)return reject(3);
                    cuts[n++]=i;
                    cuts[n++]=end;
                }
                break;
            case 0x26:
                if((resolved && n==0) || n==4)cuts[n++]=end;
                break;
            case 0x38:case 0x22:case 0x24:case 0x28:case 0x29:case 0x2a:
                if(mixed){
                    // Bracket the first draw and first A2D, then the next idle.
                    if(i+1==a.first_draw){
                        if(n || !len)return reject(3);
                        cuts[n++]=i;
                        cuts[n++]=end;
                    }
                    break;
                }
                if(n==1)cuts[n++]=i;
                if(n!=2 && n!=3)return reject(3);
                cuts[n++]=end;
                break;
            // NativeMetal inline LOAD_STATE6_GEOM, FRAG and generic state.
            // Their constants are payload, never independent commands.
            case 0x32:case 0x34:case 0x36:
                if(len<3)return reject(7);
                break;
            case 0x10:case 0x12:case 0x13:case 0x17:case 0x1d:case 0x23:
            case 0x43:case 0x5c:case 0x63:case 0x64:case 0x65:break;
            default:return reject(0x100|op);
        } else if(type!=4)return reject(4);
        i=end;
    }
    if(n!=5 || cuts[4]>=a.size)return reject(5);
    for(unsigned i=1;i<5;++i)if(cuts[i]<=cuts[i-1])return reject(6);
    return true;
}

// Caller holds the submission lock. Keep the existing 1024-word VM read limit.
template<class Reader>
static unsigned hesReadDraw(HesIbSummary &a,uint32_t (&buf)[8192],Reader read) {
    if(!a.size || a.size>8192)return 11;
    for(unsigned off=0;off<a.size;) {
        const unsigned take=a.size-off>1024?1024:a.size-off;
        const unsigned rc=read(off,buf+off,take);
        if(rc)return rc;
        a.feed(off,buf+off,take);
        if(a.status!=1)break;
        off+=take;
    }
    return 0;
}
