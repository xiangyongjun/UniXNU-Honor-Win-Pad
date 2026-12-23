#pragma once
#include <stdint.h>
namespace hesufs {
// The first 64 KiB always has the legacy layout, including the exit record.
// Each extent splits into halves or quarters on demand. Extra command tags
// never address staging memory. Mutate under the pool lock.
struct CanoePool {
    static constexpr unsigned staged=16, slots=64, width=28, bytes=512*1024;
    unsigned clientSlots=staged;
    // All three data windows start 256 pages into an absolute 2 MiB
    // interval. Their digest tables are indexed from the window start.
    static constexpr bool sameGroup(unsigned lba,unsigned pages){
        unsigned origin=lba>=57510656 && lba<61774592 ? 57510656 : 0;
        return pages && pages<=512-(lba-origin)%512;
    }
    static constexpr unsigned offset(unsigned id){
        unsigned part=id<4?0:id<8?2:id<12?1:3;
        return 65536+((id%4)*width+part*(width/4))*4096;
    }
    static constexpr bool fits(unsigned id,unsigned pages){
        return id<staged && pages && pages<=(id<4?width:id<8?width/2:width/4);
    }
    bool available(unsigned id,unsigned pages) const {
        if(!fits(id,pages) || job[id].state!=Free)return false;
        unsigned lo=offset(id),hi=lo+pages*4096;
        for(unsigned j=id%4;j<staged;j+=4){
            if(job[j].state==Free || job[j].client)continue;
            if(offset(j)<hi && lo<offset(j)+job[j].pages*4096)return false;
        }
        return true;
    }
    static bool validClient(uint64_t pa,unsigned pages,unsigned base){
        uint64_t size=uint64_t(pages)*4096;
        return pages && pages<=width && pa>=0x80000000ull && !(pa&4095) &&
               pa<=(1ull<<36)-size && (pa+size<=base || pa>=uint64_t(base)+bytes);
    }
    struct Scatter {
        uint64_t pa[width]{};
        unsigned count=0;
        bool append(uint64_t p,unsigned base){
            if(count==width || !validClient(p,1,base))return false;
            for(unsigned i=0;i<count;i++)if(pa[i]==p)return false;
            pa[count++]=p;return true;
        }
        bool contiguous() const {
            for(unsigned i=1;i<count;i++)if(pa[i]!=pa[0]+4096*i)return false;
            return count!=0;
        }
    };
    Scatter scatter[staged]{};
    enum State:unsigned {Free,Queued,Active,Ready,Poison};
    struct Job {
        unsigned lba,pages; State state;
        // A staged neighbour has its own tag. A direct pair has one caller
        // and one hardware tag, with two independent S1 ranges in the UCD.
        unsigned second=slots,extra=0;
        uint64_t client=0;
        const Scatter *sg=nullptr;
        uint64_t client2=0;
    };
    Job job[slots]{};
    unsigned fifo[slots]{},head=0,n=0;
    bool failed=false;
    unsigned submit(unsigned lba,unsigned pages,uint64_t client=0,const Scatter *sg=nullptr,uint64_t client2=0){
        if(failed || !pages || pages>width || n>=slots)return slots;
        // Direct DMA only needs a command tag. Allocate from the top so
        // the low tags can still serve full-size staging extents.
        if(sg && (!client || sg->count!=pages || sg->pa[0]!=client))return slots;
        if(client2 && (!client || sg || pages!=width || !sameGroup(lba,2*pages)))return slots;
        unsigned limit=client && !sg ? clientSlots:staged;
        if(limit>slots)return slots;
        for(unsigned k=0;k<limit;k++){
            unsigned i=client?limit-1-k:k;
            if(client?job[i].state!=Free:!available(i,pages))continue;
            job[i]={lba,pages,Queued};
            job[i].client=client;
            if(client2){job[i].client2=client2;job[i].extra=pages;}
            if(sg){scatter[i]=*sg;job[i].sg=&scatter[i];}
            fifo[(head+n++)%slots]=i;return i;
        }
        return slots;
    }
    unsigned take(){
        if(!n || failed)return slots;
        unsigned i=fifo[head];head=(head+1)%slots;--n;
        job[i].state=Active;return i;
    }
    void finish(unsigned a,unsigned b,bool ok){
        if(!ok){
            failed=true;n=0;
            for(auto &j:job)if(j.state!=Ready)j.state=Poison;
            return;
        }
        job[a].state=Ready;
        if(b<staged)job[b].state=Ready;
    }
    void release(unsigned id){
        if(id<slots && job[id].state==Ready)job[id].state=failed?Poison:Free;
    }
};
static_assert(CanoePool::offset(3)+CanoePool::width*4096==CanoePool::bytes,"DMA pool bounds");
}
