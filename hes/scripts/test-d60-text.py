from pathlib import Path
import subprocess,sys,tempfile
s=(Path(sys.argv[1]) if len(sys.argv)>1 else next(Path('upstream/out/hes').glob('*/*/tree/.cache/xnu-work/osfmk/arm/arm_init.c'))).read_text()
fn=s[s.index('void hes_early_line('):s.index('void arm_static_if_init(')]
fn=fn.replace('0xfc800000UL','(uintptr_t)fb')
if 'hes_pet_pmic(void)' in fn:
    fn = fn[:fn.index('static volatile uint32_t *\nhes_map_reg')] + fn[fn.index('static void\nhes_watchdog_sample'):]
if 'static uint64_t hes_sheng_smc2(' in fn:
    start = fn.index('static uint64_t hes_sheng_smc2(')
    end = fn.index('static void\nhes_watchdog_sample', start)
    if 'hes_service_inherited_timer' in fn:
        end = fn.index('static unsigned hes_pings', start)
    fn = fn[:start] + '''
static unsigned mock_fail, mock_pings;
static uint64_t hes_sheng_smc2(uint64_t fid, uint64_t a, uint64_t b, uint64_t *since) {
    if (fid == 0x86000007u) {
        assert(!since && !a && !b);
        mock_pings++;
        return 0;
    }
    if (mock_fail) return 1;
    assert(fid == 0x86000006u && !a && !b);
    *since = mock_pings ? 0 : 42;
    return 0;
}
''' + fn[end:]
    fn = fn.replace('__asm__ volatile("isb; mrs %0, cntvct_el0; mrs %1, cntfrq_el0" : "=r"(ticks), "=r"(freq));', 'ticks = 120; freq = 10;')
