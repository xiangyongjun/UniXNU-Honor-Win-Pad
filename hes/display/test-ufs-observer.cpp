#include <initializer_list>
#include <cassert>
#include <cstring>
static unsigned hesUfsSamples,hesHciReport[6],fault,released,detached,registered;
struct IODeviceMemory{
    static IODeviceMemory *withRange(unsigned a,unsigned n){
        assert(a==0x1d84000 && n==4096);
        static IODeviceMemory m;return fault==13?nullptr:&m;
    }
    unsigned getPhysicalAddress(){return fault==17?0:0x1d84000;}
    unsigned getLength(){return fault==18?0:4096;}
    void release(){}
};
struct OSArray{
    static OSArray *withCapacity(unsigned n){assert(n==1);return fault==14?nullptr:new OSArray;}
    bool setObject(IODeviceMemory *m){return m && fault!=15;}
    void release(){delete this;}
};
struct OSData{
    unsigned report[6]={};
    unsigned getLength(){return fault==19?0:24;}
    void *getBytesNoCopy(){return fault==20?nullptr:report;}
};
#define OSDynamicCast(T,x) (x)
struct IOService{
    IOService *owner=nullptr;
    bool isOpen(IOService *c=nullptr){return c?owner==c:owner!=nullptr;}
    bool open(IOService *c){
        if(fault==21)return false;
        if(owner)return fault==22;
        owner=c;return true;
    }
    void close(IOService *c){if(owner==c)owner=nullptr;}
    OSData data;
    bool installed=false;
    void setDeviceMemory(OSArray *){installed=true;}
    IODeviceMemory *getDeviceMemoryWithIndex(unsigned i){
        assert(!i && installed);return fault==16?nullptr:IODeviceMemory::withRange(0x1d84000,4096);
    }
    static IOService *getResourceService(){static IOService parent;return fault==2?nullptr:&parent;}
    bool init(){return fault!=4;}
    void setName(const char *name){assert(!strcmp(name,"HESUFSObserver"));}
    bool setProperty(const char *key,void *p,unsigned len){
        assert(!strcmp(key,"HESPassiveHCI") && p==hesHciReport && len==24);
        return fault!=7;
    }
    bool attach(IOService*){return fault!=5;}
    bool start(IOService*){return fault!=6;}
    void detach(IOService*){detached++;}
    void registerService(){registered++;}
    void release(){released++;delete this;}
    static IOService *nameMatching(const char *){return fault==8?nullptr:new IOService;}
    static IOService *getMatchingServices(IOService*){return fault==9?nullptr:new IOService;}
    IOService *getNextObject();
    OSData *getProperty(const char *){return fault==11?nullptr:&data;}
    bool isValid(){return fault!=12;}
};
#include "ufs-resource.inc"
#include "ufs-observer.inc"
IOService *IOService::getNextObject(){return fault==10?nullptr:hesObserver;}
int main(){
    for(hesUfsSamples=0;hesUfsSamples<3;hesUfsSamples++)assert(hesPublishObserver()==1);
    for(unsigned i:{2u,4u,5u,6u,7u}){
        fault=i;assert(hesPublishObserver()==(i==7?4:i));
        assert(!hesFindObserver() && !registered);
    }
    assert(released==4 && detached==1);
    for(fault=13;fault<=15;++fault)assert(hesPublishObserver()==8 && !registered);
    fault=0;assert(!hesPublishObserver() && hesPublishObserver()==7 && registered==1);
    assert(hesFindObserver()==1);
    for(fault=8;fault<=12;fault++)assert(hesFindObserver()==fault-6);
    assert(hesCheckRange(nullptr,3)==0x10003);
    for(fault=16;fault<=20;++fault)assert(hesCheckRange(hesObserver,1)==fault-14);
    fault=0;
    assert(hesCheckRange(hesObserver,1)==1);
    hesObserver->data.report[0]=~0u;
    assert(hesCheckRange(hesObserver,1)==0x20);
    assert(hesClientCheck(hesObserver)==1 && !hesObserver->isOpen());
    fault=21;assert(hesClientCheck(hesObserver)==4);
    fault=22;assert(hesClientCheck(hesObserver)==5 && !hesObserver->isOpen());
    fault=4;assert(hesClientCheck(hesObserver)==3);
    assert(hesClientCheck(nullptr)==2);
    hesObserver->release();
}
