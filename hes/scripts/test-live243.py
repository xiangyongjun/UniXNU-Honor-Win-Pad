"""Run the C4 observer on mocked service states and decode its displayed values."""
import subprocess
import tempfile
from pathlib import Path
from live243 import decode_live

src=Path("hes/usb/HesXdci.cpp").read_text()
body=src[src.index('static unsigned history232;'):src.index('#endif\nextern "C" unsigned hes_attach_xdci')]
case=r'''
#include <cassert>
#include <cstdio>
#include <cstdint>
#define HES_PHASE243
#define HES_CONFIG234
#define HES_USABLE238
#define OSDynamicCast(T,v) (v)
struct IOService{
    bool match;
    bool isEqualTo(const char*){return match;}
    bool metaCast(const char*){return true;}
    IOService* getProperty(const char*){return this;}
};
uint32_t regs[457];
unsigned elapsed,clients233,seen,marks;
void hes_checkpoint243(unsigned n){
    assert((n>=0x15 && n<=0x1e) || (n==0x24 && elapsed==100));
    marks|=1u<<(n-0x15);
}
unsigned state231(IOService*){return 3;}
void scan233(IOService *child,unsigned i){
    clients233|=((child->match?46u:32u)<<(6*i));
}
void hes_live243(unsigned i,unsigned v){
    assert(i<6 && !(seen&(1<<i)) && v<=65535);
    seen|=1<<i;
    printf("%c%04X ","PCSDEF"[i],v);
}
unsigned request238(IOService *child,unsigned state,unsigned tag,unsigned clients){
    assert(seen==2 && state==3 && elapsed==100);
    assert(tag==(child->match?0xd4u:0xd7u) && clients==(child->match?46u:32u));
    return child->match?2:0;
}
void IOSleep(unsigned ms){
    elapsed+=ms;
    if(elapsed==3000){regs[449]=1u<<31;regs[451]=0;regs[456]=3;}
}
void hes_phase243(unsigned){}
unsigned hes_irq243(){return 0x3831;}
uint64_t counter243(){return 0;}
struct Timer {unsigned ticket(){return 0;} void sample(unsigned,unsigned,uint64_t,unsigned){}} resetTime243;
''' + body + r'''
int main(){
    for(unsigned i=0;i<2;i++){
        elapsed=seen=clients233=marks=0;
        regs[72]=0x33313130;regs[449]=regs[456]=0;regs[451]=1<<22;
        IOService child{bool(i)};
        observe232(&child,i?regs:nullptr);
        assert(seen==2 && elapsed==3000);
        assert(marks==(0x83c0u|(i?2u:8u)));
        puts("");
    }
}
'''
with tempfile.TemporaryDirectory() as tmp:
    exe=tmp+'/observe'
    subprocess.run(['xcrun','clang++','-std=c++17','-fsanitize=address,undefined',
                    '-x','c++','-','-o',exe],input=case,text=True,check=True)
    missing,active=[decode_live(row.split()) for row in subprocess.check_output([exe],text=True).splitlines()]
assert missing['at_100ms']['configuration']=='other'
assert 'at_1s' not in active and 'irq_at_3s' not in active
# Preserve legacy CC and older sample decoding.
missing.update(decode_live(['D2003']))
active.update(decode_live(['DAE93','EAEFB','F3831']))
assert missing['at_1s']['usable_request']=='skipped' and 'halted' not in missing['at_1s']
assert active['at_100ms']['configuration']=='standardBringup'
assert active['at_100ms']['clients']['count_capped_3']==2
assert active['at_1s']['halted'] and active['at_1s']['usable_request']=='returned_success'
assert active['at_3s']['ep0_mask']==3 and active['at_3s']['run_stop']
assert active['irq_at_3s']==['requested','registered','enabled','snapshot_valid','event_size_register','ep0_register']
assert decode_live(['P35C2'])['publication']['before']['original']=='standardBringup'
assert decode_live(['S0BFF'])['first_post_reset']['mismatch']==[]
assert decode_live(['S0001'])['first_post_reset']['status']=='guard'
for fields in ([],['F0000','F0001'],['D12'],['S0000'],['P0000'],['D0080','C8000'],['E0008']):
    try:
        decode_live(fields)
    except ValueError:
        continue
    raise AssertionError(fields)
