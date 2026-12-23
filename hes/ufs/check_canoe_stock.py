"""Offline comparison of both HES DTBs, stock GCC rates and UFS doorbell layout."""
from pathlib import Path
from subprocess import check_output
import re, struct
root=Path(__file__).resolve().parents[2]
for name in ('live','running'):
    dtb=root/'private'/f'{name}.dtb'
    def cells(node,key):
        return tuple(map(int,check_output(['fdtget','-tu',dtb,node,key]).split()))
    bootargs=check_output(['fdtget','-ts',dtb,'/chosen','bootargs'],text=True).split()
    assert 'ufshcd_core.poll_queues=8' in bootargs
    assert 'cpufreq.default_governor=performance' in bootargs
    ufs='/soc/ufshc@1d84000'
    assert check_output(['fdtget','-ts',dtb,ufs,'interconnect-names'],text=True).split()==['ufs-ddr','cpu-ufs']
    assert len(cells(ufs,'interconnects'))==8
    assert cells(ufs,"iommus")[1:]==(0x60,0)
    assert check_output(["fdtget","-ts",dtb,ufs,"qcom,iommu-dma"]).strip()==b"fastmap"
    assert cells(ufs,'reg')==(0,0x1d84000,0,0x3000,0,0x1d88000,0,0x18000,
                              0,0x1da5000,0,0x2000,0,0x1da4000,0,16)
    its=check_output(['fdtget','-ts',dtb,'/__symbols__','gic_its'],text=True).strip()
    assert cells(ufs,'msi-parent')==cells(its,'phandle')+(0x60,)
    assert cells(its,'reg')==(0x17040000,0x20000)
    assert cells(ufs,'qcom,iommu-msi-size')==(4096,)
    assert cells(ufs,'dma-coherent')==()
    assert cells(ufs,'qcom,esi-affinity-mask')==(4,5,3,4,5,3,7,7)
    assert cells(ufs,'interrupts')==(0,265,4)
    assert cells(ufs,'qcom,max-cpus')==(8,)
    assert cells(ufs,'qcom,enforce-high-irq-cpus')==()
    for group in ('qos0','qos1'):
        child=ufs+'/'+group
        assert cells(child,'vote')==(44,)
        assert ('perf' in check_output(['fdtget','-p',dtb,child],text=True).split())==(group=='qos0')
    def symbol(key):
        return check_output(['fdtget','-ts',dtb,'/__symbols__',key],text=True).strip()
    assert cells(symbol('intc'),'reg')==(0,0x17000000,0,0x10000,0,0x17080000,0,0x200000)
    for key,addr,n in [('tsens1',0xc22a000,12),('tsens3',0xc22c000,4)]:
        assert cells(symbol(key),'reg')[:3]==(0,addr,0)
        assert cells(symbol(key),'#qcom,sensors')==(n,)
    perf=symbol('pdp_scmi_perf')
    scmi=symbol('pdp_scmi')
    assert perf.rsplit('/',1)[0]==scmi and cells(perf,'reg')==(0x13,)
    for i,mpidr in enumerate((0,0x100,0x200,0x300,0x400,0x500,0x10000,0x10100)):
        assert cells(f'/cpus/cpu@{mpidr:x}','clocks')==cells(perf,'phandle')+(int(i>=6),)
    mbox=symbol('pdp0')
    assert cells(scmi,'mboxes')==sum((cells(mbox,'phandle')+(i,) for i in range(2)),())
    assert cells(mbox,'reg')==(0,0x19980000,0,0x300,0,0x17610000,0,0x4c08)
    tx,rx=map(symbol,('pdp_tx','pdp_rx'))
    assert cells(scmi,'shmem')==cells(tx,'phandle')+cells(rx,'phandle')
    assert cells(tx,'reg')==(0x100,128) and cells(rx,'reg')==(0,128)
    assert tx.rsplit('/',1)[0]==rx.rsplit('/',1)[0]
    assert cells(tx.rsplit('/',1)[0],'reg')==(0,0x81f08000,0,512)
    print(name,'PDP SCMI 6+2 CPU domains, TX/RX SRAM, QoS groups and IRQ policy OK')
    assert cells(ufs,'operating-points-v2')==cells('/soc/ufshc-opp-table','phandle')
    for hz in (100000000,403000000):
        assert cells(f'/soc/ufshc-opp-table/opp-{hz}','opp-hz')==(0,hz,0,0,0,0,0,hz,0,hz,0,0,0,0,0,0,0,0)
