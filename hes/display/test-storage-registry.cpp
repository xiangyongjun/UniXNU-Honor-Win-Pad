#include <cassert>
static unsigned mode,created,live,walks;
struct OSSymbol {
    unsigned i;
    static const OSSymbol *withCString(const char *){
        if(mode==1 && created==4)return nullptr;
        ++live;
        return new OSSymbol{created++};
    }
    void release() const {--live;delete this;}
};
struct OSMetaClass{
    static bool getMetaClassWithName(const OSSymbol *s){return s->i<6;}
};
constexpr int gIOServicePlane=1,kIORegistryIterateRecursively=2;
struct IORegistryIterator {
    unsigned pos=0;
    static IORegistryIterator *iterateOver(int plane,int flags){
        assert(plane==1 && flags==2);
        ++walks;
        if(mode==2)return nullptr;
        ++live;
        return new IORegistryIterator;
    }
    IORegistryIterator *getNextObject(){
        unsigned limit=mode==3?4097:mode==5?0:mode==6 && walks==1?1:20;
        if(pos>=limit)return nullptr;
        ++pos;return this;
    }
    bool metaCast(const OSSymbol *s){return s->i==0 || (s->i<6 && pos<=s->i);}
    bool isValid(){return mode!=4 && (mode!=6 || walks==2);}
    void release(){--live;delete this;}
};
#include "storage-registry.inc"
int main(){
    unsigned expected[]={0x00fc0014,0x01f00000,0x02fc0000,0x03fc1000,0x04fc0014,0x05fc0000,0x00fc0014};
    for(mode=0;mode<7;mode++){
        created=walks=0;
        unsigned info=0;
        assert(hesStorageServices(info)==((!mode||mode==6)?0xe1234500u:~0u));
        assert(info==expected[mode] && !live);
        assert(walks==(mode==1?0u:mode==4||mode==6?2u:1u));
    }
}