print('C4 linked source observer replay and live field decoder passed')
failed=decode_live('S37 P30 B7 D0 K0'.split())
assert failed['status']['handoff']=='preflight_flags' and 'publication' not in failed
ok=decode_live('S37 P33 B3 DF K7 P35C2 S0FFF'.split())
assert ok['status']['native_start']=='returned_true'
assert ok['first_post_reset']['path']=='inherited_ss'
for line in ('S37 P30 B7 DF K7','S37 P30 B3 D4 K7','S37 P33 B3','S37 P34 B3 DF K7'):
    try:
        decode_live(line.split())
    except ValueError:
        continue
    raise AssertionError(line)
print('C5 early exits, incomplete status, and live fields passed')
photo=decode_live('S37 P30 B3 D0 K0 P35C2 C032E S0BFF'.split())
assert photo['status']['frame']=='before_publication'
assert photo['native_start_at_live_sample']=='returned_true'
assert photo['at_100ms']['clients']==dict(count_capped_3=2,active=True,matched=True,opened=False)
assert photo['first_post_reset']==dict(status='stable',path='hs_utmi',mismatch=[])
assert not {'at_1s','at_3s','irq_at_3s'}.intersection(photo)
assert 'native_start_at_live_sample' not in failed
print('C5 hardware preview and live fields passed')
for code in ('16','17','18'):
    r=decode_live(['S37','P30','B3','D0','K0','P35C2',code,'19','1A','1B','1C','1D','1E'])
    assert len(r['observed_phases'])==7 and r['observed_phases'][-1]=='before_register_check_1s'
assert decode_live(['15','19'])['observed_phases']==['make_usable_enter','first_power_enter']
for invalid in (['16','17'],['18','16'],['27'],['1A','1A']):
    try:
        decode_live(invalid)
    except ValueError:
        continue
    raise AssertionError(invalid)
print('C6 power and observer labels passed')
c6=decode_live('S37 P30 B3 D0 K0 P35C2 C032E S0BFF 15 16 19 1B'.split())
assert c6.pop('observed_phases')==['make_usable_enter','make_usable_success',
                                  'first_power_enter','sample_100ms_done']
assert c6==photo
print('C6 hardware sample preserves C5 fields without inferring a power return')

c7=decode_live('1F 20 21 22 23 24 25 26'.split())
assert c7['observed_phases']==['first_reset_timing_done','irq_register_enter',
    'irq_register_success','irq_unregister_owner_removed','irq_unregister_cleanup_done',
    'before_900ms_sleep','nonzero_power_did_change_enter','irq_readers_drained']
assert decode_live(['26'])==dict(observed_phases=['irq_readers_drained'])
print('C7 reset, IRQ, sleep and power completion markers passed')
c7_photo=decode_live('S37 P30 B3 D0 K0 P35C2 C032E S0BFF 15 16 19 1B 1F 20 21 22 23 24 26'.split())
assert c7_photo.pop('observed_phases')==[
    'make_usable_enter','make_usable_success','first_power_enter','sample_100ms_done',
    'first_reset_timing_done','irq_register_enter','irq_register_success',
    'irq_unregister_owner_removed','irq_unregister_cleanup_done',
    'before_900ms_sleep','irq_readers_drained']
assert c7_photo==photo
print('C7 hardware sample preserves C6 fields without inferring power completion or wake')
sample8=decode_live(['A042F','BE064'])
assert sample8['removal_context']==dict(stage='before_start_marker',registration_pm='nonzero_enter',
    removal_pm='nonzero_return_zero',irq_history=['enabled','entered','returned','disabled'])
assert sample8['removal_events']==dict(source=['loop_attached','loop_detached','unregister_in_detach'],
    first_level_capped_7=4,first_result='not_recorded',power_history=['registered_during_first','removed_during_first'])
