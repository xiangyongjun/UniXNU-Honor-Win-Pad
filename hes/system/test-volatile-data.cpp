#include "test-data-buffer.h"
int main(int argc, char **argv) {
    assert(argc == 2);
    std::ifstream input(argv[1], std::ios::binary);
    std::vector<uint8_t> blob((std::istreambuf_iterator<char>(input)), {});
    SeedDisk seed{};
    Ops ops;
    assert(ramPackedLayout(blob.data(),blob.size(),&seed.bytes));
    assert(seed.bytes == 1ULL<<34);
    assert(seedCountNonzero(blob.data(),blob.size(),&seed.capacity) && seed.capacity);
    seed.index = static_cast<uint64_t *>(ops.zero(seed.capacity*sizeof(uint64_t)));
    seed.page = static_cast<uint8_t **>(ops.zero(seed.capacity*sizeof(uint8_t *)));
    assert(seedImportSparse(seed,blob.data(),blob.size(),ops));
    const uint64_t count = seed.count;
    RamSparseDisk disk{nullptr,seed.bytes,0};
    ops.fail=true;
    assert(!hesVolatileData(seed,disk,ops));
    assert(!disk.pages && seed.count==count && !ops.releases);
    ops.fail=false;
    const auto first = seed.index[0];
    seed.index[0]=seed.bytes/4096;
    assert(!hesVolatileData(seed,disk,ops));
    seed.index[0]=first;
    assert(hesVolatileData(seed,disk,ops));
    assert(!seed.page && !seed.index && !seed.count && ops.releases==2);
    assert(!hesVolatileData(seed,disk,ops));
    assert(disk.resident==4096*count);
    bool oom=false;
    uint64_t cursor=32+ramU64(blob.data()+24)*16;
    for(uint64_t i=0;i<ramU64(blob.data()+24);++i){
        auto off=ramU64(blob.data()+32+i*16), len=ramU64(blob.data()+40+i*16);
        for(uint64_t j=0;j<len;j+=4096){
            assert(ramSparseIO(disk,false,off+j,4096,ops,oom)==4096);
            assert(!memcmp(ops.buf,blob.data()+cursor+j,4096));
        }
        cursor+=len;
    }
    assert(cursor==blob.size());
    const uint64_t mid=disk.bytes/2;
    assert(!disk.pages[mid/4096] && !disk.pages[mid/4096+1]);
    ops.fail=true;
    assert(!ramSparseIO(disk,true,mid,512,ops,oom) && oom);
    ops.fail=false;
    for(uint64_t at:{first*4096,mid+3584,disk.bytes-1024}){
        memset(ops.buf,0x5a,1024);
        assert(ramSparseIO(disk,true,at,1024,ops,oom)==1024 && !oom);
        memset(ops.buf,0,1024);
        assert(ramSparseIO(disk,false,at,1024,ops,oom)==1024 && !oom);
        for(unsigned j=0;j<1024;++j) assert(ops.buf[j]==0x5a);
    }
    assert(!ramSparseIO(disk,true,disk.bytes-512,1024,ops,oom));
    assert(ramSparseIO(disk,false,mid,8192,ops,oom)==8192);
    for(unsigned j=0;j<8192;++j)
        assert(ops.buf[j]==(j>=3584 && j<4608 ? 0x5a : 0));
    for(uint64_t i=0;i<disk.bytes/4096;++i) free(disk.pages[i]);
    free(disk.pages);
    printf("16 GiB Data: %llu seed pages, write/read, boundaries, OOM and teardown OK\n",
           static_cast<unsigned long long>(count));
}
