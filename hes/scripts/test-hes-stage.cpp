// clang++ -std=c++17 -fsanitize=address,undefined test-hes-stage.cpp
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <vector>
constexpr unsigned size=1440*2304,bytes=size*4;
unsigned attempts,frees;
bool fail; unsigned failAt;
void *IOMalloc(unsigned n){assert(n==bytes);++attempts;return (fail || attempts==failAt)?nullptr:malloc(n);}
void IOFree(void *p,unsigned n){assert(n==bytes);++frees;free(p);}
#include "../display/hes_stage.inc"
int main(){
    {
        HesStage s;
        fail=true;
        for(int i=0;i<3;i++)assert(!s.acquire(1440,2304,5760,bytes));
        assert(attempts==1);
    }
    fail=false;
    {
        HesStage s;
        assert(!s.acquire(1440,2304,5760,bytes-1));
        assert(!s.acquire(1440,2304,5764,bytes));
        assert(!s.acquire(2304,1440,5760,bytes));
        assert(attempts==1);
        std::vector<uint32_t> dst(size+2,0x12345678);
        for(unsigned frame=0;frame<3;++frame){
            auto buf=s.acquire(1440,2304,5760,bytes);
            assert(buf && !s.acquire(1440,2304,5760,bytes));
            for(unsigned i=0;i<size;i++)buf[i]=frame*size+i;
            assert(dst[1]==(frame?(frame-1)*size:0x12345678));
            assert(s.present(dst.data()+1)==bytes);
            for(unsigned i=0;i<size;i++)assert(dst[i+1]==frame*size+i);
            assert(dst.front()==0x12345678 && dst.back()==0x12345678);
            s.release();
        }
    }
    assert(attempts==3 && frees==2);
    for(bool single:{false,true}){
        HesStage s;
        if(single)failAt=attempts+2;
        std::vector<uint32_t> dst(size,1),src(size,0xff000000);
        auto copy=[&](unsigned expected){
            auto buf=s.acquire(1440,2304,5760,bytes);
            assert(buf);
            std::copy(src.begin(),src.end(),buf);
            unsigned count=s.present(dst.data());
            s.release();
            assert(count==(single?bytes:expected) && dst==src);
        };
        copy(bytes);copy(0);
        src.front()++;src.back()++;copy(128);
        src[1440*1152]++;copy(64);
        for(unsigned i=0;i<size;i+=16)src[i]^=1;
        copy(bytes);copy(0);
        s.invalidate();dst[3]=0;copy(bytes);
        auto buf=s.acquire(1440,2304,5760,bytes);
        assert(buf);s.release();copy(0);
    }
    assert(attempts==7 && frees==5);
}