code='''
#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint32_t fb[2304][1440];
unsigned hes_gui_events, hes_message_ready;
char hes_first_message[391];
'''+fn+'''
#include <string.h>
int main(void){
 hes_trace_base=(uintptr_t)fb+0xc00000UL;
 hes_trace_active=1;
 hes_early_line(0,"D10 23 TTBR1 SET");
 assert(fb[2190][96]==0xff60ffffU);
 hes_trace_end();
 hes_trace_base=0;
 hes_early_line(0,"hidden");
 assert(hes_seq==1);
 hes_trace_base=(uintptr_t)fb+0xa00000UL;
 hes_user_row(0,"EARLY");
 hes_trace_active=2;
 for(unsigned slot=0;slot<4;slot++)hes_user_row(slot,"PID1");
 hes_user_row(4,"OUT OF RANGE");
 hes_console_bytes("ABC",3);
 hes_console_bytes("DEF\\n",4);
 assert(!strcmp(hes_output[2],"ABCDEF"));
 char longline[256];
 memset(longline,'X',sizeof(longline));
 hes_console_bytes(longline,sizeof(longline));
 assert(hes_col==22 && strlen(hes_output[2])==78);
 hes_abort_report(6,1,NULL,0,NULL,0);
 hes_abort_report(6,1,longline,sizeof(longline),"libA\\0libB",9);
 assert(!strcmp(hes_history[2],"0002 libA libB"));
 hes_spawn_row(0,"SPAWN 0 /USR/LIBEXEC/RC.TEMPORARYDATAVOLUME");
 hes_spawn_row(4,"FIRST SPAWN ERR 0");
 hes_spawn_row(5,"PID2 EXIT 0 SIG 0");
 hes_spawn_row(6,"GUARD ERR 2 /PATH");
 hes_spawn_row(7,"JOB OPEN 0");
 static uint32_t first[92][1440];
 assert(fb[2044][96]==0xffffff60U);
 memcpy(first,fb[2044],sizeof(first));
 hes_spawn_row(0,"SPAWN 0 /BIN/ECHO");
 hes_spawn_row(1,"TARGET 0 /BIN/ECHO");
 hes_spawn_row(2,"DYLD 0 /USR/LIB/DYLD");
 hes_spawn_row(3,"MACH LOAD 0");
 static uint32_t pinned[92][1440];
 memcpy(pinned,fb[1948],sizeof(pinned));
 assert(fb[1948][100]==0xffffff60U);
 hes_seq=1;
 hes_user_row(2,"NO CLOBBER");
 static uint32_t saved[92][1440];
 memcpy(saved,fb[1840],sizeof(saved));
 for(int i=0;i<18;i++)hes_early_line(0,"LATER STAGE");
 hes_early_line(0,"ROOT");
 assert(!strcmp(hes_history[0],"0020 ROOT"));
 assert(!strcmp(hes_history[1],"0011 LATER STAGE"));
 for(int x=96+16*9;x<1344;x++)for(int y=2164;y<2184;y++)assert(fb[y][x]==0xff101020U);
 assert(!memcmp(first,fb[2044],sizeof(first)));
 hes_spawn_row(8,"D60 ECHO PID 4 STDOUT BYTES 13 ERR 0");
 hes_spawn_row(9,"D60 echo PID 4 EXIT 0 SIG 0 RAW 0");
 hes_spawn_row(10,"D60 xpcproxy PID 3 EXIT 1 SIG 0 RAW 100");
 static uint32_t probe[68][1440];
 memcpy(probe,fb[2044],sizeof(probe));
 for(unsigned j=4;j<7;j++)hes_spawn_row(j,"OVERWRITE");
 hes_spawn_row(0,"SPAWN 0 /BIN/ECHO");
 assert(!memcmp(probe,fb[2044],sizeof(probe)) && !hes_busy);
 memcpy(fb[1948],pinned,sizeof(pinned));
 hes_fault_rows("fault", 0x1234, 0x5678, 0x9abc, 0xdef0, 1);
 static uint32_t fault[68][1440];
 memcpy(fault, fb[2044], sizeof(fault));
 hes_fault_rows("nested",0,0,0,0,0);
 hes_early_line(1,"fault");
 assert(!memcmp(fault, fb[2044], sizeof(fault)));
 assert(fb[2068][96]==0xff90ff90U && fb[2092][96]==0xff90ff90U);
 hes_user_row(2,"AFTER PANIC");
 hes_console_bytes("AFTER PANIC",11);
 assert(!memcmp(saved,fb[1840],sizeof(saved)));
 hes_registers("PC ESR FAR",1,2,3);
 static uint32_t snapshot[20][1440];
 memcpy(snapshot,fb[2234],sizeof(snapshot));
 hes_registers("CALLER REASON FLAGS",4,5,6);
 assert(!memcmp(snapshot,fb[2234],sizeof(snapshot)));
 hes_early_line(0,"must not overwrite");
 assert(hes_seq==20);
 for(int y=0;y<2304;y++)for(int x=0;x<1440;x++){
  int visible=((y>=1840&&y<1932&&(y-1840)%24<20)||(y>=1948&&y<2184&&(y-1948)%24<20)||(y>=2190&&y<2254&&(y-2190)%22<20))&&x>=96&&x<1344;
  assert((fb[y][x]!=0)==visible);
 }
 hes_panic_rows("FIRST PANIC");
 assert(!memcmp(pinned,fb[1948],sizeof(pinned)));
 assert(fb[1840][96]==0xffff9040U);
 char panic[391];
 memset(panic,'F',390);
 panic[390]=0;
 hes_panic_rows(panic);
 for(int i=0;i<4;i++) assert(fb[1840+i*24][96]==0xffff9040U);
 assert(!memcmp(pinned,fb[1948],sizeof(pinned)));
 assert(fb[1936][96]==0);
 hes_spawn_visible=0;
 hes_panic_rows("FIRST PANIC");
 assert(fb[1948][96]==0xffff9040U);
 hes_reset_status("D49 FASTBOOT IN 10 S");
 assert(fb[2260][96]==0xff60ffffU);
 assert(fb[2280][96]==0 && fb[2259][96]==0 && fb[2279][1344]==0);
 puts("history, freeze, register retention, bounds OK");
}
'''
if 'D99 %s PMIC' in fn:
    code=code.replace('int main(void){','''int main(void){
 char sample[79];
 hes_pings=7; hes_result=0;
 hes_watchdog_sample(sample, sizeof(sample), "D87 SEC 70");
 assert(!strcmp(sample,"D99 SEC 70 PMIC 7 RC 00000000"));
''')
elif 'static unsigned hes_queries;' in fn:
    code = code.replace('static unsigned mock_fail, mock_pings;', 'static unsigned mock_fail, mock_pings, mock_active;')
    code = code.replace('*since = mock_pings ? 0 : 42;', 'since[0] = mock_active; since[1] = 123;')
    code = code.replace('int main(void){', 'int main(void){' + '''
 char sample[79];
 mock_fail = 1;
 assert(!hes_service_inherited_timer() && !mock_pings);
 mock_fail = 0;
 for (unsigned i=0; i<5; ++i) assert(hes_service_inherited_timer());
 assert(!mock_pings && hes_queries==5 && hes_x2_log[0][0]==123);
 hes_trace_base=(uintptr_t)fb+0xa00000UL;
 hes_trace_active=2;
 hes_watchdog_sample(sample, sizeof(sample), "D87 SEC 5");
 assert(!strcmp(sample, "D87 SEC 5 X1 0000000000000000 PING 0 RC 00000000"));
 mock_active = 1;
 assert(hes_service_inherited_timer() && mock_pings==1 && hes_pings==1);
''')
elif 'hes_samples[2][3]' in fn:
    code = code.replace('int main(void){', 'int main(void){' + '''
 char sample[79];
 mock_fail = 1;
 assert(!hes_service_inherited_timer() && !mock_pings);
 mock_fail = 0;
 assert(hes_service_inherited_timer() && mock_pings == 1);
 assert(hes_samples[0][0] == 42 && hes_samples[1][0] == 0);
 hes_trace_base=(uintptr_t)fb+0xa00000UL;
 hes_trace_active=2;
 hes_watchdog_sample(sample, sizeof(sample), "D84 SEC 5 N 1");
 assert(!strcmp(sample, "D84 SEC 5 N 1 PING 1 RC 00000000"));
''')
    if 'hes_x2_log' in fn:
        code = code.replace('*since = mock_pings', 'since[1] = mock_pings + 100; *since = mock_pings')
        code = code.replace(' hes_trace_base=(uintptr_t)fb+0xc00000UL;', '''
 for (unsigned i=1; i<6; ++i) assert(hes_service_inherited_timer());
 for (unsigned i=2; i<6; ++i) {
     assert(hes_x2_log[i%4][0] == i+100);
     assert(hes_x2_log[i%4][1] == i+101);
 }
 hes_watchdog_sample(sample, sizeof(sample), "D85 SEC 50");
 assert(!strcmp(sample, "D85 SEC 50 PING 6 RC 00000000"));
 hes_trace_base=(uintptr_t)fb+0xc00000UL;''', 1)
