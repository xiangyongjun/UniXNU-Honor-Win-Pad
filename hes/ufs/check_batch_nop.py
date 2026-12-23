"""Cross-check the first submitted bytes against the local UFSDxe replay."""
from pathlib import Path
from tempfile import TemporaryDirectory
from subprocess import run, check_output
from struct import pack
from replay_nop import build
from replay_descriptor import build as descriptor
here=Path(__file__).resolve().parent
src=(here/'test-batch.cpp').read_text()
marker='        if(fault==10 || (fault==15 && query))'
assert src.count(marker)==1
src='#include <cstdio>\nstatic unsigned captured=0;\n'+src.replace(marker,'''        if(!fault && captured<4 && commands==captured+1){
            ++captured;
            assert(fwrite(w,1,32,stdout)==32);
            assert(fwrite(q,1,32,stdout)==32);
        }
'''+marker)
src=src.replace('if(o==0x58 && w[4]==base+1536){','''if(o==0x58 && w[4]==base+1536){
            if(!mode){
                assert(fwrite(w,1,32,stdout)==32);
                assert(fwrite(w+384,1,32,stdout)==32);
            }''')
with TemporaryDirectory() as d:
    for base in (0xbd220000,0xbf510000,0xbfff0000):
        test=Path(d)/'batch'
        run(['xcrun','clang++','-std=c++17','-I',str(here),'-Wall','-Wextra','-Werror',
             '-fsanitize=address,undefined','-x','c++','-','-o',str(test)],
             input=src.replace('base=0xbf510000',f'base={base}'),text=True,check=True)
        words,req=build(base,0)
        desc,read=descriptor(base,0)
        # Only the UCD address moves, since the batch retains the NOP buffer.
        assert desc[4]==base+1024
        desc=desc[:4]+(base+2048,)+desc[5:]
        expected=pack('<8I',*words)+req
        for op in (3,0):
            fw,fq=descriptor(base,0,op)
            assert fw[4]==base+1024
            expected+=pack('<8I',*fw[:4],base+3072,*fw[5:])+fq
        sw,sq=descriptor(base,0,activate=True)
        assert sw[4]==base+1024
        start=pack('<8I',*sw[:4],base+1536,*sw[5:])+sq
        assert check_output([test])==expected[:128]+start+expected[128:]+pack('<8I',*desc)+read
print('Batch UTRD NOP OUT, START STOP, READ ATTR/FLAG and relocated descriptor read match UFSDxe at all 3 bases')
