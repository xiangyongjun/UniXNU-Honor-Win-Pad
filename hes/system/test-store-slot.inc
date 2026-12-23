#include "../ufs/store_slot.h"
struct Slot {
    alignas(4096) uint32_t words[16384]{};
    uint32_t syncBytes=0, door=0, note=0, status=0x400, submissions=0;
    bool owner=true, timeout=false, corrupt=false, badStatus=false;
    static constexpr uint32_t base=0xbd220000, task=0xc0001000;
    bool held(){return owner;}
    void sync(){if(corrupt)words[256]^=1;}
    void shortWait(){}
    void wait(){}
    unsigned read(unsigned off){
        switch(off){
        case 0x50:return base;
        case 0x70:return task;
        case 0x60:case 0x34:return 1;
        case 0x30:return 0x10f;
        case 0x58:return door;
        case 0x64:return note;
        case 0x20:return status;
        default:return 0;
        }
    }
    void write(unsigned off,unsigned v){
        assert(v==1);
        if(off==0x64){note=0;return;}
        if(off==0x20){status=0x400;return;}
        assert(off==0x58);
        ++submissions;
        if(timeout){door=1;return;}
        auto q=reinterpret_cast<uint8_t *>(words+256);
        assert(words[2]==15 && words[4]==base+1024);
        if(q[16]==0x35)assert(words[0]==0x01000000 && !(words[7]&65535) && syncBytes==4096);
        else{
            assert(words[7]==0x180001 && words[280]==base+4096 && words[283]==32767 && syncBytes==36864);
            if(q[16]==0x2a)assert(words[0]==0x03000000 && words[1024]==42);
            else {assert(words[0]==0x05000000);words[1024]=73;}
        }
        words[2]=0;q[32]=0x21;q[39]=badStatus?2:0;note=1;status=0x401;
    }
    bool execute(const Command &c,uint32_t n,uint8_t *d,const uint8_t *s,Completion &r){
        return executeSlot(*this,words,base,task,c,n,d,s,r);
    }
};
static void testSlot(){
    Slot io;
    Transport<Slot> t(io);
    uint8_t data[32768]={42};
    assert(t.writeFua(first,8,data) && t.writeCached(first,8,data) && t.sync());
    assert(t.read(first,8,data) && data[0]==73);
    Command bad;
    Completion result;
    assert(bad.build(first,8,true));
    bad.bytes[18]=255;
    assert(!io.execute(bad,sizeof(data),nullptr,data,result));
    io.owner=false;assert(!t.sync());io.owner=true;
    io.corrupt=true;assert(!t.sync());io.corrupt=false;
    assert(io.submissions==4);
    io.badStatus=true;data[0]=17;
    assert(!t.read(first,8,data) && data[0]==17);
    Slot stalled;
    stalled.timeout=true;
    Transport<Slot> transport(stalled);
    Window<Transport<Slot>> window(transport,true);
    assert(!window.sync() && !window.sync() && stalled.submissions==1);
}