mods=root/'private/hes-android/stock-117/tree/vendor_boot_a/lib/modules'
def dump(mod,*args):
    return check_output(['xcrun','llvm-objdump',*args,mods/mod],text=True)
def section(name,module='gcc-canoe.ko'):
    rows=dump(module,'-s','-j',name)
    data=bytearray()
    for row in rows.splitlines():
        m=re.match(r'^\s*([0-9a-f]+) ((?:[0-9a-f]{8} ){4})',row)
        if m:
            assert int(m[1],16)==len(data)
            data.extend(bytes.fromhex(m[2]))
    return data
# Stock-117 ufs_qcom_icc_update_bw indexes two u32 peak votes per
# [mode][gear][lane]. HS-A and HS-B share the G5 x2 entry values.
ufs_ro=section('.rodata','ufs-qcom.ko')
bw_code=dump('ufs-qcom.ko','-dr','-j','.text','--disassemble-symbols=ufs_qcom_icc_update_bw')
assert '.rodata+0x7f8' in bw_code and '#0x120' in bw_code and '#0x1b0' in bw_code
for mode in (2,3):
    pos=0x7f8+144*mode+24*5+8*2
    assert struct.unpack_from('<II',ufs_ro,pos)==(5836800,819200)
print('Stock-117 HS-A/B G5 x2 peak requests ufs-ddr=5836800 cpu-ufs=819200')
data,ro=section('.data'),section('.rodata')
assert ro[0x2ab8:0x2ac0]==bytes([0,0,2,1,4,5,1,6])
for off,cmd in [(0x7f18,0x77034),(0x8100,0x7708c),(0x8a10,0x770a4)]:
    assert struct.unpack_from('<I',data,off)[0]==cmd
for off in (0x2b28,0x2c90):
    assert struct.unpack_from('<QBB',ro,off)==(100000000,1,5)
    assert struct.unpack_from('<QBB',ro,off+48)==(403000000,4,3)
op=dump('ufs-qcom.ko','-d','--disassemble-symbols=ufs_qcom_op_runtime_config')
for v in (0x40,0x80,0xc0,0x100):
    assert f'#{v:#x}' in op
print('HES live/running DTB, stock GCC mux/dividers, MCQ stride, SPI 297 and OPPs OK')

# Stock-117 policy and direct external calls. No Android device access.
stock=mods.parents[3]
bindings=(stock/'bindings.txt').read_text().splitlines()
loaded={line.split()[0] for line in (stock/'loaded.txt').read_text().splitlines() if line.strip()}
for dev,driver,module in [('1d84000.ufshc','ufshcd-qcom','ufs_qcom'),
                          ('15000000.apps-smmu','arm-smmu','arm_smmu')]:
    assert module in loaded
    assert any(row.split()[0].endswith('/'+dev) and '/drivers/'+driver+' ' in row
               and row.endswith('/module/'+module) for row in bindings if row.strip())

def writes(name):
    result={}
    trigger=None
    for row in (stock/'tree/vendor/etc/init/hw'/name).read_text().splitlines():
        words=row.partition('#')[0].split()
        if not words:
            continue
        if words[0]=='on':
            trigger=' '.join(words[1:])
        elif words[0]=='service':
            trigger=None
        elif words[0]=='write' and len(words)==3:
            result.setdefault((trigger,words[1]),[]).append(words[2])
    return result

qcom=writes('init.qcom.rc')
base='/sys/bus/platform/devices/1d84000.ufshc/'
done='property:sys.boot_completed=1'
for key in ('clkscale_enable','clkgate_enable','auto_hibern8'):
    assert qcom['early-init',base+key]==['0']
assert (done,base+'clkscale_enable') not in qcom
for key,value in [('auto_hibern8','5000'),('clkgate_enable','1'),('qcom/cpu_boost','1')]:
    assert qcom[done,base+key]==[value]
kernel=writes('init.qti.kernel.rc')
for i in range(3):
    ahead=f'/sys/block/dm-{i}/queue/read_ahead_kb'
    assert kernel['post-fs',ahead]==qcom['post-fs-data',ahead]==['2048']
    assert kernel[done,ahead]==['512']
print('Stock-117 rc: boot scaling/gating/AHIT off, dm-0..2 read-ahead 2048 -> 512 KiB')

def symbol_body(module,symbol):
    # Use the full symbol size. The ESI handler branches past a local label.
    table=check_output(['xcrun','nm','-S',mods/module],text=True)
    start,size=next((int(a,16),int(b,16)) for a,b,t,s in
                    (r.split() for r in table.splitlines() if len(r.split())==4)
                    if s==symbol and t.lower()=='t')
    body=dump(module,'-dr','-j','.text',f'--start-address={start}',f'--stop-address={start+size}')
    assert size and '<'+symbol+'>:' in body
    return body

