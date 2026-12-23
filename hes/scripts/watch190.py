"""Read-only macOS USB port observer. Start before the target reboots."""
import argparse
import json
import plistlib
import subprocess
import time
import tempfile
import zlib
from pathlib import Path
from read154 import PATTERN
from xml.parsers.expat import ExpatError


def snapshot():
    raw = subprocess.check_output(
        ["ioreg", "-a", "-l", "-r", "-c", "IOUSBHostDevice"], timeout=3)
    return list(devices(plistlib.loads(raw))) if raw.strip() else []


def devices(nodes):
    # ioreg nests devices below hubs, including USB-C adapters.
    for node in nodes:
        if node.get("IOObjectClass") == "IOUSBHostDevice":
            yield node
        yield from devices(node.get("IORegistryEntryChildren", []))


def poll():
    # A malformed snapshot is a gap, never evidence of USB disconnection.
    try:
        return snapshot()
    except (plistlib.InvalidFileException, ExpatError, subprocess.SubprocessError, OSError, ValueError):
        return None


def locate(rows, serial):
    targets = [r["locationID"] for r in rows if r.get("USB Serial Number") == serial]
    if len(targets) != 1:
        raise ValueError("expected one target with this serial")
    return targets[0]


def identify(rows, port):
    return sorted((r.get("idVendor"), r.get("idProduct"), r.get("IORegistryEntryID"))
                  for r in rows if r.get("locationID") == port)


def interfaces(node):
    for child in node.get("IORegistryEntryChildren", []):
        if child.get("IOObjectClass") == "IOUSBHostDevice":
            continue
        if "bInterfaceClass" in child and "bInterfaceNumber" in child:
            yield [child.get(k) for k in ("bInterfaceNumber", "bInterfaceClass",
                                          "bInterfaceSubClass", "bInterfaceProtocol")]
        yield from interfaces(child)


def details(rows, port):
    return [dict(entry=r.get("IORegistryEntryID"), product=r.get("USB Product Name"),
                 interfaces=list(interfaces(r))) for r in rows if r.get("locationID") == port]


def decode_e6(raw):
    if not PATTERN.fullmatch(raw) or not raw.startswith(b"HES243-E6000243") or zlib.crc32(raw[:88])!=int(raw[88:],16):
        raise ValueError("bad E6 record or CRC")
    _,seq,tick,boot,control,fsr,status,first,last,address=[int(raw[i:i+8],16) for i in range(7,87,8)]
    return dict(seq=seq,tick=tick,frame_state=boot>>24,frames=(boot>>16)&255,
                handoff=(boot>>8)&255,loads=boot&255,sctlr=hex(control),fsr=hex(fsr),
                dsts=hex(status),first_out=hex(first),last_cmd=hex(last),
                address=address>>8,config=address&255)