assert decode_live(['A5220'])['removal_context']['stage']=='after_request_window'
assert decode_live(['B1800'])['removal_events']['source']==['free','unregister_in_free']
for bad in (['A0000'],['AAB00'],['A5BF0'],['B0000','B0000']):
    try: decode_live(bad)
    except ValueError: continue
    raise AssertionError(bad)
print('C8 first removal, phase zero, power history, detach and free passed')
c8_photo=decode_live('S37 P30 B3 D0 K0 P35C2 C032E S0BFF 15 16 19 1B 1F 20 21 22 23 24 26 A4220 BE064'.split())
assert c8_photo.pop('removal_context')==dict(stage='request_window',registration_pm='nonzero_enter',
    removal_pm='nonzero_enter',irq_history=[])
assert c8_photo.pop('removal_events')==sample8['removal_events']
assert c8_photo==decode_live('S37 P30 B3 D0 K0 P35C2 C032E S0BFF 15 16 19 1B 1F 20 21 22 23 24 26'.split())
print('C8 hardware sample shows detach during first power transition without IRQ enable history')
c9=decode_live('A4220 BE064 61234 75678 89027 9F5E7'.split())
assert c9['removal_call_delta']==0x12345678
assert c9['loop_removal_history']==['explicit_remove']
assert c9['irq_registration']['ep0_mask']==0 and c9['irq_registration']['interrupt_masked']
assert c9['irq_removal']['ep0_mask']==3 and c9['irq_removal']['ep0_command_status']==5
assert c9['irq_removal']['both_ep0_enabled'] and c9['irq_removal']['event_size_nonzero']
assert 'irq_registration' not in decode_live(['89027'])
assert 'irq_registration' not in decode_live(['89027','94000'])
assert 'irq_removal' not in decode_live(['89027','98000'])
assert 'removal_call_delta' not in decode_live(['61234'])
assert decode_live(['84000'])['loop_removal_history']==['chain_teardown']
for fields in (['60000','70001'],['70000','70001']):
    try:decode_live(fields)
    except ValueError:continue
    raise AssertionError(fields)
print('C9 caller, teardown, masked event ring, EP0 and partial fields passed')
photo9=decode_live('A4220 BE064 6FEF6 7F360 88420 9C420'.split())
assert photo9['removal_call_delta']==0xfef6f360
assert photo9['loop_removal_history']==['explicit_remove']
assert photo9['irq_registration']==photo9['irq_removal']
assert photo9['irq_registration']==dict(event_address_present=False,interrupt_masked=False,
    device_events_enabled=False,run_stop=False,soft_reset=False,halted=True,ep0_mask=0,
    ep0_command_status=4,event_size_nonzero=False,both_ep0_enabled=False)
print('C9 HES-W00 hardware capture: explicit removal and two matching halted snapshots passed')
ca=decode_live('A4220 BE064 DMA24689ACDF'.split())
assert ca['dma_observed']==['buffer_allocated','dma_command_no_explicit_mapper',
    'descriptor_associated','get_bytes_enter','segment_enter','segment_success',
    'readd_enter','readd_success','enable_enter']
assert decode_live(['DMA257','ERR702BD'])['dma_first_error']==dict(stage='descriptor_association_failed',low16='02BD')
assert decode_live(['ERRB0000'])['dma_first_error']==dict(stage='segment_failed',low16='0000')
for bad in (['DMA'],['DMA0'],['DMA22'],['DMA2','DMA4'],['ERR10000'],['ERR7000'],['ERR70000','ERRB0000']):
    try:decode_live(bad)
    except ValueError:continue
    raise AssertionError(bad)
print('CA DMA flags, error fragments and partial captures passed')
ca_photo=decode_live('DMA24689ACDF A4220 BE064 6FEF6 7F360 88820 9C820'.split())
assert ca_photo['dma_observed']==ca['dma_observed']
assert ca_photo['removal_call_delta']==photo9['removal_call_delta']
assert ca_photo['irq_registration']==ca_photo['irq_removal']==dict(photo9['irq_removal'],ep0_command_status=8)
assert not ca_photo['removal_context']['irq_history']
assert 'dma_first_error' not in ca_photo
print('CA hardware sample: re-add succeeded, enable entered, earlier snapshots halted')
cb=decode_live('DMA24689ACDF K30E7 IRQ1235789C'.split())
assert cb['irq_after_removal']==['register_enter','register_success','enable_enter','unmask_success',
    'dispatch_enter','handler_enter','handler_return','unmask_success_again']
