// Cached HES frames. Never read back device memory to compare pixels.
class HesStage {
    static constexpr unsigned pixels=1440u*2304u;
    static constexpr unsigned bytes=pixels*4u;
    uint32_t *buffer=nullptr,*previous=nullptr;
    unsigned busy=0,epoch=1,last=0,start=0;
    bool attempted=false;
public:
    ~HesStage(){
        if(buffer)IOFree(buffer,bytes);
        if(previous)IOFree(previous,bytes);
    }
    void invalidate(){__atomic_add_fetch(&epoch,1u,__ATOMIC_RELEASE);}
    uint32_t *acquire(unsigned w,unsigned h,uint64_t stride,uint64_t length){
        if(w!=1440 || h!=2304 || stride!=5760 || length<bytes ||
           __atomic_exchange_n(&busy,1u,__ATOMIC_ACQUIRE)){
            invalidate();
            return nullptr;
        }
        start=__atomic_load_n(&epoch,__ATOMIC_ACQUIRE);
        if(!attempted){
            attempted=true;
            buffer=static_cast<uint32_t *>(IOMalloc(bytes));
            if(buffer)previous=static_cast<uint32_t *>(IOMalloc(bytes));
        }
        if(!buffer)release();
        return buffer;
    }
    void release(){__atomic_store_n(&busy,0u,__ATOMIC_RELEASE);}
    unsigned present(volatile uint32_t *out){
        const bool compare=previous && last==start;
        unsigned stored=0;
        // Compare 64-byte blocks in cached RAM, retain aligned 32-bit GOP stores.
        for(unsigned i=0;i<pixels;i+=16){
            if(compare){
                unsigned diff=0;
                for(unsigned j=0;j<16;j++)diff|=buffer[i+j]^previous[i+j];
                if(!diff)continue;
            }
            for(unsigned j=0;j<16;j++)out[i+j]=buffer[i+j];
            stored+=64;
        }
        if(previous){
            auto tmp=buffer;buffer=previous;previous=tmp;
            last=start;
        }
        return stored;
    }
};