def decode_d9(raw):
    if not PATTERN.fullmatch(raw) or not raw.startswith((b"HES243-D9000243", b"HES243-DA000243", b"HES243-DB000243", b"HES243-DD000243", b"HES243-DE000243", b"HES243-E2000243", b"HES243-E3000243", b"HES243-E4000243", b"HES243-E5000243", b"HES243-E7000243", b"HES243-E8000243", b"HES243-E9000243", b"HES243-EA000243", b"HES243-EB000243", b"HES243-EC000243", b"HES243-ED000243", b"HES243-EE000243", b"HES243-EF000243", b"HES243-F0000243", b"HES243-F1000243", b"HES243-F2000243", b"HES243-F3000243", b"HES243-F4000243", b"HES243-F5000243", b"HES243-F6000243", b"HES243-F7000243", b"HES243-F8000243")) or zlib.crc32(raw[:88])!=int(raw[88:],16):
        raise ValueError("bad D9 record or CRC")
    if raw.startswith(b"HES243-E5"):
        keys=('seq','tick','persona_set','persona_read','reads','execs','abort6','nil_assert','dropped')
        result=dict(zip(keys,(int(raw[i:i+8],16) for i in range(15,87,8))))
        for k in ('persona_set','persona_read'):
            if result[k] not in (0,256,257,258,259):
                raise ValueError("invalid persona observation")
        return result
    if raw.startswith(b"HES243-E4"):
        seq,tick,secondary,data,pages,syncs,errors,clients,busy=(int(raw[i:i+8],16) for i in range(15,87,8))
        return dict(seq=seq,tick=tick,secondary_started=secondary,store_check=data>>16,
                    persist_state=data&65535,write_pages=pages,syncs=syncs,io_errors=errors,
                    gpu_submissions=clients,gpu_busy_pct=busy)
    if raw.startswith(b"HES243-F2"):
        keys=('seq','tick')+('wfe_windows', 'cq_short', 'cq_deadline', 'cq_backoff', 'cq_irq_sleep', 'cq_missed', 'wfe_us')
        return dict(zip(keys,(int(raw[i:i+8],16) for i in range(15,87,8))))
    if raw.startswith(b"HES243-F8"):
        keys=('seq','tick','preempt_count','preempt_net','preempt_gross','preempt_bt0',
              'preempt_bt1','preempt_bt2','preempt_resume')
        return dict(zip(keys,(int(raw[i:i+8],16) for i in range(15,87,8))))
    if raw.startswith(b"HES243-F7"):
        keys=('seq','tick','alias_pages','view_pages','alias_io','view_io',
              'alias_unmanaged','alias_cache','alias_unwritable')
        return dict(zip(keys,(int(raw[i:i+8],16) for i in range(15,87,8))))
    if raw.startswith(b"HES243-F6"):
        # XNU timebase (24 MHz) and the device counter used for UFS costs
        # are separate. The latter was converted to ms on the device.
        keys=('seq','tick','irq_slow','irq_peak_ticks','irq_site','md_setup_ms',
              's1_wait_ms','s1_install_ms','s1_revoke_ms')
        return dict(zip(keys,(int(raw[i:i+8],16) for i in range(15,87,8))))
    if raw.startswith(b"HES243-F5"):
        keys=('seq','tick')+('buffers', 'generic_md', 'bad_length', 'bad_direction', 'prepare_fail', 'map_fail', 'generic_pages')
        return dict(zip(keys,(int(raw[i:i+8],16) for i in range(15,87,8))))
    if raw.startswith(b"HES243-F4"):
        keys=('seq','tick')+('s1_phase', 's1_error', 's1_control', 'iova_pages', 'iova_releases', 's1_commands', 's1_fsr')
        return dict(zip(keys,(int(raw[i:i+8],16) for i in range(15,87,8))))
    if raw.startswith(b"HES243-F3"):
        keys=('seq','tick')+('rsc_version', 'rsc_error', 'bcm_read', 'bcm_raised', 'bcm_confirmed', 'mc_before', 'mc_after')
        return dict(zip(keys,(int(raw[i:i+8],16) for i in range(15,87,8))))
    if raw.startswith(b"HES243-F1"):
        keys=('seq','tick')+('perf_version','perf_error','perf_mode','cpu0_khz','cpu1_khz','perf_sets','peak_deci_c')
        result=dict(zip(keys,(int(raw[i:i+8],16) for i in range(15,87,8))))
        if result['peak_deci_c']>=1<<31:result['peak_deci_c']-=1<<32
        return result
    if raw.startswith(b"HES243-F0"):
        keys=('seq','tick','plan_sn2','plan_sn0','plan_sh1','plan_sh0','plan_acv','plan_mc0','plan_cn0')
        return dict(zip(keys,(int(raw[i:i+8],16) for i in range(15,87,8))))
    if raw.startswith(b"HES243-EF"):
        keys=('seq','tick','scatter_pages','io_normal','io_low','io_background','max_queues','completed_mask','poll_commands')
        return dict(zip(keys,(int(raw[i:i+8],16) for i in range(15,87,8))))
    if raw.startswith(b"HES243-EE"):
        keys=('seq','tick','client_attempts','unsupported','alignment','mapping','full','direct_pages','quarantine')
        return dict(zip(keys,(int(raw[i:i+8],16) for i in range(15,87,8))))
    if raw.startswith(b"HES243-ED"):
        keys=('seq','tick','ahead_jobs','ahead_read','ahead_saved','ahead_used','ahead_busy','ahead_discard','ahead_errors')
        return dict(zip(keys,(int(raw[i:i+8],16) for i in range(15,87,8))))
    if raw.startswith(b"HES243-EC"):
        seq,tick,d,c0,c1,i0,i1,m0,m1=(int(raw[i:i+8],16) for i in range(15,87,8))
        depth=((d>>16)&15)|((d>>21)&16)
        if depth==17:
            depth=1+(m0>>29)+((m1>>29)<<3)
            m0&=0x1fffffff
            m1&=0x1fffffff
        result=dict(seq=seq,tick=tick,device_depth=d&255,lu_depth=(d>>8)&255,mac_depth=depth,
                    cq0=c0,cq1=c1,irq0=i0,irq1=i1,cpu_mask0=m0&255,cpu_mask1=m1&255,
                    its_stage=(d>>20)&7,its_detail=(d>>26)&7,hw_queues=2+2*((d>>29)&3)+8*((d>>23)&1),poll_completed=d>>31,esi_ready=(d>>24)&1,esi0=m0>>8,esi1=m1>>8)
        trace=result['esi0']
        if (result['its_stage']==5 and result['its_detail'] in (3,6)
                and not result['esi_ready'] and trace>>17==0xd and (trace&1023)<=1000):
            def ctl(bits):
                return (bits&1)|((bits&2)<<2)
            result.update(esi0=0,its_cpu=3+result['its_detail']//3,its_write=(trace>>16)&1,
                          its_before=ctl(trace>>14),its_after=ctl(trace>>12),
                          its_seen=ctl(trace>>10),its_polls=trace&1023)
        return result
    if raw.startswith(b"HES243-EB"):
        keys=('seq','tick','wide_pages','wide_batches','paired_reads','pool_full','ws_ok','ws_error','gui_bits')
        result=dict(zip(keys,(int(raw[i:i+8],16) for i in range(15,87,8))))
        packed=result['wide_pages']
        result.update(wide_pages=packed&31,queue_peak=((packed>>8)&15)|((packed>>3)&16)|(packed&96),refills_mod=packed>>12)
        return result
    if raw.startswith(b"HES243-EA"):
        vals=[int(raw[i:i+8],16) for i in range(15,87,8)]
        keys=('seq','tick','timeline_hz','ws_ok_ms','ws_error_ms','surface_ms','retired_ms','lock_ms','copy_ms')
        return {key:None if i>=3 and val==0xffffffff else val
                for i,(key,val) in enumerate(zip(keys,vals))}
    if raw.startswith(b"HES243-E9"):
        keys=('seq','tick','dock_pid','pid_changes','calls','last_call','opens','errors','last_error')
        return dict(zip(keys,(int(raw[i:i+8],16) for i in range(15,87,8))))
    if raw.startswith(b"HES243-E8"):
        seq,tick,flags,commands,pairs,irqs,misses,cycles,error=(int(raw[i:i+8],16) for i in range(15,87,8))
        return dict(seq=seq,tick=tick,mcq_flags=flags&255,mcq_error=(flags>>8)&255,
                    cfg_offset=(flags>>16)*512,commands=commands,pairs=pairs,irqs=irqs,
                    missed=misses,idle_cycles=cycles,storage_fault=error)
    if raw.startswith(b"HES243-E7"):
        seq,tick,rh,rl,bh,bl,tables,ops,pages=(int(raw[i:i+8],16) for i in range(15,87,8))
        return dict(seq=seq,tick=tick,route_ticks=(rh<<32)|rl,service_ticks=(bh<<32)|bl,
                    table_reads=tables,total_reads=ops,total_pages=pages)
    if raw.startswith(b"HES243-E3"):
        seq,tick,hz,hi,lo,worst,gears,link,count=(int(raw[i:i+8],16) for i in range(15,87,8))
        return dict(seq=seq,tick=tick,counter_hz=hz,ufs_ticks=(hi<<32)|lo,
                    worst_ticks=worst,ufs_commands=count,tx_gear=gears>>24,
                    rx_gear=(gears>>16)&255,tx_lanes=(gears>>8)&255,
                    rx_lanes=gears&255,link_mode=link)
    if raw.startswith(b"HES243-E2"):
        keys=("seq","tick","read_ops","disk_pages","demand_pages","cache_pages","ahead_pages","short_polls","sleep_polls")
        return dict(zip(keys,(int(raw[i:i+8],16) for i in range(15,87,8))))
    if raw.startswith(b"HES243-DE"):
        keys=("seq","tick","data_stage","data_status","addon_files","addon_failed","shim_stage","shim_status","dropped")
        values=[int(raw[i:i+8],16) for i in range(15,87,8)]
        return dict(zip(keys,[v-2**32 if 2<=i<=7 and v>=2**31 else v for i,v in enumerate(values)]))
    if raw.startswith(b"HES243-DD"):
        seq,tick,n=(int(raw[i:i+8],16) for i in (15,23,31))
        return dict(seq=seq,tick=tick,event=n>>2,part=n&3,chunk=raw[39:87].decode())
    if raw.startswith(b"HES243-DB"):
        seq,tick,part=(int(raw[i:i+8],16) for i in (15,23,31))
        if part>=17:
            raise ValueError("invalid panic chunk")
        return dict(seq=seq,tick=tick,panic=True,part=part,
                    message=bytes.fromhex(raw[39:87].decode()).split(b"\0")[0].decode(errors="replace"))
    keys=("seq","tick","pid1_calls","pages","last_lba","storage_error","fcntl","usb_fsr","address_config")
    result=dict(zip(keys,(int(raw[i:i+8],16) for i in range(15,87,8))))
    if raw.startswith(b"HES243-DA"):
        flags=result["address_config"]>>16
        result["address_config"] &= 0xffff
        result["syscall"]=result["fcntl"]>>16
        result["fcntl"] &= 0xffff
        result["panic"]=bool(flags & 0x8000)
        for bit,key in enumerate(("frame_transferred","blank_fill","surface_transferred",
                                  "swap_retired","gpu_submitted"),10):
            if flags & (1<<bit):
                result[key]=True
        names=("WindowServer","loginwindow","Finder","Dock","Setup Assistant")
        for key,shift in (("exec_seen",0),("exit_seen",5)):
            result[key]=[name for i,name in enumerate(names) if flags & (1<<(i+shift))]
    return result


