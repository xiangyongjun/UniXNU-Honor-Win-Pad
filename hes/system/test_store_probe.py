"""Run the HES diagnostic binding against a memory-only mock UFS controller."""
from pathlib import Path
import subprocess,tempfile

here=Path(__file__).resolve().parent
window=(here/'HesWindow.cpp').read_text()
window=window[window.index('#ifdef HES_DATA_ROOT\n#include "store_callbacks.h"'):]
batch=(here.parent/'display/batch.inc').read_text()
issue=batch[batch.index('extern "C" bool hesStoreIssue('):].split('\n#endif\nunsigned hesReadLimit')[0]
mock=r'''
#define HES_STORE_PROBE 1
#define HES_DATA_ROOT 1
#define HES_DESKTOP 1
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "store_probe.h"
#include "../ufs/store_transport.h"
static bool held,available=true,failed;
static unsigned reads,logs;
static uint8_t block[4096]{};
extern "C" {
uint8_t native_ram_block_seed_sha256[32]={7};
void hesStoreLock(){assert(!held);held=true;}
void hesStoreUnlock(){assert(held);held=false;}
bool hesStoreMedia(){assert(held);return available;}
void hes_record(const char *line){
    assert(!held && !strncmp(line,"MARK STORE RO status=",21));++logs;
}
}
static bool hesStoreExecuteLocked(const hesstore::Command &cmd,uint32_t n,
        uint8_t *dst,const uint8_t *src,hesstore::Completion &reply){
    assert(held && !src && dst && n==4096 && cmd.bytes[16]==0x28 && cmd.bytes[24]==1);
    ++reads;
    if(failed)return false;
    memcpy(dst,block,4096);
    reply.ocs=0;reply.response[0]=0x21;
    return true;
}
'''
tests=r'''
int main(int argc,char **argv){
    using namespace hesstore;
    assert(argc==2);
    unsigned status=unsigned(atoi(argv[1]));
    auto key=native_ram_block_seed_sha256;
    if(status!=ZeroHeader)persist::encodeHeader(block,pages,key,9);
    if(status==Foreign)block[0]^=1;
    if(status==Damaged)block[63]^=1;
    if(status==OtherSeed)key[4]^=1;
    if(status==ReadFailed)failed=true;
    if(status==Unavailable)available=false;
    assert(!native_ufs_store_mode() && !reads && !logs);
    hesStoreBind();
    assert(!native_ufs_store_mode() && !native_ufs_store_mode());
    assert(hes_store_check==status && logs==1 && !held && !activeStore);
    assert(reads==unsigned(available));
    assert(!native_ufs_store_write(0,1,block) && !native_ufs_store_write_cached(0,1,block));
    assert(!native_ufs_store_sync() && !native_ufs_store_open(blocks,nullptr,nullptr));
    Completion reply{};
    Command cmd{};
    assert(cmd.build(first,1,false));
    for(auto &v:cmd.bytes){
        v^=1;
        assert(!hesStoreIssue(cmd,4096,block,nullptr,reply));
        v^=1;
    }
    assert(!hesStoreIssue(cmd,4096,block,block,reply));
    assert(!hesStoreIssue(cmd,8192,block,nullptr,reply));
    assert(cmd.build(first,1,true));
    assert(!hesStoreIssue(cmd,4096,nullptr,block,reply));
    assert(cmd.build(first+1,1,false));
    assert(!hesStoreIssue(cmd,4096,block,nullptr,reply));
    cmd={};cmd.bytes[16]=0x35;
    assert(!hesStoreIssue(cmd,0,nullptr,nullptr,reply));
    assert(reads==unsigned(available));
}
'''
with tempfile.TemporaryDirectory() as d:
    exe=Path(d)/'probe'
    subprocess.run(['clang++','-std=c++17','-I',here,'-Wall','-Werror','-fsanitize=address,undefined',
                    '-fno-sanitize-recover=all','-x','c++','-','-o',exe],
                   input='\n'.join([mock,issue,window,tests]),text=True,check=True)
    for i in range(7):subprocess.run([exe,str(i)],check=True)
print('Read-only probe: seven outcomes, single read, invalid commands, write and sync refusal OK')

