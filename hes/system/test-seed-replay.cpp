// Host only. Real packed seed, real driver helpers, in-memory store.
#include "test-store-sim.h"
#include "test-data-buffer.h"
#include "DirectDisk.h"
#include <CommonCrypto/CommonDigest.h>

int main(int argc,char **argv){
    assert(argc==2);
    std::ifstream input(argv[1],std::ios::binary);
    assert(input);
    std::vector<uint8_t> blob((std::istreambuf_iterator<char>(input)),{});
    SeedDisk seed{};
    Ops io;
    assert(ramPackedLayout(blob.data(),blob.size(),&seed.bytes) && seed.bytes==pages*4096);
    assert(seedCountNonzero(blob.data(),blob.size(),&seed.capacity) && seed.capacity);
    seed.index=static_cast<uint64_t*>(io.zero(seed.capacity*sizeof(uint64_t)));
    seed.page=static_cast<uint8_t**>(io.zero(seed.capacity*sizeof(uint8_t*)));
    assert(seedImportSparse(seed,blob.data(),blob.size(),io));
    CC_SHA256_CTX ctx;
    uint8_t key[32];
    seedIdentity(seed,ctx,[](auto &c){CC_SHA256_Init(&c);},
        [](auto &c,const void *p,size_t n){CC_SHA256_Update(&c,p,n);},
        [](auto &c,uint8_t *out){CC_SHA256_Final(out,&c);},key);
    for(uint8_t b:key)printf("%02x",b);
    puts("");
    uint64_t firstSeed=seed.index[0];
    RamSparseDisk base{nullptr,seed.bytes,0};
    assert(hesVolatileData(seed,base,io));
    Sim sim;
    Transport<Sim> transport(sim);
    Window<Transport<Sim>> rw(transport,true);
    std::vector<uint8_t> bits(persist::bitmapBlocks(pages)*4096);
    persist::Overlay ov{};
    auto open=[&](auto &window,const uint8_t *id,bool ro){
        ov={};
        memset(bits.data(),0xcc,bits.size());
        return ov.open(window,pages,id,ro,bits.data());
    };
    // An empty store cannot be activated by a normal boot. Build only a
    // synthetic in-memory header to simulate an already provisioned store.
    assert(open(rw,key,false)==persist::Open::Kept && sim.writes==0);
    auto &hdr=sim.data[first];
    persist::encodeHeader(hdr.data(),pages,key,7);
    assert(open(rw,key,false)==persist::Open::Resumed && ov.present==0);
    uint8_t stage[8192]{};
    bool err=false;
    auto transfer=[&](auto &window,bool write,uint64_t at,uint64_t n){
        return directDiskIO(base,ov,window,stage,2,write,at,n,io,&err);
    };
    using Pair=std::array<uint8_t,8192>;
    std::map<uint64_t,Pair> expected;
    for(uint64_t at:{firstSeed*4096,base.bytes/2,base.bytes-8192}){
        assert(transfer(rw,false,at,8192)==8192 && !err);
        auto &view=expected[at];
        memcpy(view.data(),io.buf,8192);
        memset(view.data()+3584,0xa5,1024);
        memset(io.buf,0xa5,1024);
        assert(transfer(rw,true,at+3584,1024)==1024 && !err);
        assert(transfer(rw,false,at,8192)==8192 && !memcmp(io.buf,view.data(),8192));
    }
    assert(!transfer(rw,true,base.bytes-512,1024));
    auto before=sim.writes;
    auto foreign=hdr;
    foreign[24]^=1;
    assert(open(rw,foreign.data()+24,false)==persist::Open::Kept);
    hdr[60]^=1;
    assert(open(rw,key,false)==persist::Open::Kept);
    hdr[60]^=1;
    assert(sim.writes==before);
    assert(open(rw,key,false)==persist::Open::Resumed && ov.present==6);
    // The new data block reaches the medium but its bitmap write fails.
    const uint64_t hole=base.bytes/4;
    assert(!base.find(hole/4096));
    sim.failAt=sim.writes+2;
    memset(io.buf,0x73,4096);
    assert(!transfer(rw,true,hole,4096) && err);
    assert(!rw.sync());
    Window<Transport<Sim>> ro(transport);
    before=sim.writes;
    assert(open(ro,key,true)==persist::Open::Resumed && ov.present==6);
    assert(!ov.has(hole/4096) && transfer(ro,false,hole,4096)==4096);
    for(int i=0;i<4096;i++)assert(!io.buf[i]);
    for(auto &entry:expected){
        assert(transfer(ro,false,entry.first,8192)==8192 && !err);
        assert(!memcmp(io.buf,entry.second.data(),8192));
    }
    assert(!transfer(ro,true,hole,4096) && before==sim.writes);
    for(uint64_t i=0;i<pages;i++)free(base.pages[i]);
    free(base.pages);
    puts("Seed, cross-page merge, resume, read-only, wrong seed, bad CRC, interrupted new-page commit OK");
}