elif 'hes_service_inherited_timer' in fn:
    code = code.replace('int main(void){', 'int main(void){' + '''
 char sample[79];
 mock_fail = 1;
 assert(!hes_service_inherited_timer() && !mock_pings);
 mock_fail = 0;
 assert(hes_service_inherited_timer() && mock_pings == 1);
 hes_trace_base=(uintptr_t)fb+0xa00000UL;
 hes_trace_active=2;
 hes_watchdog_sample(sample, sizeof(sample), "D83 SEC 5 N 1");
 assert(!strcmp(sample, "D83 SEC 5 N 1 PING 1 RC 00000000 PRE 42 POST 0"));
''')
elif 'hes_watchdog_sample' in fn:
    code = code.replace('int main(void){', 'int main(void){' + """
 char sample[79];
 hes_watchdog_sample(sample, sizeof(sample), "D82 SEC 5 N 1");
 assert(!strcmp(sample, "D82 SEC 5 N 1 CNT 12 RC 00000000 X2 000000000000002A"));
""")
if 'hes_late_panic_hold(void)' in fn:
    import re
    at=code.index('void hes_late_panic_hold(void)')
    hold,count=re.subn(r'__asm__ volatile\(.*?\);',lambda m:
        'freq = mock_hz;' if 'cntfrq' in m[0] else 'start = 0;' if 'start' in m[0]
        else 'now = ++mock_ticks; if (mock_ticks == ack_at) hes_panic_sent = 1;',
        code[at:], flags=re.S)
    assert count==3
    code=code[:at]+'static unsigned mock_ticks, mock_hz, ack_at;\n'+hold
    code=code.replace(' puts("history,', '''
 hes_gui_events=1u<<10;
 hes_frozen=0;
 hes_draw(840,"HIDDEN",0xffffffffU);
 assert(!fb[840][96]);
 hes_frozen=1;
 memset(hes_first_message,'F',390);
 hes_message_ready=1;
 mock_hz=1;
 hes_late_panic_hold();
 assert(!mock_ticks);
 hes_gui_events|=1;
 hes_message_ready=0;
 hes_late_panic_hold();
 assert(!mock_ticks);
 hes_message_ready=1;
 mock_hz=0;
 hes_late_panic_hold();
 assert(!mock_ticks);
 mock_hz=1;
 hes_late_panic_hold();
 assert(mock_ticks==30 && fb[1948][96]==0xffff9040U);
 hes_draw(840,"BAD",0xffffffffU);
 hes_draw(2285,"BAD",0xffffffffU);
 assert(!fb[840][96] && !fb[2285][96]);
 for(unsigned i=0;i<5;i++)assert(fb[1972+i*24][96]==0xffff9040U);
 mock_ticks=0;
 ack_at=3;
 hes_late_panic_hold();
 assert(mock_ticks==3);
 hes_late_panic_hold();
 assert(mock_ticks==3);
 puts("late panic timeout, display handoff and USB completion OK");
 puts("history,''')
