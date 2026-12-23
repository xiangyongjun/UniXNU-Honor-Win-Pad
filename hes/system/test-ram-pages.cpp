// Host exercise of the HES temporary disk and its actual doUnmap override.
#include "test-data-buffer.h"
#include <algorithm>
#include <random>
#include <string>
#include <unordered_set>

static std::unordered_set<void *> chunks;
static unsigned requests;
static bool failBatch;
static void *IOMalloc(size_t n) {
    assert(n > 32 * 1024 && n <= 256 * 1024);
    if (failBatch) return nullptr;
    void *p = malloc(n);
    assert(p && chunks.insert(p).second);
    ++requests;
    return memset(p, 0xa5, n);
}
static void IOFree(void *p, size_t n) {
    assert(n > 32 * 1024 && n <= 256 * 1024);
    assert(chunks.erase(p) == 1);
    free(p);
}
#include "ram_pages.h"

struct IOBlockStorageDeviceExtent { uint64_t blockStart, blockCount; };
using UInt32 = uint32_t;
using IOStorageUnmapOptions = uint32_t;
using IOReturn = int;
constexpr unsigned kIOStorageUnmapOptionReserved = ~1U, kIOStorageUnmapOptionWhole = 1;
enum { kIOReturnSuccess, kIOReturnBadArgument, kIOReturnNotReady, kIOReturnUnsupported };
static uint64_t native_ram_block_resident_bytes;
static unsigned hes_upl_4k[] = {91, 89};
static uint32_t hesVmMode = 2;
static std::string mark;
static void hes_record(const char *s) { mark = s; }
static void IOLockLock(bool *p) { assert(!*p); *p = true; }
static void IOLockUnlock(bool *p) { assert(*p); *p = false; }
struct Base {
    virtual int doUnmap(IOBlockStorageDeviceExtent *, UInt32, IOStorageUnmapOptions) = 0;
};
struct Device : Base {
    RamSparseDisk sparse{};
    bool online = true, direct = false, locked = false;
    bool *gate = &locked;
    struct { bool active = false; } overlay;
    HesRamPages &pages() { return ramPages; }
    void report() { reportPages(true); }
    #include "ram_device.inc"
};
struct Short : Ops {
    uint64_t limit = 0;
    uint64_t read(uint64_t at, void *p, uint64_t n) {
        return Ops::read(at, p, std::min(n, limit));
    }
};