assert cb['irq_reregistration']['event_size_nonzero'] and cb['irq_reregistration']['ep0_mask']==3
assert decode_live(['IRQ7'])=={'irq_after_removal':['dispatch_enter']}
assert decode_live(['IRQ46AB'])['irq_after_removal']==['owner_rejected','unmask_failed','mask_success','unregister_again']
for bad in (['IRQ'],['IRQ0'],['IRQD'],['IRQ22'],['IRQ2','IRQ3'],['K4000'],['K2000'],['K00C0']):
    try:decode_live(bad)
    except ValueError:continue
    raise AssertionError(bad)
print('CB IRQ path, independent dispatch, repeated enable and new snapshot passed')
cb_photo=decode_live('DMA24689ACDF A4220 BE064 6FEF6 7F360 88820 9C820 K30CF IRQ1235'.split())
assert cb_photo.pop('irq_after_removal')==['register_enter','register_success','enable_enter','unmask_success']
assert cb_photo.pop('irq_reregistration')==dict(event_address_present=True,interrupt_masked=True,
    device_events_enabled=True,run_stop=True,soft_reset=False,halted=False,ep0_mask=3,
    ep0_command_status=0,event_size_nonzero=True,both_ep0_enabled=True)
assert cb_photo==ca_photo
print('CB hardware capture: running, both EP0 directions, masked ring at re-registration, SPI unmask success')

cc=decode_live('0F003 10000 2B07B 30004 K30CF IRQ1235'.split())
assert cc['observer_110ms']['masked'] and cc['observer_110ms']['count_low16']==0
late=cc['observer_200ms']
assert not late['masked'] and late['link_raw']==15 and late['speed_raw']==3 and late['count_low16']==4
assert decode_live(['00001'])['observer_110ms']['unavailable']=='unmask_not_seen'
for bad in ('00000','0F080','00002 10000','0F003 61234'):
    try: decode_live(bad.split())
    except ValueError: continue
    raise AssertionError(bad)
print('CC delayed event ring samples and unavailable states passed')

cc_photo=decode_live('DMA24689ACDF P35C2 C032E S0BFF 15 16 19 1B 1F 20 21 22 23 24 26 A4220 BE064 K30CF IRQ1235'.split())
assert 'observer_110ms' not in cc_photo and 'observer_200ms' not in cc_photo
assert cc_photo['irq_reregistration']['interrupt_masked']
assert cc_photo['irq_after_removal'][-1]=='unmask_success'
assert cc_photo['dma_scope']=='xdci_event_handler'
assert decode_live(['ERRB02BD'])['dma_scope']=='xdci_event_handler'
assert 'dma_scope' not in decode_live(['IRQ1235'])

cd=decode_live('CD 4CD01 5CD01 62008 70006 IRQ1235'.split())['control_ep0']
assert cd['first_out_enter'] and cd['control_segment_enter'] and cd['at_least_eight_bytes']
assert cd['first_out_return'] and cd['command_after_return']['opcode']==6
assert not decode_live(['CD','62007'])['control_ep0']['at_least_eight_bytes']
assert decode_live(['CD','682BD'])['control_ep0']['segment_error_low15']==0x2bd
assert decode_live(['CD','64000'])['control_ep0']['unexpected_segment_count_or_pointer']
assert decode_live(['CD','7FFFF'])['control_ep0']=={'first_out_return':True}
for bad in ('CD 4CD02','CD 62008 62007','CD 60000','CD 10000'):
    try:decode_live(bad.split())
    except ValueError:continue
    raise AssertionError(bad)
print('CD EP0 fields, short segments, errors and unavailable reads passed')
cd_photo=decode_live('CD DMA24689ACDF P35C2 C032E S0BFF 15 16 19 1B 1F 20 21 22 23 24 26 A4220 BE064 4CD01 5CD01 63000 K30CF IRQ1235'.split())
assert cd_photo['control_ep0']['first_segment_bytes_capped_8191']==4096
assert 'first_out_return' not in cd_photo['control_ep0']

