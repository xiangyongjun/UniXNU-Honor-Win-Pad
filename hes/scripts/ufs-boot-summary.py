"""Compare cumulative UFS counters across boots without joining USB event fragments."""
import argparse
import json
from pathlib import Path

def summarize(path):
    with Path(path).open() as lines:
        yield from summarize_lines(lines)


def only_entry(paths, entry, seconds=None):
    """Use the selected USB appearance as zero, even after a silent boot."""
    def rows():
        for path in paths:
            with Path(path).open() as lines:
                yield from lines
    yield from summarize_lines(rows(), selected=entry, seconds=seconds)


def summarize_lines(lines, selected=None, seconds=None):
    start=None
    previous=None
    seen=set()
    entry=None
    metrics={}
    groups=(
        ('alias_pages','view_pages','alias_io','view_io','alias_unmanaged','alias_cache','alias_unwritable'),
        ('irq_slow','irq_peak_ticks','irq_site','md_setup_ms','s1_wait_ms','s1_install_ms','s1_revoke_ms'),
        ('buffers','generic_md','bad_length','bad_direction','prepare_fail','map_fail','generic_pages'),
        ('s1_phase','s1_error','s1_control','iova_pages','iova_releases','s1_commands','s1_fsr'),
        ('wfe_windows', 'cq_short', 'cq_deadline', 'cq_backoff', 'cq_irq_sleep', 'cq_missed', 'wfe_us'),
        ('rsc_version', 'rsc_error', 'bcm_read', 'bcm_raised', 'bcm_confirmed', 'mc_before', 'mc_after'),
        ('perf_version','perf_error','perf_mode','cpu0_khz','cpu1_khz','perf_sets','peak_deci_c'),
        ('lock_ms','copy_ms','surface_ms','retired_ms'),
        ('queue_peak','pool_full','wide_batches'),
        ('mac_depth','device_depth','lu_depth','hw_queues','its_stage','its_detail','esi_ready','esi0','esi1',
         'its_cpu','its_write','its_before','its_after','its_seen','its_polls'),
        ('ahead_read','ahead_used','ahead_discard','ahead_errors'),
        ('direct_pages','client_attempts','unsupported','alignment','mapping','full','quarantine'),
        ('scatter_pages','max_queues','completed_mask','poll_commands','io_normal','io_low','io_background'),
    )
    first_io=last_io=e3=e7=e8=None
    # Host receipt boundaries only. Never subtract these from device timestamps.
    ws_start=ws_sample=None
    ws_service=ws_covered=ws_light=0.0
    ws_commands=0
    def snapshot(label,stamp):
        msg=[label,f'{(stamp-start)/1e9:.1f}s']
        if 'surface_transferred' in label and ws_start is not None and stamp>ws_start:
            msg.append(f'ws_to_surface_s={(stamp-ws_start)/1e9:.2f}')
            if ws_covered:
                msg.extend((f'ws_sampled_s={ws_covered:.2f}',f'ws_commands={ws_commands}',
                            f'ws_service_s={ws_service:.3f}',f'ws_light_s={ws_light:.2f}'))
        if first_io and last_io and last_io[0]>first_io[0]:
            seconds=(last_io[0]-first_io[0])/1e9
            for key,label_io in [('disk_pages','physical'),('demand_pages','demand')]:
                pages=last_io[1][key]-first_io[1][key]
                if pages>=0:msg.append(f'{label_io}_MiB/s={pages/256/seconds:.2f}')
        if e3 and e3['counter_hz'] and e3['ufs_commands']:
            busy=e3['ufs_ticks']/e3['counter_hz']
            msg.extend((f"batches={e3['ufs_commands']}",f"mean_ms={busy*1000/e3['ufs_commands']:.3f}",f"service_s={busy:.2f}"))
        if e3 and all(k in e3 for k in ('tx_gear','tx_lanes','rx_gear','rx_lanes')):
            msg.append('tx=G%dX%d rx=G%dX%d'%(e3['tx_gear'],e3['tx_lanes'],e3['rx_gear'],e3['rx_lanes']))
        if e7 and e7['service_ticks'] and e7['total_reads']:
            msg.extend((f"route={100*e7['route_ticks']/e7['service_ticks']:.2f}%",
                        f"KiB/batch={4*e7['total_pages']/e7['total_reads']:.2f}"))
            if e3 and e3['counter_hz'] and e7['route_ticks']<=e7['service_ticks']:
                msg.append(f"service_MiB/s={e7['total_pages']*e3['counter_hz']/256/e7['service_ticks']:.2f}")
                scale=1000/(e3['counter_hz']*e7['total_reads'])
                msg.extend((f"scan_ms/batch={scale*e7['route_ticks']:.3f}",
                            f"other_ms/batch={scale*(e7['service_ticks']-e7['route_ticks']):.3f}"))
        if e8:
            msg.append("sweep="+str(int((e8["mcq_flags"]&192)==64)))
            msg.append("pinned_routes="+str(int((e8["mcq_flags"]&192)==192)))
            msg.append("active_routes="+str(int((e8["mcq_flags"]&192)==128)))
            msg.extend(f'{k}={e8[k]}' for k in ('commands','pairs','irqs','missed','idle_cycles','mcq_error','storage_fault'))
        # Independent packets need not refer to the same instant.
        for group in groups:
            packet=metrics.get(group[0],{})
            msg.extend(f'{k}={packet[k]}' for k in group if packet.get(k) is not None)
            if 'completed_mask' in packet:
                msg.append(f"queues_used={packet['completed_mask'].bit_count()}")
        return ' '.join(msg)
    for line in lines:
        try:r=json.loads(line)
        except ValueError:
            ws_sample=None
            continue
        if selected is not None:
            if 'devices' in r:
                if start is None and [0x1209, 1, selected] in (r['devices'] or []):
                    start=r['unix_ns']
                continue
            if r.get('entry')!=selected:continue
        elif start is None and r.get('devices')==[]:
            start=r['unix_ns']
        if not r.get('ep0') or not r.get('continuous'):
            if 'entry' in r:ws_sample=None
            continue
        if start is None:start=r['unix_ns']
        if seconds is not None and r['unix_ns']-start>seconds*10**9:break
        if previous is not None and r['ep0'][0]['tick']<previous:break
        if entry!=r.get('entry'):
            # Milestones survive re-enumeration. Rates and queue evidence do not.
            first_io=last_io=e3=e7=e8=None
            ws_start=ws_sample=None
            ws_service=ws_covered=ws_light=0.0
            ws_commands=0
            metrics.clear()
            entry=r.get('entry')
        stamp=r['unix_ns']
        previous=r['ep0'][-1]['tick']
        if ws_start is None and any('WindowServer' in x.get('exec_seen',()) for x in r['ep0']):
            ws_start=stamp
        if ws_start is not None and 'surface_transferred' not in seen:
            # Use the last cumulative sample per USB batch. Reject counter resets,
            # clock changes and holes longer than the legacy 10 s sampling cycle.
            sample=next((x for x in reversed(r['ep0']) if 'ufs_ticks' in x),None)
            if sample:
                hz=sample['counter_hz']
                if ws_sample:
                    then,old=ws_sample
                    dt=(stamp-then)/1e9
                    ticks=sample['ufs_ticks']-old['ufs_ticks']
                    count=sample['ufs_commands']-old['ufs_commands']
                    if 0<dt<=10 and ticks>=0 and count>=0 and hz>0 and hz==old['counter_hz']:
                        ws_covered+=dt
                        ws_commands+=count
                        ws_service+=ticks/hz
                        if ticks/hz<0.05*dt:ws_light+=dt
                ws_sample=stamp,sample
        labels=[]
        for x in r['ep0']:
            for group in groups:
                if group[0] in x:metrics[group[0]]=x
            if 'disk_pages' in x and 'demand_pages' in x:
                if last_io and (x['disk_pages']<last_io[1]['disk_pages'] or
                                x['demand_pages']<last_io[1]['demand_pages'] or stamp<last_io[0]):
                    first_io=None
                last_io=stamp,x
                if first_io is None:first_io=last_io
            if 'ufs_ticks' in x:e3=x
            if 'route_ticks' in x:e7=x
            if 'mcq_flags' in x:e8=x
            for key in ('surface_transferred','gpu_submitted','swap_retired'):
                if x.get(key) and key not in seen:labels.append(key);seen.add(key)
            for name in x.get('exec_seen',[]):
                if name not in seen:labels.append(name);seen.add(name)
        if labels:yield snapshot('+'.join(labels),stamp)
    if previous is not None:yield snapshot('last',stamp)
if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--usb-entry', type=int, help='only one registry entry, relative to USB appearance or first sample')
    ap.add_argument('--seconds',type=int,help='compare equal windows from --usb-entry appearance')
    ap.add_argument('paths', nargs='+', type=Path)
    args=ap.parse_args()
    if args.seconds is not None and (args.seconds<=0 or args.usb_entry is None):
        ap.error('--seconds requires a positive duration and --usb-entry')
    if args.usb_entry is not None:
        print('USB',args.usb_entry,'(USB-relative)')
        print(*only_entry(args.paths,args.usb_entry,args.seconds),sep='\n')
    else:
        for p in args.paths:
            print(p.parent.name)
            print(*summarize(p),sep='\n')
