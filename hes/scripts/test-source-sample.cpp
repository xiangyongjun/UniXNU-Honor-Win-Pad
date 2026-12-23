#include "../display/HesSourceSample.h"
#include <cassert>
#include <vector>
#include <cstring>
int main(){
    using namespace hessample;
    assert(!sampleBands(0) && sampleBands(128) && sampleBands(144) && sampleBands(448));
    assert(!sampleBands(137) && !sampleBands(1504) && sampleBands(2048));
    assert(!sampleTrio(0) && !sampleTrio(137) && !sampleTrio(2046));
    Trio seq{};
    for(unsigned n=1;n<=4097;n++){
        if(!sampleTrio(n))continue;
        Points p={n&1,1440u*(n&1),1024u*(n&1),0};
        assert(seq.push(n,p)==(n>=3 && sampleBands(n-1)));
        if(n==129)assert(seq.a.mid==1024 && !seq.b.mid && seq.c.mid==1024);
    }
    assert(!seq.push(127,{}) && !seq.push(129,{}));
    assert(!seq.push(130,{4,0,0,0}) && !seq.count);
    assert(!seq.push(0,{}) && !seq.count);
    for(bool half:{true,false}){
        unsigned step=half?8:4, pitch=1440*step;
        std::vector<uint8_t> b(2304*pitch);
        Counts out{};
        assert(!read(nullptr,b.size(),pitch,half,out));
        assert(!read(b.data(),b.size()-1,pitch,half,out));
        assert(!read(b.data(),b.size(),pitch+4,half,out));
        auto paint=[&](unsigned x,unsigned y,unsigned c,uint16_t value){
            auto p=b.data()+y*pitch+x*step+c*(half?2:1);
            memcpy(p,&value,half?2:1);
        };
        auto check=[&](unsigned a,unsigned g){
            assert(read(b.data(),b.size(),pitch,half,out));
            assert(out.corner==a && out.grid==g);
        };
        paint(16,16,3,half?0x3c00:255);
        if(half)for(auto v:{0x8000,0x7c00,0xfc00,0x7fff,0xbc00}){
            paint(13,10,0,v);check(0,0);
        }
        check(0,0);
        for(unsigned i=0;i<84;i++)paint(13+i%11,10+i/11,1,1);
        check(84,0);
        paint(48,48,2,1);check(85,0);
        paint(80,16,2,1);paint(1424,2288,0,1);check(85,2);
        paint(1439,2303,0,1);check(85,2);
        Bands bands{};
        uint8_t table[32768]={};
        table[0x3c00]=255;
        std::vector<uint32_t> target(1440*2304,0xff000000u);
        auto bytes=target.size()*4;
        assert(!hessample::bands(b.data(),b.size(),pitch,half,table,target.data(),bytes-1,bands));
        assert(!hessample::bands(b.data(),b.size()-1,pitch,half,table,nullptr,0,bands));
        if(half)assert(!hessample::bands(b.data(),b.size(),pitch,true,nullptr,nullptr,0,bands));
        memset(b.data(),0,b.size());
        Points pts{};
        assert(!measure(b.data(),b.size(),pitch,half,table,nullptr,0,0,pts));
        assert(!measure(b.data(),b.size(),pitch,half,table,target.data(),bytes,2,pts));
        assert(!measure(b.data(),b.size(),pitch,half,table,target.data(),bytes-1,1,pts));
        assert(!measure(b.data(),b.size()-1,pitch,half,table,nullptr,0,3,pts));
        assert(!measure(b.data(),b.size(),pitch+1,half,table,nullptr,0,3,pts));
        if(half)assert(!measure(b.data(),b.size(),pitch,half,nullptr,nullptr,0,2,pts));
        for(unsigned y=0;y<2304;y++)
            for(unsigned x=0;x<1440;x++)paint(x,y,half?0:2,half?0x3c00:255);
        assert(measure(b.data(),b.size(),pitch,half,table,target.data(),bytes,0,pts));
        assert(pts.grid==1440 && pts.mid==1024 && pts.different==2464);
        for(unsigned y=1088;y<1216;y++)
            for(unsigned x=656;x<784;x++)paint(x,y,half?0:2,0);
        assert(measure(b.data(),b.size(),pitch,half,table,nullptr,0,3,pts));
        assert(pts.mid==768 && pts.grid==1436 && !pts.different && pts.slot==3);
        memset(b.data(),0,b.size());
        for(auto xy:{std::pair(36u,4u),std::pair(772u,4u),std::pair(88u,2152u)}){
            paint(xy.first,xy.second,half?0:2,half?0x3c00:255);
            target[xy.second*1440+xy.first]=0x00ff0000;
        }
        assert(hessample::bands(b.data(),b.size(),pitch,half,table,target.data(),bytes,bands));
        for(unsigned i=0;i<3;++i)assert(bands.lit[i]==1 && bands.edges[i]==2);
        assert(!bands.different);
        target[2152*1440+88]=0xff000000;
        assert(hessample::bands(b.data(),b.size(),pitch,half,table,target.data(),bytes,bands));
        assert(bands.different==1);
        assert(hessample::bands(b.data(),b.size(),pitch,half,table,nullptr,0,bands) && !bands.different);
        memset(b.data(),1,b.size());check(4096,3236);
    }
}