ce=decode_live('CE D8005 E0406 F0000 4CE01 5CE01 637FF 70006'.split())['control_ep0']
assert ce['start_transfer']['wait'] and ce['start_transfer']['nonzero_address']
assert ce['command_returned_success'] and ce['write_returned_low16']=='0406'
assert ce['trb_segment']==dict(nonzero_address=True,unaligned=False,bytes_capped_2047=2047)
assert decode_live(['CE','F82D6'])['control_ep0']['command_error_low15']==0x2d6
assert not decode_live(['CE','62010'])['control_ep0']['trb_segment']['nonzero_address']
for row in ['CE 4CD01','CE D0000','CE E0401','CE F0001','CE E0406 E0406']:
    try: decode_live(row.split())
    except ValueError: continue
    raise AssertionError(row)
print('CE command and TRB fields passed')
# CE photo. Do not turn an empty E, F or 7 label into a successful return.
capture=decode_live('CE DMA24689ACDF P35C2 C032E S0BFF 15 16 19 1B 1F 20 21 22 23 24 26 A4220 BE064 4CE01 5CE01 63020 D8005 K30CF IRQ1235'.split())['control_ep0']
assert capture['trb_segment']==dict(nonzero_address=True,unaligned=False,bytes_capped_2047=32)
assert capture['start_transfer']==dict(wait=True,ioc=False,nonzero_address=True,unaligned=False,param=False,extra=False)
assert set(capture)=={'first_out_enter','trb_address_enter','trb_segment','start_transfer'}
print('CE photo: 32-byte segment and command entry without write or return observations passed')
cf=decode_live('CF D8005 40000 5CF04 6CF05 7CF06 E0406 F0000'.split())['control_ep0']
assert not cf['pre_read']['active'] and cf['command_returned_success']
assert all(cf[f'param{i}_write_returned'] for i in range(3))
busy=decode_live('CF D8005 40406 F82D5'.split())['control_ep0']
assert busy['pre_read']['active'] and busy['command_error_low15']==0x2d5
assert 'pre_read' not in decode_live(['CF','D8005'])['control_ep0']
for row in ('CF 5CE01','CF 6CF04','CF 7CF05','CF 40000 40001'):
    try: decode_live(row.split())
    except ValueError: continue
    raise AssertionError(row)
print('CF empty fields, busy pre-read, parameter sequence and result passed')
cf_photo=decode_live('CF D8005 40002 5CF04 6CF05 7CF06'.split())['control_ep0']
assert cf_photo['pre_read']==dict(raw='0002',active=False,opcode=2,status=0)
assert all(cf_photo[f'param{i}_write_returned'] for i in range(3))
assert 'write_returned_low16' not in cf_photo and 'command_returned_success' not in cf_photo
print('CF photo: idle pre-read, parameter writes returned, command write and result unknown')
d0=decode_live('D0 D8005 40002 50406 E0406 6D006 70406 F82D6'.split())['control_ep0']
assert d0['first_poll_enter'] and d0['first_poll']['active'] and not d0['pre_read']['active']
assert d0['write_enter_low16']==d0['write_returned_low16']=='0406'
assert decode_live(['D0','50406'])['control_ep0']=={'write_enter_low16':'0406'}
for row in ('D0 5CF04','D0 6CF05','D0 70006 70406'):
    try: decode_live(row.split())
    except ValueError: continue
    raise AssertionError(row)
print('D0 command write entry, return and first poll passed')
d0_photo=decode_live('D0 D8005 40002 50406'.split())['control_ep0']
assert set(d0_photo)=={'pre_read','write_enter_low16','start_transfer'}
assert not d0_photo['pre_read']['active'] and d0_photo['write_enter_low16']=='0406'
print('D0 photo: idle pre-read and 0406 write entry only')
assert decode_live('D1 D8005 40002 50406'.split())['control_ep0']==d0_photo
d2=decode_live('D2 D8005 4D201 5D202'.split())['control_ep0']
assert d2['first_command_skipped_busy'] and d2['first_out_return'] and 'command_returned_success' not in d2
assert decode_live('D2 6D203 70002 E0406 F0000'.split())['control_ep0']['native_retry_enter']
for row in ['D2 50406','D2 4D201 4D201','D2 6D006']:
    try: decode_live(row.split())
    except ValueError: continue
    raise AssertionError(row)
