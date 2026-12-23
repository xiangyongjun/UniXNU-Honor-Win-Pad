"""Reassemble watch190 JSONL per USB enumeration, including interrupted reads."""
import json,sys

def summarize(lines):
    events={}
    panic={}
    announced=set()
    last={}
    states={}
    for line in lines:
        try:
            row=json.loads(line)
        except ValueError:
            yield "INVALID JSON LINE"
            continue
        if "devices" in row:
            yield f"{row['seconds']}s USB {row['devices']}"
        entry=row.get("entry",0)
        if row.get("invalid") or row.get("rc"):
            yield f"{entry} READ {row.get('rc')} {row.get('invalid')} {row.get('error')}"
        for x in row.get("ep0",[]):
            seq=x['seq']
            if entry in last and last[entry]+1!=seq:
                yield f"{entry} GAP {last[entry]} -> {seq}"
            last[entry]=seq
            prefix=f"{entry} tick={x['tick']}"
            if 'event' in x:
                key=(entry,x['event'])
                parts=events.setdefault(key,{})
                parts[x['part']]=bytes.fromhex(x['chunk'])
                if len(parts)==4:
                    text=b''.join(parts[i] for i in range(4)).split(b'\0')[0].decode(errors='replace')
                    identity=key[1]
                    if identity >> 28 == 3:
                        label=f"critical-{identity & 0x0fffffff}"
                    else:
                        label=f"priority-{identity & 0x1fffffff}" if identity & 0x20000000 else str(identity)
                    yield f"{prefix} #{label} {text}"
                    del events[key]
            elif 'message' in x:
                parts=panic.setdefault(entry,{})
                parts[x['part']]=x['message']
                if len(parts)==17 and entry not in announced:
                    yield f"{entry} PANIC "+''.join(parts[i] for i in range(17))
                    announced.add(entry)
            elif 'persona_set' in x:
                fields=('persona_set','persona_read','reads','execs','abort6','nil_assert','dropped')
                yield f"{prefix} PERSONA "+' '.join(f'{k}={x[k]}' for k in fields)
            elif 'secondary_started' in x:
                key=('desktop',entry)
                state={k:v for k,v in x.items() if k not in ('seq','tick')}
                if states.get(key)!=state:
                    # E4 and DA bit 14 are sourced from the app scheduler hook.
                    # Preserve the legacy wire fields when replaying old traces.
                    yield f"{prefix} DESKTOP {state} (gpu_submissions excludes WindowServer)"
                    states[key]=state
            elif 'wfe_windows' in x:
                fields=('wfe_windows', 'cq_short', 'cq_deadline', 'cq_backoff', 'cq_irq_sleep', 'cq_missed', 'wfe_us')
                yield f"{prefix} UFS LATENCY "+' '.join(f'{k}={x[k]}' for k in fields)
            elif 'preempt_count' in x:
                pcs='/'.join(f"{x[k]:08x}" for k in ('preempt_bt0','preempt_bt1','preempt_bt2'))
                yield (f"{prefix} PREEMPT count={x['preempt_count']} first_net={x['preempt_net']} "
                       f"first_gross={x['preempt_gross']} bt={pcs} resume={x['preempt_resume']:08x}")
            elif 'alias_pages' in x:
                fields=('alias_pages','view_pages','alias_io','view_io',
                        'alias_unmanaged','alias_cache','alias_unwritable')
                yield f"{prefix} UFS VIEW "+' '.join(f'{k}={x[k]}' for k in fields)
            elif 'irq_slow' in x:
                fields=('irq_slow','irq_peak_ticks','irq_site','md_setup_ms',
                        's1_wait_ms','s1_install_ms','s1_revoke_ms')
                yield f"{prefix} IRQ DMA "+' '.join(f'{k}={x[k]}' for k in fields)
            elif 'buffers' in x:
                fields=('buffers', 'generic_md', 'bad_length', 'bad_direction', 'prepare_fail', 'map_fail', 'generic_pages')
                yield f"{prefix} UFS MD "+' '.join(f'{k}={x[k]}' for k in fields)
            elif 's1_phase' in x:
                fields=('s1_phase', 's1_error', 's1_control', 'iova_pages', 'iova_releases', 's1_commands', 's1_fsr')
                yield f"{prefix} UFS S1 "+' '.join(f'{k}={x[k]}' for k in fields)
            elif 'rsc_version' in x:
                fields=('rsc_version', 'rsc_error', 'bcm_read', 'bcm_raised', 'bcm_confirmed', 'mc_before', 'mc_after')
                yield f"{prefix} UFS BCM "+' '.join(f'{k}={x[k]}' for k in fields)
            elif 'perf_version' in x:
                fields=('perf_version','perf_error','perf_mode','cpu0_khz','cpu1_khz','perf_sets','peak_deci_c')
                yield f"{prefix} UFS PDP "+' '.join(f'{k}={x[k]}' for k in fields)
            elif 'plan_sn2' in x:
                fields=('plan_sn2','plan_sn0','plan_sh1','plan_sh0','plan_acv','plan_mc0','plan_cn0')
                yield f"{prefix} ICC PLAN "+' '.join(f'{k}={x[k]}' for k in fields)
            elif 'scatter_pages' in x:
                fields=('scatter_pages','io_normal','io_low','io_background')
                if 'max_queues' in x:fields+=('max_queues','completed_mask','poll_commands')
                yield f"{prefix} UFS QoS "+' '.join(f'{k}={x[k]}' for k in fields)
            elif 'client_attempts' in x:
                fields=('client_attempts','unsupported','alignment','mapping','full','direct_pages','quarantine')
                yield f"{prefix} CLIENT DMA "+' '.join(f'{k}={x[k]}' for k in fields)
            elif 'ahead_jobs' in x:
                fields=('ahead_jobs','ahead_read','ahead_saved','ahead_used','ahead_busy','ahead_discard','ahead_errors')
                yield f"{prefix} READ AHEAD "+' '.join(f'{k}={x[k]}' for k in fields)
            elif 'mac_depth' in x:
                fields=('device_depth','lu_depth','mac_depth','cq0','cq1','irq0','irq1','cpu_mask0','cpu_mask1','its_stage','esi_ready','esi0','esi1')
                if 'its_detail' in x:fields+=('its_detail',)
                if 'hw_queues' in x:fields+=('hw_queues','poll_completed')
                if 'its_cpu' in x:fields+=('its_cpu','its_write','its_before','its_after','its_seen','its_polls')
                yield f"{prefix} MCQ LANES "+' '.join(f'{k}={x[k]}' for k in fields)
            elif 'wide_pages' in x:
                fields=('wide_pages','wide_batches','paired_reads','pool_full','ws_ok','ws_error','gui_bits')
                fields+=tuple(k for k in ('queue_peak','refills_mod') if k in x)
                yield f"{prefix} DMA "+' '.join(f'{k}={x[k]}' for k in fields)
            elif 'timeline_hz' in x:
                fields=('ws_ok_ms','ws_error_ms','surface_ms','retired_ms','lock_ms','copy_ms')
                yield f"{prefix} BOOT CLOCK "+' '.join(f'{k}={x[k] if x[k] is not None else "NA"}' for k in fields)
            elif 'dock_pid' in x:
                fields=('dock_pid','pid_changes','calls','last_call','opens','errors','last_error')
                yield f"{prefix} DOCK "+' '.join(f'{k}={x[k]}' for k in fields)
            elif 'mcq_flags' in x:
                flags=x['mcq_flags']
                names=('attempted','active','irq','timer','asleep','opp_disabled','route_sweep','active_routes')
                if (flags&192)==192:
                    names=names[:6]+('pinned_routes',)
                mode=','.join(k for i,k in enumerate(names) if flags&(1<<i)) or 'waiting'
                fields=('commands','pairs','irqs','missed','idle_cycles','mcq_error','storage_fault')
                yield f"{prefix} UFS MCQ {mode} cfg={x['cfg_offset']:#x} "+' '.join(f'{k}={x[k]}' for k in fields)
            elif 'route_ticks' in x:
                # Independently sampled cumulative counters, never used to control the device.
                busy,ops=x['service_ticks'],x['total_reads']
                route=f"{100*x['route_ticks']/busy:.2f}%" if busy else 'NA'
                size=f"{4*x['total_pages']/ops:.2f}" if ops else 'NA'
                yield (f"{prefix} UFS CUMULATIVE route={route} "
                       f"table_ops={x['table_reads']}/{ops} KiB_per_op={size}")
            elif 'ufs_ticks' in x:
                now=row.get('unix_ns',0)
                hz=x['counter_hz']
                key=('timing',entry)
                old=states.get(key)
                if not hz:
                    states.pop(key,None)
                    yield f"{prefix} UFS timer unavailable"
                    continue
                if (not old or old[1]['counter_hz']!=hz or x['ufs_ticks']<old[1]['ufs_ticks']
                        or x['ufs_commands']<old[1]['ufs_commands'] or now<old[0]):
                    states[key]=(now,x)
                    yield (f"{prefix} UFS LINK TX=G{x['tx_gear']}x{x['tx_lanes']} "
                           f"RX=G{x['rx_gear']}x{x['rx_lanes']} mode={x['link_mode']:06x} timer={hz}")
                elif now-old[0]>=5_000_000_000:
                    states[key]=(now,x)
                    count=x['ufs_commands']-old[1]['ufs_commands']
                    busy=(x['ufs_ticks']-old[1]['ufs_ticks'])/hz
                    avg=f"{1e6*busy/count:.1f}" if count else 'NA'
                    yield (f"{prefix} UFS TIME commands={count} mean_us={avg} "
                           f"peak_ms={1000*x['worst_ticks']/hz:.2f} "
                           f"service_s={busy:.3f} wall_s={(now-old[0])/1e9:.3f}")
            elif 'read_ops' in x:
                old=states.get(('ufs',entry))
                now=row['unix_ns']
                if old is None or now-old[0]>=5_000_000_000:
                    states[('ufs',entry)]=(now,x)
                    if old:
                        delta={k:(v-old[1][k]) & 0xffffffff for k,v in x.items()}
                        rate=delta['disk_pages']*1e9/(256*(now-old[0]))
                        yield (f"{prefix} UFS {rate:.2f} MiB/s ops={delta['read_ops']} "
                               f"pages={delta['disk_pages']} cache={delta['cache_pages']}/{delta['demand_pages']} "
                               f"ahead={delta['ahead_pages']} short={delta['short_polls']} sleeps={delta['sleep_polls']}")
            elif 'shim_stage' in x:
                state={k:v for k,v in x.items() if k not in ('seq','tick')}
                if states.get(entry)!=state:
                    yield f"{prefix} MOUNT {state}"
                    states[entry]=state
            else:
                key=('progress',entry)
                state=(x['pid1_calls'],x['storage_error'],x.get('exec_seen'),x.get('exit_seen'),
                       x.get('panic'),x.get('frame_transferred',False),
                       x.get('blank_fill'),x.get('surface_transferred'),
                       x.get('swap_retired'),x.get('gpu_submitted'))
                if states.get(key)!=state:
                    yield f"{prefix} {x}"
                    states[key]=state
    for key,parts in events.items():
        # A disconnect may leave a useful prefix. Never join bytes across a
        # missing part or print the fragment as a complete event.
        missing=sorted(set(range(4))-parts.keys())
        prefix=b''.join(parts[i] for i in range(missing[0])).split(b'\0',1)[0]
        detail=f" prefix={prefix.decode(errors='replace')!r}" if prefix else ""
        yield f"{key} INCOMPLETE missing={missing}{detail}"
    for entry,parts in panic.items():
        if entry in announced: continue
        yield f"{entry} PANIC "+''.join(parts.get(i,'[missing %d]'%i) for i in range(17))

if __name__=='__main__':
    for msg in summarize(sys.stdin):
        print(msg,flush=True)
