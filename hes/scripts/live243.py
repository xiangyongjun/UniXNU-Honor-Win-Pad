"""Decode D243 C4–D3 fields. Put the five short status codes first when present."""
import argparse
import json
import re
from read154 import config_sample243, stock_sample243


def service(x):
    return dict(registered=bool(x&1), matched=bool(x&2), inactive=bool(x&4))


def clients(x):
    if not x&32:
        if x:
            raise ValueError("client data without a valid iterator")
        return None
    return dict(count_capped_3=x&3, active=bool(x&4), matched=bool(x&8), opened=bool(x&16))


PHASES=('make_usable_enter','make_usable_success','make_usable_error','make_usable_skipped',
        'first_power_enter','first_power_return','sample_100ms_done','awake_1s',
        'client_scan_1s_done','before_register_check_1s',
        'first_reset_timing_done','irq_register_enter','irq_register_success',
        'irq_unregister_owner_removed','irq_unregister_cleanup_done',
        'before_900ms_sleep','nonzero_power_did_change_enter','irq_readers_drained')


DMA_STEPS=('buffer_allocation_failed','buffer_allocated','dma_command_failed',
           'dma_command_no_explicit_mapper','dma_command_explicit_mapper',
           'descriptor_associated','descriptor_association_failed','get_bytes_enter',
           'segment_enter','segment_success','segment_failed','readd_enter',
           'readd_success','readd_failed','enable_enter')


IRQ_STEPS=('register_enter','register_success','enable_enter','owner_rejected',
           'unmask_success','unmask_failed','dispatch_enter','handler_enter',
           'handler_return','mask_success','unregister_again','unmask_success_again')


def irq_snapshot(v):
    return dict(event_address_present=bool(v&1),interrupt_masked=bool(v&2),
        device_events_enabled=bool(v&4),run_stop=bool(v&8),soft_reset=bool(v&16),
        halted=bool(v&32),ep0_mask=(v>>6)&3,ep0_command_status=(v>>8)&15,
        event_size_nonzero=bool(v&4096),both_ep0_enabled=bool(v&8192))