# The wide dispatcher must not consume the legacy slot before the one-shot
# header read, or start while diskLock is held. Exercise the actual callback.
hook=batch[batch.index('static bool hesWideReserved;'):].split('\n#endif',1)[0]
assert 'dispatchIO.start();' not in batch[batch.index('    hesStoreValidated=true;'):]
assert batch.index('hesWideReserved=mappingBytes>65536;')<batch.index('    hesStoreBind();')
wide=r"""
extern "C" unsigned hes_store_check;
unsigned storageFail;
static struct {
    unsigned starts=0;
    void start(){assert(!held && hes_store_check!=0xff);++starts;}
} dispatchIO;
"""
with tempfile.TemporaryDirectory() as d:
    exe=Path(d)/'wide'
    cases=tests.replace('    hesStoreBind();','    hesWideReserved=true;hesStoreBind();assert(!dispatchIO.starts);').replace(
        '    assert(hes_store_check==status','    assert(dispatchIO.starts==1);assert(hes_store_check==status')
    code='\n'.join([mock,wide,hook,issue,window,cases])
    subprocess.run(['clang++','-std=c++17','-DHES_UFS_WIDE','-I',here,'-Wall','-Werror',
                    '-fsanitize=address,undefined','-x','c++','-','-o',exe],input=code,text=True,check=True)
    for i in range(7):subprocess.run([exe,str(i)],check=True)
print('Wide MCQ starts once, after header probe status and unlock OK')

# Compile the separate resume-only branch too. Each process models one boot.
resume=r'''
#define HES_DATA_ROOT 1
#define HES_DESKTOP 1
#include "test-store-sim.h"
#include <cstdlib>
static Sim medium;
static unsigned scenario,commands;
static bool held;
static bool PE_parse_boot_argn(const char *name,unsigned *value,size_t n){
    assert(n==sizeof(unsigned));
    if(!strcmp(name,"data-reset")){*value=scenario==3;return scenario==3 || scenario==4;}
    assert(!strcmp(name,"data-persist"));
    *value=scenario==2?1:2;
    return scenario!=1;
}
extern "C" {
uint8_t native_ram_block_seed_sha256[32]={7};
void hesStoreLock(){assert(!held);held=true;}
void hesStoreUnlock(){assert(held);held=false;}
bool hesStoreMedia(){assert(held);return scenario!=5;}
}
static bool hesStoreExecuteLocked(const Command &cmd,uint32_t n,
        uint8_t *dst,const uint8_t *src,Completion &result){
    assert(held);
    ++commands;
    if(scenario!=0)assert(dst && !src);
    return scenario!=10 && medium.execute(cmd,n,dst,src,result);
}
'''
resume_tests=r'''
int main(int argc,char **argv){
    assert(argc==2);
    scenario=unsigned(atoi(argv[1]));
    auto key=native_ram_block_seed_sha256;
    if(scenario==6)key[0]=0;
    auto &header=medium.data[first];
    if(scenario!=7)persist::encodeHeader(header.data(),pages,key,9);
    if(scenario==8)header[60]^=1;
    if(scenario==9)key[0]^=1;
    auto initial=header;
    hesStoreBind();
    assert(native_ufs_store_mode()==((scenario>=1 && scenario<=4)?0u:2u));
    assert((native_ufs_store_gpt_check()==1)==(scenario==0));
    uint64_t base=0;
    assert(bool(native_ufs_store_open(blocks,&base,nullptr))==(scenario==0));
    uint8_t data[4096]={0x34};
    unsigned before=commands;
    assert(!native_ufs_store_write(0,1,data) && !native_ufs_store_write_cached(0,1,data));
    assert(!native_ufs_store_write(blocks-pages-1,2,data) && commands==before);
    if(scenario){
        assert(!native_ufs_store_write(1,1,data) && !native_ufs_store_write_cached(blocks-pages,1,data));
        assert(!native_ufs_store_sync() && !medium.writes && medium.pending.empty());
        assert(commands==unsigned(scenario>=7));
    }else{
        assert(base==first && native_ufs_store_write_cached(blocks-1,1,data));
        assert(native_ufs_store_sync() && medium.data.at(end-reserve-1)[0]==0x34);
    }
    assert(!held && initial==header);
}
'''
with tempfile.TemporaryDirectory() as d:
    exe=Path(d)/'resume'
    subprocess.run(['clang++','-std=c++17','-I',here,'-Wall','-Werror','-fsanitize=address,undefined',
                    '-fno-sanitize-recover=all','-x','c++','-','-o',exe],
                   input='\n'.join([resume,issue,window,resume_tests]),text=True,check=True)
    for i in range(11):subprocess.run([exe,str(i)],check=True)
print('Resume-only binding: 11 in-memory cases, immutable header and no reset OK')
