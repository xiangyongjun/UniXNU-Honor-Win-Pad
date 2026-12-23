"""Exercise the ArmCpu sampler with synthetic distributor reads."""
from pathlib import Path
import tempfile, subprocess
root=Path(__file__).resolve().parents[2]
src=(root/'upstream/drivers/ArmCpu/ArmCpu.cpp').read_text()
start=src.rindex('extern "C" uint32_t armcpu_spi_observe ')
fn=src[start:src.index('\n}',start)+2]
code=r'''
#include <cassert>
#include <stdint.h>
static uint32_t gDist=1,armcpu_gic_ready=1,gSpiRoutes[1024],typer=9,mask,reads;
static uint32_t read32(uint32_t base,uint32_t offset){
    assert(base==1);
    constexpr unsigned offsets[]={4,0xa4,0x124,0x224,0x324,0xc48};
    assert(reads<6 && offset==offsets[reads]);
    unsigned i=reads++;
    if(!i)return typer;
    if(i==4 && (mask&64))gSpiRoutes[297]^=1;
    unsigned bit=i==5?19:9;
    return (1u<<(bit+1))|(((mask>>(i-1))&1u)<<bit);
}
''' + fn + r'''
int main(){
    assert(!armcpu_spi_observe(31) && !armcpu_spi_observe(1020) && !reads);
    gDist=0;assert(!armcpu_spi_observe(297) && !reads);
    gDist=1;armcpu_gic_ready=0;assert(!armcpu_spi_observe(297) && !reads);
    armcpu_gic_ready=1;typer=8;assert(!armcpu_spi_observe(297) && reads==1);
    reads=0;typer=~0u;assert(!armcpu_spi_observe(297) && reads==1);
    typer=9;
    for(mask=0;mask<128;mask++){
        reads=0;gSpiRoutes[297]=(mask>>5)&1;
        assert(armcpu_spi_observe(297)==(128|mask|((mask&64)?32u:0u)));
        assert(reads==6);
    }
}
'''
with tempfile.TemporaryDirectory() as tmp:
    exe=Path(tmp)/'test'
    subprocess.run(['xcrun','clang++','-std=c++17','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-x','c++','-','-o',exe],input=code,text=True,check=True)
    subprocess.run([exe],check=True)
print('SPI297: 128 state combinations and unavailable cases OK')