print('D2 skip, outer return and native retry markers passed')
d3=decode_live('D3 4D201 5D202 SIDEP1E1S1A1B1C1F1'.split())
assert d3['side']['P']=='self' and d3['side']['F']=='fallback_claimed'
assert decode_live('D3 SIDEP2S2'.split())['side']=={'P':'other','S':'worker_create_failed'}
for row in ('D3 SIDEP1P2','D3 SIDEA2','D3 SIDEP','D3 SIDEP1 SIDEE1'):
    try:decode_live(row.split())
    except ValueError:continue
    raise AssertionError(row)
print('D3 power and fallback observations passed')

# HES-W00 D3 photo. Do not infer later wakeups from an earlier marker.
capture=decode_live(('D3 DMA24689ACDF P35C2 C032E S0BFF 15 16 19 1A 1B 1F 20 21 22 23 24 25 26 '
                     'A4220 BE064 4D201 5D202 D8005 K30CF IRQ1235 SIDEP1E1S1A1').split())
assert capture['side']=={'P':'self','E':'returned_zero','S':'worker_started','A':'awake_100ms'}
assert capture['control_ep0']['first_command_skipped_busy'] and capture['control_ep0']['first_out_return']
print('D3 hardware sample passed')
assert decode_live('D4 SIDES1A1B1'.split())['side']['B']=='awake_1s'
assert decode_live('D5 15 18 SIDES1A1B1'.split())['observed_phases']==['eligible_request_suppressed','make_usable_skipped']
assert decode_live('D4 15 16'.split())['observed_phases']==['make_usable_enter','make_usable_success']
for token in ('16','17'):
    try: decode_live(['D5',token])
    except ValueError: pass
    else: raise AssertionError(token)
print('D5 eligibility, suppression and incompatible markers passed')
d5_photo=decode_live('D5 P35C2 C032E 15 18 1B 1C 1D 1E 24 SIDES1A1B1C1'.split())
assert d5_photo['side']==dict(S='worker_started',A='awake_100ms',B='awake_1s',C='awake_5s')
assert 'awake_1s' in d5_photo['observed_phases']
assert d5_photo['at_100ms']['clients']['count_capped_3']==2
print('D5 hardware sample passed')
first=decode_live('D6 15 16 D8005 F0000 40002 E0406 70406 5D605 SIDEP1E1S1A1B1'.split())['control_ep0']
assert first['first_poll']['active'] and first['first_out_return'] and first['command_returned_success']
assert 'write_returned_low16' not in decode_live('D6 D8005 F82D5 40406'.split())['control_ep0']
for token in ('50406','6D006','5D202'):
    try: decode_live(['D6',token])
    except ValueError: pass
    else: raise AssertionError(token)
print('D6 deferred samples and incompatible markers passed')
d6_photo=decode_live(('D6 DMA24689ACDF P35C2 C032E S0BFF 15 16 19 1B 1F 20 21 22 23 24 26 '
                      'A4220 BE064 D8005 K30CF IRQ1235 SIDES1A1B1').split())
assert d6_photo['control_ep0']['start_transfer']['wait']
assert 'command_returned_success' not in d6_photo['control_ep0']
assert 'first_power_return' not in d6_photo['observed_phases']
print('D6 hardware sample passed')
for v in range(128):
    ctx=decode_live(['D7',f'6{0x8000|v:04X}'])['control_ep0']['before_command']
    assert ctx==dict(valid=True,susphy=bool(v&1),run=bool(v&2),halted=bool(v&4),
                     ep0_mask=(v>>3)&3,core_reset=bool(v&32),phy_reset=bool(v&64))