struct ZeroInput {
    uint64_t read(uint64_t, void *dst, uint64_t length) {
        memset(dst,0,length);
        return length;
    }
};
int main(int argc, char **argv) {
    assert(argc == 2);
    std::ifstream input(argv[1], std::ios::binary);
    std::vector<uint8_t> blob((std::istreambuf_iterator<char>(input)), {});
    Device dev;
    auto &pool = dev.pages();
    auto &disk = dev.sparse;
    SeedDisk seed{};
    Ops ops;
    assert(ramPackedLayout(blob.data(),blob.size(),&seed.bytes) && seed.bytes == 1ULL<<34);
    assert(seedCountNonzero(blob.data(),blob.size(),&seed.capacity) && seed.capacity);
    seed.page = static_cast<uint8_t **>(ops.zero(seed.capacity*8));
    seed.index = static_cast<uint64_t *>(ops.zero(seed.capacity*8));
    pool.enabled = true;
    assert(seedImportSparse(seed,blob.data(),blob.size(),pool));
    pool.indexSeed(seed);
    auto count = seed.count;
    assert(requests == (count+62)/63);
    disk.bytes = seed.bytes;
    ops.fail = true;
    assert(!hesVolatileData(seed,disk,ops) && seed.count == count);
    ops.fail = false;
    assert(hesVolatileData(seed,disk,ops));
    bool oom = false;
    uint64_t cursor = 32+ramU64(blob.data()+24)*16;
    for (uint64_t i=0; i<ramU64(blob.data()+24); ++i) {
        auto off=ramU64(blob.data()+32+i*16), len=ramU64(blob.data()+40+i*16);
        for (uint64_t j=0; j<len; j+=4096) {
            assert(ramSparseIO(disk,false,off+j,4096,ops,oom)==4096);
            assert(!memcmp(ops.buf,blob.data()+cursor+j,4096));
        }
        cursor += len;
    }
    assert(cursor == blob.size() && disk.resident == count*4096);
    dev.report();
    assert(mark.find("MARK RAM4K n="+std::to_string(count)+" ") == 0);
    assert(mark.find("upl=91/89 vm=2") != std::string::npos);
    printf("Seed: %llu nonzero pages in %u batches. All seed extents match.\n",
           (unsigned long long)count, requests);
    IOBlockStorageDeviceExtent whole{0,disk.bytes/512};
    dev.direct = true;
    assert(dev.doUnmap(&whole,1,0) == kIOReturnUnsupported);
    dev.direct = false;
    dev.overlay.active = true;
    assert(dev.doUnmap(&whole,1,0) == kIOReturnUnsupported);
    dev.overlay.active = false;
    dev.online = false;
    assert(dev.doUnmap(&whole,1,0) == kIOReturnNotReady);
    dev.online = true;
    IOBlockStorageDeviceExtent bad[2] = {whole,{whole.blockCount-1,UINT64_MAX}};
    assert(dev.doUnmap(bad,2,0)==kIOReturnBadArgument);
    assert(dev.doUnmap(bad,2,1)==kIOReturnBadArgument);
    assert(dev.doUnmap(nullptr,1,0)==kIOReturnBadArgument);
    assert(dev.doUnmap(&whole,1,2)==kIOReturnUnsupported);
    assert(!dev.locked && disk.resident==count*4096);
    assert(dev.doUnmap(&whole,1,1)==0 && chunks.empty());
    assert(pool.trims == count && !disk.resident && !native_ram_block_resident_bytes);
    // An all-zero transfer to holes must not allocate one batch per page.
    ZeroInput zero;
    const unsigned before = requests;
    assert(pool.write(disk,0,4u<<20,zero,oom)==(4u<<20) && !oom);
    assert(requests==before+1 && chunks.empty() && !disk.resident && pool.zeros==1024);

    // Force failures at the first allocation and after one page of a split write.
    memset(ops.buf,0x37,sizeof(ops.buf));
    failBatch = true;
    assert(!pool.write(disk,0,512,ops,oom) && oom);
    failBatch = false;
    for (unsigned i=0;i<62;++i) assert(pool.write(disk,i*4096,4096,ops,oom)==4096 && !oom);
    failBatch = true;
    assert(pool.write(disk,62*4096,8192,ops,oom)==4096 && oom && !disk.pages[63]);
    failBatch = false;
    Short shortIO;
    memset(shortIO.buf,0x7f,4096);
    assert(!pool.write(disk,63*4096,4096,shortIO,oom) && !oom && !disk.pages[63]);
    shortIO.limit=100;
    assert(pool.write(disk,63*4096,4096,shortIO,oom)==100);
    for(unsigned j=0;j<4096;j++) assert(disk.pages[63][j]==(j<100 ? 0x7f : 0));
    IOBlockStorageDeviceExtent partial{63*8,1};
    assert(dev.doUnmap(&partial,1,0)==0 && !disk.pages[63] && chunks.size()==1);
    partial = {62*8+6,3};
    assert(dev.doUnmap(&partial,1,0)==0 && disk.pages[62] && !disk.pages[63]);
    for(unsigned j=0;j<4096;j++) assert(disk.pages[62][j]==(j<3072 ? 0x37 : 0));
    assert(!pool.write(disk,UINT64_MAX,512,ops,oom));
    assert(!pool.write(disk,disk.bytes-512,1024,ops,oom));
    assert(dev.doUnmap(&whole,1,0)==0 && !disk.resident && chunks.empty());

    // The last 257 pages exercise high reverse indexes, partial sectors,
    // duplicate trims, random compaction, batch boundaries and zero holes.
    std::mt19937 random(2401);
    constexpr unsigned span = 257*4096;
    const uint64_t base = disk.bytes-span;
    std::vector<uint8_t> ref(span);
    for (unsigned k=0; k<20000; ++k) {
        unsigned n = 512*(1+random()%16);
        unsigned start = 512*(random()%((span-n)/512+1));
        if (random()%3==0) {
            IOBlockStorageDeviceExtent trim{(base+start)/512,n/512};
            assert(dev.doUnmap(&trim,1,0)==kIOReturnSuccess && !dev.locked);
            memset(ref.data()+start,0,n);
        } else {
            memset(ops.buf, random()%4 ? 1+random()%255 : 0, n);
            assert(pool.write(disk,base+start,n,ops,oom)==n && !oom);
            memcpy(ref.data()+start,ops.buf,n);
        }
        assert(ramSparseIO(disk,false,base+start,n,ops,oom)==n && !memcmp(ref.data()+start,ops.buf,n));
        assert(chunks.size()==(disk.resident/4096+62)/63);
        if (k%101==0 || k==19999) {
            for(unsigned pos=0;pos<span;pos+=4096) {
                assert(ramSparseIO(disk,false,base+pos,4096,ops,oom)==4096);
                assert(!memcmp(ref.data()+pos,ops.buf,4096));
            }
        }
    }
    assert(pool.zeros && pool.trims > count);
    assert(dev.doUnmap(&whole,1,0)==0 && !disk.resident && chunks.empty());
    requests=0;
    memset(ops.buf,0x7b,sizeof(ops.buf));
    for(unsigned i=0;i<63953;++i) assert(pool.write(disk,i*4096ull,4096,ops,oom)==4096);
    assert(requests==1016 && disk.resident==63953ull*4096);
    assert(pool.sample(disk.resident) && !pool.sample(disk.resident));
    printf("Synthetic 63953 distinct pages: %u large allocations. OOM, short I/O, 20000 mixed operations OK.\n",requests);
    pool.clear();
    assert(chunks.empty());
    free(disk.pages);
}
