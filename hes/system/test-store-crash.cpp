// Host only. Exercise HES store callbacks with simulated volatile UFS cache.
#include "test-store-sim.h"
static Sim disk;
static unsigned command,cut;
static bool after,locked;
static bool execute(const Command &cmd,uint32_t bytes,uint8_t *dst,const uint8_t *src,Completion &reply){
    assert(locked);
    if(dst)return disk.execute(cmd,bytes,dst,src,reply);
    bool fail=++command==cut;
    if(fail && !after)return false;
    return disk.execute(cmd,bytes,dst,src,reply) && !fail;
}
struct Ops {
    bool cached;
    bool read(uint64_t b,uint32_t n,void *p){return native_ufs_store_read(b,n,p);}
    bool write(uint64_t b,uint32_t n,const void *p){
        return cached?native_ufs_store_write_cached(b,n,p):native_ufs_store_write(b,n,p);
    }
    bool sync(){return native_ufs_store_sync();}
};
static unsigned cases;
static void run(bool cached){
    disk=Sim{};
    command=0;
    uint8_t key[32]={7};
    auto &header=disk.data[first];
    persist::encodeHeader(header.data(),pages,key,5);
    auto original=header;
    // Overwrite one durable page and add nine, crossing both the 8-page
    // transfer limit and the 32768-page bitmap boundary.
    constexpr uint64_t start=32766;
    disk.data[first+1][start/8]=1u<<(start%8);
    const auto address=first+persist::pageBlock(pages,start);
    disk.data[address].fill(0x11);
    Store store({[]{assert(!locked);locked=true;},[]{assert(locked);locked=false;},
        [](uint64_t,uint64_t,uint64_t,uint64_t){return locked;},execute});
    activeStore=&store;
    assert(native_ufs_store_open(blocks,nullptr,nullptr));
    Ops ops{cached};
    std::vector<uint8_t> bits(persist::bitmapBlocks(pages)*4096),dirty(bits.size()/4096);
    persist::Overlay ov{};
    if(cached)ov.dirty=dirty.data();
    assert(ov.open(ops,pages,key,false,bits.data())==persist::Open::Resumed && ov.present==1);
    std::array<uint8_t,40960> payload{},read{};
    for(unsigned i=0;i<10;i++)memset(payload.data()+4096*i,0x40+i,4096);
    bool ok=ov.writeRun(ops,start,10,payload.data());
    if(ok){
        assert(ops.read(address-first,10,read.data()) && read==payload);
        if(cached)ok=ov.flush(ops);
    }
    assert(ok==(cut==0));
    if(!ok){
        assert(command==cut && !ops.sync() && !ops.write(address-first,1,payload.data()));
        assert(command==cut && !locked);
    }else assert(command==(cached?6u:4u));
    activeStore=nullptr;
    assert(header==original);
    // Discard volatile pages, or allow either/both cached bitmap blocks
    // to have reached the medium independently before power loss.
    auto durable=disk.data;
    unsigned mask=unsigned(disk.pending.count(first+1))|unsigned(disk.pending.count(first+2))<<1;
    for(unsigned keep=0;keep<=3;keep++){
        if(keep & ~mask)continue;
        Sim reboot;
        reboot.data=durable;
        for(unsigned i=0;i<2;i++)if(keep&(1u<<i))reboot.data[first+1+i]=disk.pending.at(first+1+i);
        Transport<Sim> t(reboot);
        Window<Transport<Sim>> ro(t);
        persist::Overlay restored{};
        assert(restored.open(ro,pages,key,true,bits.data())==persist::Open::Resumed);
        assert(restored.has(start) && restored.generation==5);
        unsigned seen=0;
        for(unsigned i=0;i<10;i++){
            bool visible=restored.has(start+i);
            if(ok)assert(visible);
            if(!visible)continue;
            ++seen;
            const auto &page=reboot.data.at(address+i);
            if(!ok && i==0 && page[0]==0x11){
                for(auto byte:page)assert(byte==0x11);
            }else assert(!memcmp(page.data(),payload.data()+4096*i,4096));
        }
        assert(restored.present==seen && !reboot.writes && !reboot.flushes);
        ++cases;
    }
}
int main(){
    for(bool cached:{false,true}){
        cut=0;run(cached);
        for(cut=1;cut<=(cached?6u:4u);++cut){
            after=false;run(cached);
            after=true;run(cached);
        }
    }
    printf("HES store crash replay OK, %u cases including failed completions and partial bitmap persistence\n",cases);
}