assert decode_live(['D7','60000'])['control_ep0']['before_command']=={'valid':False}
assert decode_live(['D7','BARSCCCG?'])['bars']['first_poll']=='gold'
for row in ('D7 6D006','D7 68080','D7 BARSCGGGG','D7 BARSCC','D6 68000'):
    try: decode_live(row.split())
    except ValueError: pass
    else: raise AssertionError(row)
print('D7 controller snapshot and partial progress bars passed')
d7_photo=decode_live(('D7 DMA24689ACDF P35C2 C032E S0BFF 15 16 19 1B 1F 20 21 22 23 24 26 '
                      'A4220 BE064 D8005 6801A K30CF IRQ1235 SIDES1A1B1 BARSCCC??').split())
ctx=d7_photo['control_ep0']
assert ctx['before_command']==dict(valid=True,susphy=False,run=True,halted=False,ep0_mask=3,
                                    core_reset=False,phy_reset=False)
assert ctx['start_transfer']['wait'] and not ctx['start_transfer']['ioc']
assert d7_photo['bars']['write_return']=='cyan' and d7_photo['bars']['first_poll']=='not_seen'
assert 'command_returned_success' not in ctx
print('D7 hardware sample passed')
d8=decode_live('D8 6801A D8007 E0506 F0000 5D605 BARSCCCGC'.split())
assert d8['control_ep0']['start_transfer']['ioc'] and d8['control_ep0']['start_transfer']['wait']
assert d8['control_ep0']['write_returned_low16']=='0506' and d8['bars']['inactive_poll']=='cyan'
print('D8 running command and completion samples passed')
d8_hw=decode_live('D8 6801A D8007 F82C2 5D605 SIDEP1E1S1A1B1 BARS?????'.split())
ctx=d8_hw['control_ep0']
assert ctx['command_error_low15']==0x2c2 and ctx['first_out_return']
assert 'write_returned_low16' not in ctx
assert not decode_live('D9 6801A D8005'.split())['control_ep0']['start_transfer']['ioc']
print('D8 argument rejection sample and D9 native flags passed')
bars=decode_live('D9 BARSCCC??'.split())['bars']
assert bars['poll_return']=='cyan' and 'write_return' not in bars
assert bars['first_poll']=='not_seen'
print('D9 deferred stripe after first poll read verified')
d9_hw=decode_live(('D9 DMA24689ACDF P35C2 C032E S0BFF 15 16 19 1B 1F 20 21 22 23 24 26 '
                   'A4220 BE064 D8005 6801A K30CF IRQ1235 SIDES1A1B1 BARSCCC??').split())
assert d9_hw['bars']['poll_return']=='cyan' and d9_hw['bars']['first_poll']=='not_seen'
assert d9_hw['control_ep0']==d7_photo['control_ep0']
assert 'command_returned_success' not in d9_hw['control_ep0']
print('D9 hardware sample: poll returned, busy bit unknown')
from read154 import decode_live_db
db_hw=decode_live_db(b'HES2DB-000035C20000000000000000000000000000000000000000000100000000207F05400000DB000000-23F091D1')
assert db_hw['fields']==['DB','P35C2','01','02','03','04','05','06','07','0E','SIDES1A1B1','BARS????']
assert db_hw['decoded']['bars']['first_poll']=='not_seen'
print('DB hardware QR snapshot before progress stripes passed')
for resource in range(128):
    sample=decode_live(['DD','F0000',f'5{0xd680|resource:04X}'])['control_ep0']
    assert sample['first_out_return'] and sample['post_success_resource_sample']==resource
assert 'post_success_resource_sample' not in decode_live(['DD','5D605'])['control_ep0']
print('DD all 128 resource values distinct from absent sample')
dd_hw=decode_live_db(b'HES2DD-000035C20000000000000000000000000000000000000000000100000000207F05400000DD000000-F09F6252')
assert dd_hw['fields']==['DD','P35C2','01','02','03','04','05','06','07','0E','SIDES1A1B1','BARS????']
assert 'control_ep0' not in dd_hw['decoded']
dd_visible=decode_live('DD D8005 6801A BARS????'.split())
assert 'command_returned_success' not in dd_visible['control_ep0']
assert 'post_success_resource_sample' not in dd_visible['control_ep0']
print('DD hardware snapshot and absent result stay unknown')
