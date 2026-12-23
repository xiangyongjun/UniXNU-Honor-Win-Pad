"""Exercise the actual patched BSD queue with overflow and a real DE replay."""
import json,runpy,subprocess,tempfile
from pathlib import Path
root=Path(__file__).resolve().parents[2]
src=next(root.glob('upstream/out/hes/*/*/tree/.cache/xnu-work/bsd/dev/arm/systemcalls.c')).read_text()
start=src.index('struct hes_events {')
queue=src[start:src.index('extern void hes_early_line',start)]
main=r'''
int main(void) {
    char buf[96];
    assert(!hes_take(buf));
    hes_record("AKS stage=3");
    for(int i=0;i<1000;i++) hes_record("normal");
    hes_record("ABORT 11 applekeystored");
    hes_record("EXIT 11 applekeystored");
    hes_record("OD 73 open err=0 Configurations/Search.plist");
    assert(hes_drops==744);
    assert(hes_take(buf)==0x30000001 && !strcmp(buf,"ABORT 11 applekeystored"));
    assert(hes_take(buf)==0x20000001 && !strcmp(buf,"AKS stage=3"));
    assert(hes_take(buf)==0x20000002 && !strcmp(buf,"EXIT 11 applekeystored"));
    assert(hes_take(buf)==0x20000003 && !strcmp(buf,"OD 73 open err=0 Configurations/Search.plist"));
    for(int i=0;i<256;i++) assert(hes_take(buf)==745+i && !strcmp(buf,"normal"));
    assert(!hes_take(buf));
    hes_gate=1; hes_record("collision"); assert(!hes_take(buf)); hes_gate=0;
    assert(hes_drops==745);
    hes_record("OD DB 118 authd db open err=13");
    for(int i=0;i<1000;i++) hes_record("EXEC 72 xpcproxy");
    hes_record("EXIT 105 WindowServer");
    assert(hes_take(buf)==0x30000002 && !strncmp(buf,"OD DB ",6));
    assert(hes_take(buf)==0x30000003 && !strcmp(buf,"EXIT 105 WindowServer"));
    assert(hes_take(buf)==0x200002ec && !strcmp(buf,"EXEC 72 xpcproxy"));
    for(int i=0;i<68;i++)
        hes_record(i<40?"OD DB 115 securityd_system keychain stat64 err=0":
                        "OD DB 115 securityd_system keychain stat64 err=2");
    hes_record("MARK THP FRAME");
    hes_record("OD DB 115 authd db open err=20");
    hes_record("OD DB 115 unknown");
    hes_record("MARK RAM4K n=16384");
    assert(hes_take(buf)==0x30000004 && !strcmp(buf,"MARK THP FRAME"));
    assert(hes_take(buf)==0x30000005 && strstr(buf,"err=20"));
    assert(hes_take(buf)==0x30000006 && strstr(buf,"unknown"));
    assert(hes_take(buf)==0x30000007 && strstr(buf,"RAM4K"));
    int ordinary=0;
    while(hes_take(buf))if(!strncmp(buf,"OD DB ",6))ordinary++;
    assert(ordinary==68);
    return 0;
}
'''
with tempfile.TemporaryDirectory() as tmp:
    exe=Path(tmp)/'test'
    subprocess.run(['xcrun','clang','-fsanitize=address,undefined','-x','c','-','-o',exe],
        input='#include <assert.h>\n#include <stdbool.h>\n#include <string.h>\n'+queue+main,text=True,check=True)
    subprocess.run([exe],check=True)
print('Compiled queue overflow, priority order, contention and drain passed')
de=root/'private/boot-log.SwzVBv/raw.jsonl'
if de.exists():
    summarize=runpy.run_path(str(root/'hes/scripts/boot-events.py'))['summarize']
    with de.open() as f:
        out=list(summarize(f))
    panic=[s for s in out if ' PANIC ' in s]
    assert len(panic)==1 and 'applekeystored[11]' in panic[0] and '[missing' not in panic[0]
    records=[s for s in out if ' #' in s]
    print('DE panic complete; received records',len(records),'FeatureFlags ENOENT filtered',sum('err=2 ' in s and 'FeatureFlags/' in s for s in records))
