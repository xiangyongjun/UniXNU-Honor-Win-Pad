"""Exercise HES pairing against a replaceable mock HID registry."""
from pathlib import Path
import subprocess, tempfile
source=(Path(__file__).resolve().parents[1]/'package/HesInput.cpp').read_text()
pair=source[source.index('static bool pairNumber'):source.index('#else',source.index('static bool pairNumber'))]
test=r"""
#include <cassert>
#include <map>
#include <string>
#include <vector>
struct OSObject {
    virtual ~OSObject()=default;
    bool isEqualTo(OSObject *p){return p==this;}
    void release(){}
};
struct OSNumber:OSObject {unsigned value;unsigned unsigned32BitValue(){return value;}};
OSObject yes,uuid,container;
auto kOSBooleanTrue=&yes;
#define OSDynamicCast(T,x) dynamic_cast<T *>(x)
#define OSSafeReleaseNULL(x) do{if(x)x->release();x=nullptr;}while(0)
struct Iterator {
    OSObject *child;
    OSObject *getNextObject(){auto p=child;child=nullptr;return p;}
    void release(){delete this;}
};
struct IORegistryEntry:OSObject {
    std::string kind;
    std::map<std::string,OSObject*> properties;
    std::map<std::string,OSNumber> numbers;
    IORegistryEntry *child=nullptr;
    unsigned writes=0;
    bool fail=false;
    bool metaCast(const char *s){return kind==s;}
    Iterator *getChildIterator(int){return new Iterator{child};}
    OSObject *copyProperty(const char*k){return properties[k];}
    bool setProperty(const char*k,OSObject*v){
        if(fail)return false;
        ++writes;properties[k]=v;return true;
    }
    bool setProperty(const char*k,unsigned long long n,int bits){
        assert(bits==32);numbers[k].value=n;return setProperty(k,&numbers[k]);
    }
};
using IOService=IORegistryEntry;
int gIOServicePlane,reportedCount;
void hes_record(const char*){++reportedCount;}
"""+pair+r"""
int main(){
    IOService device,iface,driver,next;
    device.child=&iface;iface.child=&driver;
    iface.kind="IOHIDInterface";driver.kind="IOHIDEventDriver";
    device.properties["displayUUID"]=&uuid;
    native_hid_live_checkpoint(&device);
    assert(!reportedCount && !driver.writes);
    device.properties["kUSBContainerID"]=&container;
    driver.fail=true;
    native_hid_live_checkpoint(&device);
    assert(!reportedCount);
    driver.fail=false;
    for(int i=0;i<500;i++)native_hid_live_checkpoint(&device);
    assert(reportedCount==1 && !device.writes && iface.writes==7 && driver.writes==7);
    assert(driver.properties["displayUUID"]==&uuid && iface.properties["kUSBContainerID"]==&container);
    iface.numbers["PrimaryUsage"].value=6;
    next.kind="IOHIDEventService";iface.child=&next;
    native_hid_live_checkpoint(&device);
    assert(next.writes==7 && iface.writes==8 && iface.numbers["PrimaryUsage"].value==4);
    assert(reportedCount==1);
}
"""
with tempfile.TemporaryDirectory() as tmp:
    exe=Path(tmp)/'pair'
    subprocess.run(['clang++','-std=c++17','-fsanitize=address,undefined','-x','c++','-','-o',exe],input=test,text=True,check=True)
    subprocess.run([exe],check=True)
print('HES HID interface, matching identifiers, idempotence and driver replacement OK')
