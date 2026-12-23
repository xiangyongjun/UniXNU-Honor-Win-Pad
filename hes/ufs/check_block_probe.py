from pathlib import Path
import subprocess,tempfile,sys
from replay_descriptor import build
from struct import pack
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'system'))
from root_samples import samples,saved,image
src=(here/'test-batch.cpp').read_text().split('struct RestoreMock')[0].replace('w[1024]','w[16384]')
src+=r'''
#include <cstdio>
struct Disk:Mock {
    unsigned fullChecks=0,currentChecks=0;
    bool held(){++fullChecks;return Mock::held();}
    bool heldCurrent(){++currentChecks;return Mock::held();}
    unsigned mode,blocks=0,attr=0,failAttr=7;
    Disk(unsigned n):Mock(0),mode(n){}
    unsigned damage=0;
    void sync(){if(damage)w[damage]^=1;}
    void write(unsigned o,unsigned v){
        if(o==0x90 && uic==4){
            constexpr unsigned ids[]={0x1568,0x1583,0x1560,0x1580,0x1571,0x156a,0x1587};
            constexpr unsigned values[]={4,4,2,2,0x11,2,4};
            assert(attr<7 && v==1 && !read(0x20) && read(0x94)==(ids[attr]<<16));
            regs[8]=0x400;regs[0x98/4]=attr==failAttr;regs[0x9c/4]=values[attr++];return;
        }
        if(o!=0x58 || w[0]!=0x05000000)return Mock::write(o,v);
        assert(v==1 && !read(0x58));
        if(!mode){
            fwrite(w,1,32,stdout);fwrite(w+256,1,32,stdout);fwrite(w+280,1,16,stdout);
        }
        auto p=reinterpret_cast<uint8_t *>(w+264);
        w[2]=0;regs[8]=0x401;regs[25]=1;p[0]=0x21;
        if(mode==1){regs[22]=1;return;}
        if(mode==2){w[2]=3;return;}
        if(mode==3){p[7]=2;return;}
        if(mode==4 || (mode==5 && !blocks)){
            p[7]=2;p[11]=20;p[33]=18;p[34]=0x70;p[36]=6;p[46]=0x29;blocks++;return;
        }
        if(w[283]==7){
            w[1024]=__builtin_bswap32(124637183u);w[1025]=__builtin_bswap32(mode==6?512u:4096u);
        }else{
            assert(fread(w+1024,1,w[283]+1,stdin)==w[283]+1);
            if(mode==7)w[1025]^=1;
        }
        blocks++;
    }
};
int main(int,char **argv){
    unsigned n=argv[1][0]-'0';
    Disk m(n);BatchReport r{};
    batch(m,m.w,base,tr,tm,r,true,n==8,0,1,n==8);
    if(n==8){
        assert(!r.error && !r.restored && r.checked==30 && r.stage==8);
        assert(m.attr==7 && r.gears==0x04040202 && r.linkMode==0x110204);
        for(unsigned i=0;i<7;i++){
            Disk bad(8);bad.failAttr=i;BatchReport failure{};
            batch(bad,bad.w,base,tr,tm,failure,true,true,0,1,true);
            assert(failure.error==0x60+i && !bad.commands && !bad.blocks);
        }
        unsigned cases[]={57510655,57510656,61049088,61761280,61774591,61774592,61802236,61807804,61807975,61807976};
        for(unsigned lba:cases){
            BatchReport read{};
            batch(m,m.w,base,tr,tm,read,true,true,lba);
            if(lba<57510656 || lba==61802236 || lba==61807804 || lba>=61807976)assert(read.error==0x4b);
            else assert(!read.error && read.stage==8 && read.lba==lba && !read.restored);
        }
        assert(m.blocks==37);
        for(unsigned word=0;word<16;word++){
            unsigned idx=word<8?word+256:word<12?word+272:word-8;
            m.damage=idx;
            BatchReport damaged{};
            batch(m,m.w,base,tr,tm,damaged,true,true,57510656,14);
            assert(damaged.error==0x41 && m.blocks==37);
        }
        m.damage=0;
        unsigned ends[]={61049088,61761280,61774592,61802236,61807804,61807976};
        for(unsigned end:ends){
            for(unsigned n=0;n<=15;n++){
                m.w[15360]=0xfeedbeef;
                BatchReport test{};
                unsigned before=m.blocks,full=m.fullChecks,quick=m.currentChecks;
                batch(m,m.w,base,tr,tm,test,true,true,end-14,n);
                assert(m.w[15360]==0xfeedbeef);
                if(n>=1 && n<=14){
                    assert(m.fullChecks-full==2 && m.currentChecks-quick==3);
                    assert(test.stage==8 && !test.error && m.blocks==before+1);
                    auto q=reinterpret_cast<uint8_t *>(m.w+256);
                    assert(q[24]==n && q[14]==n*16 && !q[15] && m.w[283]==4096*n-1);
                }else assert(test.error==0x4b && m.blocks==before);
            }
            BatchReport cross{};
            batch(m,m.w,base,tr,tm,cross,true,true,end-1,2);
            assert(cross.error==0x4b);
        }
        return 0;
    }
    unsigned code[]={0,0x49,0x43,0x44,0x47,0,0x48,0x4a};
    assert(r.error==code[n]);
    if(!r.error)assert(r.checked==30 && r.restored && r.stage==8);
    else assert(!r.checked && !r.restored);
}
'''
with tempfile.TemporaryDirectory() as d:
    exe=Path(d)/'disk'
    subprocess.run(['xcrun','clang++','-std=c++17','-I',str(here),'-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-x','c++','-','-o',exe],input=src,text=True,check=True)
    buf=bytearray()
    expected=bytearray()
    for lba in [-1,*samples()]:
        w,q,p=build(0xbf510000,0,block=lba)
        expected+=pack('<8I',*w)+q+p
        if lba<0:continue
        pos,file=(124636672,saved/'new-backup.bin') if lba>=124636672 else (57510400,image) if lba>=57510400 else (0,saved/'new-primary.bin')
        with file.open('rb') as f:
            f.seek((lba-pos)*4096)
            buf+=f.read(4096)
    for i in range(9):
        got=subprocess.check_output([exe,str(i)],input=buf+bytes(24576+6*105*4096))
        if i==0:assert got==expected
print('31 UFSDxe requests including PRDT and 30 saved sectors match; 9 disk cases OK')