def calls(module,symbol):
    body=symbol_body(module,symbol)
    return set(re.findall(r'R_AARCH64_(?:CALL|JUMP)26\s+(\w+)',body))

mac=symbol_body('ufs-qcom.ko','ufs_qcom_get_hba_mac')
assert re.findall(r'(?m)^\s*[0-9a-f]+:\s+([0-9a-f]{8})\s+',mac)==['52800800','d65f03c0']
print('Stock-117 ufs_qcom_get_hba_mac returns 64')
for symbol,target in [('ufs_qcom_init','icc_set_bw'),('ufs_qcom_setup_clocks','icc_set_bw'),
                      ('ufs_qcom_icc_update_bw','icc_set_bw'),
                      ('ufs_qcom_cpufreq_dwork','freq_qos_update_request'),
                      ('ufs_qcom_update_qos_constraints','dev_pm_qos_update_request')]:
    assert target in calls('ufs-qcom.ko',symbol)
print('Stock-117 ufs-ddr + cpu-ufs paths, ICC bandwidth, CPU frequency and PM QoS calls OK')
send=calls('ufs-qcom.ko','ufs_qcom_hook_send_command')
assert 'blk_mq_rq_cpu' in send and not any('smmu' in s or 'iommu' in s for s in send)
irq=calls('ufs-qcom.ko','ufs_qcom_mcq_esi_handler')
assert {'ufshcd_mcq_write_cqis','ufshcd_mcq_poll_cqe_lock'} <= irq
assert {'platform_device_msi_init_and_alloc_irqs','ufshcd_mcq_enable_esi'} <= calls('ufs-qcom.ko','ufs_qcom_config_esi')
assert 'ufshcd_mcq_config_esi' in calls('ufs-qcom.ko','ufs_qcom_write_msi_msg')
assert 'iommu_logger_register' in calls('arm_smmu.ko','arm_smmu_attach_dev')
assert calls('arm_smmu.ko','arm_smmu_map_pages')
print('Stock-117 send hook external calls:',sorted(send))
print('Stock-117 ESI handler external calls:',sorted(irq))

# Follow the two literal constructions through the conditional select to w1.
# These are requests in kHz, not measured clocks or SCMI level indices.
work=dump('ufs-qcom.ko','-dr','-j','.text','--disassemble-symbols=ufs_qcom_cpufreq_dwork')
work=' '.join(work.split())
def literal(reg,khz):
    return (f'mov {reg}, #{khz&65535:#x}',f'movk {reg}, #{khz>>16:#x}, lsl #16')
hi=literal('w9',4500000)
lo=literal('w8',2496000)
for part in (hi[0],'cmp w8, #0x2',hi[1],'csinv w9, w9, wzr, eq','cmp w8, #0x1',
             *lo,'csel w20, w8, w9, eq','mov w1, w20','R_AARCH64_CALL26 freq_qos_update_request'):
    assert part in work,part
    work=work.split(part,1)[1]
for part in (*literal('w20',2668800),'mov w1, w20','R_AARCH64_CALL26 freq_qos_update_request'):
    assert part in work,part
    work=work.split(part,1)[1]
# Pinned Stock-117 module. Relate the packed defaults to the three sysfs getters.
text=' '.join(dump('ufs-qcom.ko','-d').split())
for key,offset in [('boost_monitor_timer_ms',0xc90),('boost_min_threshold',0xc94),
                   ('boost_max_threshold',0xc98)]:
    body=text.split('<'+key+'_show>:',1)[1].split(' ret',1)[0]
    assert f'ldr w3, [x8, #{offset:#x}]' in body
init=text.split('475c:',1)[1].split('47a8:',1)[0]
for ins in ('mov w10, #0x80','mov x9, #0x5','movk x9, #0x40, lsl #32',
            'str x9, [x8, #0xc90]','str w10, [x8, #0xc98]'):
    assert ins in init,ins
assert 'add x9, x25, #0x218' in text and 'stadd w10, [x9]' in text
desc=section('.rodata','qcom_cpucp.ko')
assert struct.unpack_from('<II',desc,0x260)==(0x100,0x104)
assert struct.unpack_from('<II',desc,0x270)==(8,1)
print('Stock-117 TX doorbell, 5 ms, 64/128 thresholds, 2496000/2668800 and 4500000 kHz OK')
