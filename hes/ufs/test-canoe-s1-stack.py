"""Run CB0 switching, actual client path and MCQ together with a software walker."""
from pathlib import Path
import subprocess,tempfile
here=Path(__file__).resolve().parent
display=here.parent/'display'
board=(here/'test-canoe-s1.cpp').read_text().split('int main()')[0]
controller=(here/'test-canoe-mcq.cpp').read_text().split('struct Feed {')[0]
client=(here/'test-canoe-client.py').read_text().split("code=r'''")[1].split('struct {struct Engine')[0]
entry=(display/'canoe_io.inc').read_text()
take=entry[entry.index('    bool takeDomain()'):entry.index('#endif',entry.index('    bool takeDomain()'))]
src=(display/'canoe_client.inc').read_text()
src=src[src.index('static unsigned hesClientStats'):src.index('static void hesClientSync')]+src[src.index('extern "C" int hesWideClient'):]
code='#define HES_UFS_S1 1\n'+board+controller+client+r'''
struct TestDomain:Board {
    CanoeS1 &s1=d;
    bool attached(){return d.phase()==d.Live;}
    bool held(bool){return d.current(*this);}
    auto map(const CanoePool::Scatter &s,CanoeS1::Mapping &m,const CanoePool::Scatter *p,CanoeS1::Mapping *q){
        if(fault==16){ // force a failure while installing the second slice
            assert(p && q);
            return d.map(*this,s,m,&s,q);
        }
        return d.map(*this,s,m,p,q);
    }
    bool release(const CanoeS1::Mapping &m,bool done,const CanoeS1::Mapping *q){
        auto before=drains;
        bool ok=d.release(*this,m,done,q);
        if(ok)assert(drains==before+1);
        return ok;
    }
} hesUfsDomain;
struct Device:StreamMock {
    CanoeMcq engine;
    CanoePool pool;
    bool held(){
        if(hesUfsDomain.attached())return hesUfsDomain.held(true);
        hesUfsDomain.busy=rd(0x60) || rd(0x300);
        return true;
    }
''' + take + r'''
    unsigned pop(CanoePool::Job &job){
        unsigned id=pool.take();
        if(id<pool.slots)job=pool.job[id];
        return id;
    }
    void ready(unsigned id){pool.finish(id,pool.slots,true);}
    void wr(unsigned a,unsigned v){
        if(a>=0x21000 && a<0x21a00 && (a&255)==4){
            auto &d=hesUfsDomain;
            unsigned q=(a-0x21004)/256;
            auto desc=ring(engine.sq(q))+rd(a-4)/4;
            uint64_t ucd=uint64_t(desc[5])<<32|desc[4];
            assert(d.walk(ucd&~4095ull)==base);
            auto cmd=command(ucd);
            unsigned prds=fault>=12?2:1;
            unsigned len=fault>=12?28*4096:8192;
            assert((cmd[0]>>24)==15 && desc[7]==0x180000+prds);
            for(unsigned part=0;part<prds;part++){
                auto p=cmd+24+part*4;
                uint64_t dest=uint64_t(p[1])<<32|p[0];
                assert(dest==d.s1.client+part*len && dest!=bus && !p[2] && p[3]+1==len);
                for(unsigned i=0;i<len;i+=4096)assert(d.walk(dest+i)==clientPage(part*len+i));
            }
            assert(!d.walk(d.s1.client+clientBytes()) && !d.walk(bus));
        }
        StreamMock::wr(a,v);
    }
} canoeIO;
unsigned hesQueueRead(unsigned lba,unsigned n,bool,unsigned *peer,uint64_t a,const CanoePool::Scatter *sg,uint64_t b){
    assert(lba>=57510656 && lba+n<=57510656+clientBytes()/4096);
    assert(a==CanoeS1::client+uint64_t(lba-57510656)*4096 && !sg);
    if(fault==6 || fault==21)return CanoePool::slots;
    canoeIO.client=a;
    assert(!peer && b==(fault>=12?a+n*4096:0));
    return canoeIO.pool.submit(lba,n,a,sg,b);
}
bool hesWaitSlot(unsigned id,bool direct){
    assert(direct && id==15 && canoeIO.pool.n==1);
    if(fault==7 || !canoeIO.engine.stream(canoeIO,canoeIO))return false;
    assert(canoeIO.pool.job[id].state==CanoePool::Ready);
    return fault!=17;
}
void hesWideRelease(unsigned id){
    canoeIO.pool.release(id);++released;
}
''' + src + r'''
int main(int argc,char **){
    auto &d=hesUfsDomain;
    auto &e=canoeIO.engine;
    assert(d.prepare());
    e.extraMem=canoeIO.extra;e.extraBus=d.extension;e.macDepth=16;
    canoeIO.reg[1]=0x8000f;
    assert(e.start(canoeIO) && d.attached() && e.rings==10);
    for(unsigned q=2;q<10;q++){
        unsigned a=e.cfg+64*q;
        for(unsigned off:{4u,36u}){
            uint64_t addr=uint64_t(canoeIO.rd(a+off+4))<<32|canoeIO.rd(a+off);
            assert(addr==d.s1.extra+2048*(q-2)+(off==4?0:1024));
            assert(d.walk(addr&~4095ull)==d.extension+4096*((q-2)/2));
        }
    }
    for(unsigned n:{0u,6u,8u,9u,10u,11u,12u,13u,14u,15u,16u,18u,19u,20u,21u,argc==1?7u:17u}){
        fault=n;held=flushes=released=queries=0;
        IOMemoryDescriptor md;unsigned char *ptrs[56]={};
        IOMemoryMap *m=nullptr;
        if(n==12)assert(!hesWideClient(&md,0,57510656+457,56,ptrs,&m) && !m && !held);
        int rc=hesWideClient(&md,0,57510656,clientBytes()/4096,ptrs,&m);
        auto p=ptrs[0];
        if(n==12 || n==13 || n==14)assert(queries==(n==12?1u:n==13?56u:19u));
        bool mapped=n==9 || (n>=18 && n<=20);
        assert(bool(m)==mapped && views==unsigned(mapped));
        if(m)m->release();
        if(n==7 || n==17){assert(rc==-1 && held==2 && !released && !p && d.s1.phase()==d.s1.Isolated && d.s1.used);break;}
        assert(!d.s1.used && !d.walk(d.s1.client) && !d.walk(d.s1.client+28*4096));
        if(n==6 || n==10 || n==11 || n==15 || n==16 || n==21)assert(!rc && !p && !held && !released);
        else{
            assert(rc==(n>=12?2:1) && held==1 && released==1 && flushes==2);
            for(unsigned j=0;j<(n>=12?28*rc:2);++j)
                assert(uintptr_t(ptrs[j])==(n>=12 && n<=14?hesClientAlias(clientPage(j*4096)):kernel+j*4096));
            assert(!md.complete(kIODirectionIn) && !held);
        }
    }
    assert(e.completed==(argc==1?9u:10u) && hesClientKinds[5]==2 && hesClientKinds[6]==338 && !views);
    assert(hesUfsViews[0]==168 && hesUfsViews[1]==170 && hesUfsViews[2]==3 && hesUfsViews[3]==4);
    assert(hesUfsViews[4]==2 && hesUfsViews[5]==2 && hesUfsViews[6]==2);
    puts("S1 stack: 10 SQ/CQ, 224 KiB one tag / two PRDs, fragmented pages, alias, tag saturation and lost completion OK");
}
'''
with tempfile.TemporaryDirectory() as tmp:
    subprocess.run(['xcrun','clang++','-std=c++17','-fsanitize=address,undefined','-I',str(here),
                    '-x','c++','-','-o',tmp+'/t'],input=code,text=True,check=True)
    subprocess.run([tmp+'/t'],check=True,timeout=10)
    subprocess.run([tmp+'/t','peer-timeout'],check=True,timeout=10)