def build_reader(folder,boot=False):
    exe=Path(folder)/"ep0"
    subprocess.run(["xcrun","clang",*(["-DHES_BOOT_LOG"] if boot else []),str(Path(__file__).with_name("ep0-read243.c")),
                    "-framework","IOKit","-framework","CoreFoundation","-o",str(exe)],check=True)
    return str(exe)


def read_e6(exe,entry,port,decoder=decode_e6,progress=None,quiet=False):
    boot=decoder is decode_d9
    try:
        run=subprocess.run([exe,str(entry),str(port)]+(["quiet"] if boot and quiet else []),capture_output=True,timeout=12 if boot else 5)
    except subprocess.TimeoutExpired as exc:
        run=subprocess.CompletedProcess(exc.cmd,124,exc.stdout or b"",b"EP0 timeout")
    if run.returncode==2:
        return False
    samples=[]
    errors=[]
    for i in range(0,len(run.stdout),96):
        try:
            samples.append(decoder(run.stdout[i:i+96]))
        except ValueError as exc:
            errors.append([i//96,str(exc)])
    burst=any("part" in x for x in samples)
    expected=(4 if quiet and not burst else 32) if boot else 5
    sequential=len(samples)==expected and not errors and all(b["seq"]==a["seq"]+1 and b["tick"]>=a["tick"]
                                       for a,b in zip(samples,samples[1:]))
    if progress is not None and sequential and not run.returncode:
        progress.extend(samples)
    print(json.dumps(dict(unix_ns=time.time_ns(),entry=entry,ep0=samples,invalid=errors,
                          continuous=sequential and run.returncode==0,rc=run.returncode,
                          error=run.stderr.decode(errors="replace"))),flush=True)
    return True


def urgent_sample(x):
    # E8 can precede the next DA snapshot. Never back off on a queue fault.
    return any(x.get(k) for k in ('panic','storage_error','io_errors','nil_assert',
                                   'abort6','exit_seen','mcq_error','storage_fault'))


def scan_delay(batch):
    # Lazy code signing can skip most of the old scan. Never delay a mixed batch.
    if any("part" in x or urgent_sample(x) for x in batch):
        return 0.05
    progress=[x for x in batch if "pid1_calls" in x]
    if progress and all(x.get("fcntl")==97 and x.get("syscall")==92 and
                        42<=x["pid1_calls"]<=522 and 10000<x["pages"]<600000 for x in progress):
        return 3
    return 0.05


class ReadPressure:
    """Optional host backoff during sustained root reads. No link writes."""
    def __init__(self):
        self.prev=None

    def delay(self,batch,now):
        if not batch or any(urgent_sample(x) for x in batch):
            self.prev=None
            return 0
        timing=next((x for x in reversed(batch) if 'ufs_ticks' in x),None)
        if not timing or not timing['counter_hz']:return 0
        old=self.prev
        self.prev=(now,timing)
        if not old:return 0
        previous=old[1]
        elapsed=now-old[0]
        if not 0.5<=elapsed<=30 or timing['counter_hz']!=previous['counter_hz']:return 0
        commands=timing['ufs_commands']-previous['ufs_commands']
        busy=(timing['ufs_ticks']-previous['ufs_ticks'])/timing['counter_hz']
        return 8 if commands>=100*elapsed and busy>=0.8*elapsed else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--serial", required=True)
    parser.add_argument("--seconds", type=int, default=100)
    parser.add_argument("--resume-port", type=int)
    parser.add_argument("--e6",action="store_true",help="read five HES E6 snapshots on the pinned port")
    parser.add_argument("--d9",action="store_true",help="poll D9 through F7 system boot progress on the pinned USB port")
    parser.add_argument('--adaptive-usb',action='store_true',
                        help='space D9 batches under heavy UFS reads, may miss queued messages')
    args = parser.parse_args()
    pressure=ReadPressure()
    next_read=0
    previous_entry=None
    quiet=False
    failures=0
    if args.e6 or args.d9:
        temp=tempfile.TemporaryDirectory()
        exe=build_reader(temp.name,args.d9)
        attempted=set()
    rows = snapshot()
    port = locate(rows, args.serial) if args.resume_port is None else args.resume_port
    start = time.monotonic()
    previous = None
    while True:
        now = round(time.monotonic()-start, 3)
        current = identify(rows, port) if rows is not None else "sample_error"
        info = details(rows, port) if rows is not None else None
        if previous != (current, info):
            print(json.dumps(dict(seconds=now, unix_ns=time.time_ns(), location=port, devices=current, details=info)), flush=True)
            previous = (current, info)
        # A new enumeration must not inherit the old device's backoff. A failed
        # ioreg snapshot, however, is not evidence of a disconnect.
        if args.d9 and rows is not None:
            observed=current[0][2] if len(current)==1 else None
            if observed!=previous_entry:
                next_read=0
                failures=0
                quiet=False
                pressure=ReadPressure()
                previous_entry=observed
        if (args.e6 or args.d9) and now>=next_read and rows is not None and len(current)==1 and len(info)==1:
            vid,pid,entry=current[0]
            if (vid,pid)==(0x1209,1) and entry and entry not in attempted and info[0]["interfaces"]==[[0,255,0,0]]:
                if args.d9:
                    batch=[]
                    read_e6(exe,entry,port,decode_d9,batch,quiet)
                    failures=0 if batch else min(failures+1,5)
                    quiet=bool(batch) and not any("part" in x or urgent_sample(x) for x in batch)
                    delay=min(2,0.125*2**failures) if failures else scan_delay(batch)
                    # Bound idle request rate even when a short batch completes quickly.
                    if quiet: delay=max(delay,0.85)
                    if args.adaptive_usb:
                        delay=max(delay,pressure.delay(batch,time.monotonic()))
                    next_read=time.monotonic()-start+delay
                elif read_e6(exe,entry,port):
                    attempted.add(entry)
        if now >= args.seconds:
            break
        time.sleep(0.2)
        rows = poll()


if __name__ == "__main__":
    main()