def decode_live(fields):
    result={}
    seen=set()
    extra={}
    ring={}
    cd=bool(fields and fields[0]=='CD')
    ce=bool(fields and fields[0]=="CE")
    cf=bool(fields and fields[0]=='CF')
    dd=bool(fields and fields[0] in ("DD","DE"))
    paired=bool(fields and fields[0] in ("DA","DB","DC","DD","DE"))
    d9=bool(fields and fields[0]=="D9")
    d7=paired or bool(fields and fields[0] in ('D7','D8','D9'))
    d6=d7 or bool(fields and fields[0]=='D6')
    d0=d6 or bool(fields and fields[0] in ('D0','D1'))
    d5=bool(fields and fields[0]=='D5')
    d3=d5 or bool(fields and fields[0] in ('D3','D4'))
    d2=d3 or bool(fields and fields[0]=='D2')
    if cd or ce or cf or d0 or d2:
        fields=fields[1:]
    if fields and re.fullmatch('S[0-9A-F]{2}',fields[0]):
        match=re.fullmatch(r'S([0-9A-F]{2}) P(00|3[0-3]) B([012367]) D([0-9A-F]) K([0137])',
                           ' '.join(fields[:5]))
        if not match:
            raise ValueError('expected Sxx Pxx Bx Dx Kx')
        state,pipe,handoff,nub,native=(int(v,16) for v in match.groups())
        if (nub and handoff!=3) or (native and nub!=15):
            raise ValueError('inconsistent C5 service state')
        result['status']=dict(probe_state=f'{state:02X}',
            pipe={0:'not_recorded',48:'pipe_stopped',49:'phy_flags',50:'mux_flags',
                  51:'clocks_running'}[pipe],
            handoff={0:'not_recorded',1:'preconditions_failed',2:'board_init_failed',
                     3:'ready',6:'cleanup_failed',7:'preflight_flags'}[handoff],
            provider_stage=nub,
            native_start={0:'not_recorded',1:'entered',3:'returned_false',7:'returned_true'}[native])
        fields=fields[5:]
    for token in fields:
        if d7 and token.startswith('BARS'):
            bars=token[4:]
            if paired:
                if 'bars' in result or not re.fullmatch('[CG?][C?][CG?][C?]',bars):
                    raise ValueError('expected four DA/DB/DC bar observations')
                result['bars']={name:{'C':'cyan','G':'gold','?':'not_seen'}[v] for name,v in zip(
                    ('pre_read','write_enter','first_poll','inactive_poll'),bars)}
                continue
            if 'bars' in result or not re.fullmatch('[CG?][C?][C?][CG?][C?]',bars):
                raise ValueError('expected five D7 bar observations')
            result['bars']={name:{'C':'cyan','G':'gold','?':'not_seen'}[v] for name,v in zip(
                ('pre_read','write_enter','poll_return' if d9 else 'write_return','first_poll','inactive_poll'),bars)}
            continue
        if (d3 or d6) and token.startswith('SIDE'):
            labels={'P1':'self','P2':'other','E1':'returned_zero','E2':'returned_nonzero',
                    'S1':'worker_started','S2':'worker_create_failed','A1':'awake_100ms',
                    'B1':'awake_1s','C1':'awake_5s','F1':'fallback_claimed'}
            marks=token[4:]
            if not marks or len(marks)%2 or 'side' in result:
                raise ValueError('invalid D3 side fields')
            result['side']={}
            for i in range(0,len(marks),2):
                code=marks[i:i+2]
                if code not in labels or code[0] in result['side']:
                    raise ValueError('invalid D3 side mark')
                result['side'][code[0]]=labels[code]
            continue
        if token.startswith('IRQ'):
            marks=token[3:]
            if ('irq_after_removal' in result or not re.fullmatch('[1-9A-C]+',marks)
                    or len(set(marks))!=len(marks)):
                raise ValueError('invalid IRQ marks')
            result['irq_after_removal']=[IRQ_STEPS[int(v,16)-1] for v in marks]
            continue
        if token.startswith('DMA'):
            marks=token[3:]
            if ('dma_observed' in result or not re.fullmatch('[1-9A-F]+',marks)
                    or len(set(marks))!=len(marks)):
                raise ValueError('invalid DMA marks')
            result['dma_scope']='xdci_event_handler'
            result['dma_observed']=[DMA_STEPS[int(v,16)-1] for v in marks]
            continue
        if token.startswith('ERR'):
            if 'dma_first_error' in result or not re.fullmatch('ERR[7B][0-9A-F]{4}',token):
                raise ValueError('invalid DMA error')
            result['dma_scope']='xdci_event_handler'
            result['dma_first_error']=dict(stage=DMA_STEPS[int(token[3],16)-1],low16=token[4:])
            continue
        if re.fullmatch('1[5-9A-F]|2[0-6]',token):
            if token in seen or (token in ('16','17','18') and seen.intersection(('16','17','18'))):
                raise ValueError(f"duplicate or conflicting checkpoint {token}")
            seen.add(token)
            if d5 and token in ('16','17'):
                raise ValueError('D5 cannot issue makeUsable')
            phase='eligible_request_suppressed' if d5 and token=='15' else PHASES[int(token,16)-0x15]
            result.setdefault('observed_phases',[]).append(phase)
            continue
        if (ce or cf or d0 or d2) and re.fullmatch('[DEF][0-9A-F]{4}',token):
            key=token[0]
            if key in seen:
                raise ValueError('duplicate CE command field')
            seen.add(key)
            x=int(token[1:],16)
            obs=result.setdefault('control_ep0',{})
            if key=='D':
                if x&0xffc0!=0x8000:
                    raise ValueError('invalid CE command arguments')
                obs['start_transfer']={k:bool(x&(1<<i)) for i,k in enumerate(
                    ('wait','ioc','nonzero_address','unaligned','param','extra'))}
            elif key=='E':
                if x&15!=6:
                    raise ValueError('invalid CE command write')
                obs['write_returned_low16']=token[1:]
            elif x==0 or x&0x8000:
                obs['command_returned_success']=x==0
                if x:
                    obs['command_error_low15']=x&0x7fff
            else:
                raise ValueError('invalid CE command result')
            continue
        if d2 and re.fullmatch('[4567][0-9A-F]{4}',token):
            key=token[0]
            if key in seen:
                raise ValueError('duplicate D2 field')
            seen.add(key)
            obs=result.setdefault('control_ep0',{})
            if key=='7':
                obs['retry_pre_read']=token[1:]
            elif token in ('4D201','5D202','6D203'):
                obs[{'4':'first_command_skipped_busy','5':'first_out_return','6':'native_retry_enter'}[key]]=True
            else:
                raise ValueError('invalid D2 field')
            continue
        if d0 and re.fullmatch('[4567][0-9A-F]{4}',token):
            key=token[0]
            if key in seen:
                raise ValueError('duplicate D0 field')
            seen.add(key)
            obs=result.setdefault('control_ep0',{})
            x=int(token[1:],16)
            if key in '47':
                obs['pre_read' if key=='4' else 'first_poll']=dict(
                    raw=token[1:],active=bool(x&1024),opcode=x&15,status=x>>12)
            elif d7 and key=='6':
                if x and x&0xff80!=0x8000:
                    raise ValueError('invalid D7 context')
                obs['before_command']=dict(valid=False) if not x else dict(valid=True,
                    susphy=bool(x&1),run=bool(x&2),halted=bool(x&4),ep0_mask=(x>>3)&3,
                    core_reset=bool(x&32),phy_reset=bool(x&64))
            elif dd and key=='5' and x&0xff80==0xd680:
                obs['first_out_return']=True
                obs['post_success_resource_sample']=x&127
            elif d6 and token=='5D605':
                obs['first_out_return']=True
            elif d6:
                raise ValueError('invalid D6 deferred sample')
            elif key=='5' and x&15==6:
                obs['write_enter_low16']=token[1:]
            elif key=='6' and x==0xd006:
                obs['first_poll_enter']=True
            else:
                raise ValueError('invalid D0 field')
            continue
        if cf and re.fullmatch('[4567][0-9A-F]{4}',token):
            key=token[0]
            if key in seen:
                raise ValueError('duplicate CF register field')
            seen.add(key)
            obs=result.setdefault('control_ep0',{})
            x=int(token[1:],16)
            if key=='4':
                obs['pre_read']=dict(raw=token[1:],active=bool(x&1024),opcode=x&15,status=x>>12)
            elif x==0xcf00+int(key)-1:
                obs['param'+str(7-int(key))+'_write_returned']=True
            else:
                raise ValueError('invalid CF register marker')
            continue
        if (cd or ce) and re.fullmatch('[0-9][0-9A-F]{4}',token):
            key=token[0]
            if key not in '4567' or key in seen:
                raise ValueError('invalid or duplicate control field')
            seen.add(key)
            x=int(token[1:],16)
            obs=result.setdefault('control_ep0',{})
            if key in '45':
                if x!=(0xce01 if ce else 0xcd01):
                    raise ValueError('wrong control entry tag')
                obs['first_out_enter' if key=='4' else ('trb_address_enter' if ce else 'control_segment_enter')]=True
            elif key=='6':
                if x&0x8000:
                    obs['segment_error_low15']=x&0x7fff
                elif x==0x4000:
                    obs['unexpected_segment_count_or_pointer']=True
                elif ce and x>>13==1:
                    obs['trb_segment']=dict(nonzero_address=bool(x&4096),unaligned=bool(x&2048),
                                            bytes_capped_2047=x&2047)
                elif x>>13==1:
                    obs['first_segment_bytes_capped_8191']=x&8191
                    obs['at_least_eight_bytes']=(x&8191)>=8
                else:
                    raise ValueError('invalid control segment result')
            else:
                obs['first_out_return']=True
                if x!=0xffff:
                    obs['command_after_return']=dict(raw=token[1:],opcode=x&15,
                        active=bool(x&1024),status=x>>12)
            continue
        if not re.fullmatch('[PCSDEFAB01236789K][0-9A-F]{4}', token) or token[0] in seen:
            raise ValueError(f"invalid or duplicate field {token}")
        key=token[0]
        seen.add(key)
        x=int(token[1:],16)
        if key=='K':
            if x&0xc000 or bool(x&8192)!=((x>>6)&3==3):
                raise ValueError('invalid IRQ re-registration snapshot')
            result['irq_reregistration']=irq_snapshot(x)
        elif key in '0123':
            ring[key]=x
        elif key in '6789':
            extra[key]=x
        elif key=='A':
            stages=('before_start_marker','map','publish','observe','request_window',
                    'after_request_window','after_1s_config','transport','power_sample','release')
            pm=('not_captured','zero_enter','nonzero_enter','zero_return_zero',
                'nonzero_return_zero','zero_return_nonzero','nonzero_return_nonzero',
                'zero_will','nonzero_will','zero_did','nonzero_did',None,None,None,None,'no_update')
            reg,unreg=(x>>4)&15,(x>>8)&15
            if x>>12>=len(stages) or not pm[reg] or not pm[unreg] or not unreg:
                raise ValueError('invalid IRQ removal phase or power code')
            result['removal_context']=dict(stage=stages[x>>12],registration_pm=pm[reg],
                removal_pm=pm[unreg],irq_history=[v for i,v in enumerate(
                    ('enabled','entered','returned','disabled')) if x&(1<<i)])
        elif key=='B':
            events=('free','unregister_in_free','loop_attached','loop_detached','unregister_in_detach')
            result['removal_events']=dict(source=[v for i,v in enumerate(events) if x&(2048<<i)],
                first_level_capped_7=x&7,
                first_result=('not_recorded','zero','positive','negative')[(x>>3)&3],
                power_history=[v for i,v in enumerate(('registered_during_first',
                  'removed_during_first','later_nonzero','later_zero','overlap',
                  'removal_before_registration')) if x&(32<<i)])
        elif key=='P':
            if x&0x8800:
                raise ValueError("invalid publication state")
            result['publication']=dict(before=config_sample243(x&0x7ff), after=service(x>>12))
        elif key=='C':
            if x&0xc8c0:
                raise ValueError("invalid 100 ms state")
            result['at_100ms']=dict(configuration=('standardBringup','missing_or_nonstring',
                    'provider_mismatch','other')[x>>12],clients=clients(x&63),**service(x>>8))
        elif key=='S':
            if x not in (1,2,3) and not 0x800<=x<=0xfff:
                raise ValueError("invalid post-reset sample")
            result['first_post_reset']=stock_sample243(x)
        elif key in 'DE':
            state=service(x)
            if x&128:
                state.update(run_stop=bool(x&8), halted=bool(x&16), ep0_mask=(x>>5)&3)
            elif x&0x78:
                raise ValueError("register data without a valid sample")
            state.update(clients=clients((x>>8)&63),usable_request=('skipped','already_nonzero',
                        'returned_success','returned_error')[x>>14])
            result['at_1s' if key=='D' else 'at_3s']=state
        else:
            flags=('requested','invalid','busy','route_failed','registered','enabled','entered',
                   'returned','disabled','unregistered','mask_failed','snapshot_valid',
                   'event_size_register','ep0_register','event_size_unregister','ep0_unregister')
            result['irq_at_3s']=[name for i,name in enumerate(flags) if x&(1<<i)]
    if ring:
        if extra:
            raise ValueError('mixed CC and C9-CB cells')
        failures=('','unmask_not_seen','no_owner','no_mapping','id_mismatch','invalid_read','owner_changed')
        for key,count_key,label in [('0','1','observer_110ms'),('2','3','observer_200ms')]:
            if key not in ring and count_key not in ring:
                continue
            sample=result[label]={}
            if key in ring:
                v=ring[key]
                if v&0x8000 and not v&0x80:
                    sample.update(masked=bool(v&0x4000),size_nonzero=bool(v&0x2000),
                                  run=bool(v&4096),halted=bool(v&2048),count_bit31=bool(v&1024),
                                  unexpected_count_bits=bool(v&512),reset=bool(v&256),
                                  link_raw=(v>>3)&15,speed_raw=v&7)
                elif 0<v<len(failures) and count_key not in ring:
                    sample['unavailable']=failures[v]
                else:
                    raise ValueError('invalid CC sample')
            if count_key in ring:
                sample['count_low16']=ring[count_key]
    if extra:
        result['c9_fields']=extra
        if '6' in extra and '7' in extra:
            delta=(extra['6']<<16)|extra['7']
            if delta&3:
                raise ValueError('unaligned caller')
            result['removal_call_delta']=delta
        if '8' in extra:
            result['loop_removal_history']=[name for i,name in enumerate(
                ('chain_teardown','explicit_remove')) if extra['8']&(0x4000<<i)]
        # The validity bits for BOTH snapshots are in field 9.
        if '9' in extra:
            for digit,mask,label in [('8',0x8000,'irq_registration'),('9',0x4000,'irq_removal')]:
                if digit not in extra or not extra['9']&mask:
                    continue
                v=extra[digit]
                result[label]=irq_snapshot(v)
    if not result:
        raise ValueError("no visible fields")
    # The short line updates on full-screen redraws. P and C are written
    # only after child->start() returned true, independently of that line.
    if ('publication' in result or 'at_100ms' in result) and 'status' in result:
        result['native_start_at_live_sample']='returned_true'
        if result['status']['provider_stage']==0:
            result['status']['frame']='before_publication'
    return result


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('fields',nargs='+',type=str.upper)
    try:
        print(json.dumps(decode_live(parser.parse_args().fields),indent=2))
    except ValueError as exc:
        parser.error(str(exc))