if 'uintptr_t hes_panic_bgra;' in fn:
    clean='__asm__ volatile("dc cvac, %0" :: "r"(mirror) : "memory");'
    assert code.count(clean)==1
    code=code.replace(clean, 'assert(!((uintptr_t)mirror & 63)); cleaned++;')
    code=code.replace('static uint32_t fb[2304][1440];','''
static uint32_t fb[2304][1440];
static _Alignas(4096) uint32_t display[2304][1440];
static unsigned cleaned;
''')
    code=code.replace(' hes_gui_events=1u<<10;', '''
 hes_panic_bgra=(uintptr_t)display+4;
 hes_draw(1972,"MISALIGNED",0xffffffffU);
 assert(!cleaned && !display[1972][97]);
 hes_panic_bgra=(uintptr_t)display;
 hes_frozen=0;
 hes_draw(1972,"ROUTINE",0xffffffffU);
 assert(!cleaned && !display[1972][96]);
 hes_gui_events=1u<<10;''')
    code=code.replace(' assert(mock_ticks==30 &&', '''
 assert(cleaned==30*6*20*78);
 for(unsigned y=0;y<2304;y++)for(unsigned x=0;x<1440;x++) {
   int pixel=y>=1948 && y<2088 && (y-1948)%24<20 && x>=96 && x<1344;
   assert(display[y][x]==(pixel ? fb[y][x] : 0));
 }
 hes_panic_bgra=0;
 hes_draw(2116,"DIRECT",0xffffffffU);
 assert(cleaned==30*6*20*78);
 puts("Panic scanout BGRA pixels, cache lines, isolation and bounds OK");
 assert(mock_ticks==30 &&''')
with tempfile.TemporaryDirectory() as d:
 subprocess.run(['clang','-x','c','-Wall','-Werror','-o',d+'/check','-'],input=code,text=True,check=True)
 subprocess.run([d+'/check'],check=True)

# Exercise the actual label updates with one synthetic tick per second.
start = s.index('char label[] = "D49 FASTBOOT')
timer = s[start:s.index('if (!hes_restart_reason)', start)]
import re
timer, count = re.subn(r'__asm__ volatile\(.*?\);', lambda m:
    'freq = 1;' if 'cntfrq' in m[0] else 'start = 0;' if 'dsb' in m[0] else 'now++;',
    timer, flags=re.S)
assert count == 3
check = '''
#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned now;
static void hes_reset_status(const char *label) {
    char expected[40];
    snprintf(expected, sizeof expected, "D49 FASTBOOT IN %02u S", 10-now);
    assert(now < 10 && !strcmp(label, expected));
    puts(label);
}
static void countdown(void) {
    uint64_t freq, start;
''' + timer + '''
}
int main(void) { countdown(); assert(now == 10); }
'''
with tempfile.TemporaryDirectory() as d:
    subprocess.run(['clang','-x','c','-Wall','-Werror','-o',d+'/timer','-'],input=check,text=True,check=True)
    output = subprocess.check_output([d+'/timer'],text=True,timeout=3)
    assert output.splitlines() == [f'D49 FASTBOOT IN {i:02} S' for i in range(10,0,-1)]
    print('D49 countdown labels 10 through 01 OK')
