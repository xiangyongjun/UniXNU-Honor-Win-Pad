"""Compare HES display DT resources with Iceland's assumptions, offline only."""
from pathlib import Path
import re
import subprocess
import sys

root = Path(__file__).resolve().parents[2]
mdp = '/soc/qcom,mdss_mdp@9800000'

def read(node, key, kind='x'):
    words = subprocess.check_output(['fdtget', '-t', kind, str(dtb), node, key], text=True).split()
    return [int(x, 16) for x in words] if kind == 'x' else words

def blocks(prefix):
    offsets = read(mdp, 'qcom,sde-' + prefix + '-off')
    types = read(mdp, 'qcom,sde-' + prefix + '-type', 's')
    if len(set(offsets)) != len(offsets) or not all(0 <= off < size for off in offsets):
        raise ValueError(prefix + ' invalid block offsets')
    if len(types) != len(offsets):
        raise ValueError(prefix + " block count mismatch")
    return list(zip(types, offsets))

def const(name):
    match = re.search(r'\b'+name+r'\s*=\s*(0x[\da-fA-F]+|\d+)[uUlL]*;', source)
    if not match:
        raise ValueError(name)
    return int(match[1], 0)

if __name__ == '__main__':
    dtb = Path(sys.argv[1]) if len(sys.argv)>1 else root/'private/live.dtb'
    source = (root/'iceland/package/IcelandDpuDirect.cpp').read_text()
    index = read(mdp, 'reg-names', 's').index('mdp_phys')
    hi, lo, shi, slo = read(mdp, 'reg')[4*index:4*index+4]
    base, size = (hi<<32)|lo, (shi<<32)|slo
    interfaces = blocks('intf')
    dsi = [off for kind, off in interfaces if kind == 'dsi']
    vig = [off for kind, off in blocks('sspp') if kind == 'vig']
    phandle, sid, mask = read('/soc/qcom,smmu_sde_unsec_cb','iommus')
    if [phandle] != read('/soc/apps-smmu@15000000','phandle'):
        raise ValueError('Unexpected display IOMMU')
    print(f'MDSS {base:#x} size={size:#x}, nonsecure SID={sid:#x} mask={mask:#x}')
    print('HES DSI offsets', *map(hex,dsi))
    print('HES VIG block offsets', *map(hex,vig))
    if base != const('kMdssPa') or sid != const('kDisplaySid') or not dsi:
        raise ValueError('Unexpected controller or display SID')
    legacy = [const('kIntf1Off')+i*const('kIntfStep') for i in range(const('kIntfCount'))]
    print('Iceland refresh candidates on HES', *(f'{x:#x}={dict((o,t) for t,o in interfaces).get(x,"unknown")}' for x in legacy))
    print('DSI omitted by Iceland', *map(hex,sorted(set(dsi)-set(legacy))))
    print('DT describes available blocks only. Active scanout, routing and timing require live evidence.')
    panel=mdp+'/qcom,mdss_dsi_260_494_8p4_dphy_cmd_ver_002'
    def expect(node, key, expected):
        if read(node,key,'s' if isinstance(expected,str) else 'x') != (expected.split() if isinstance(expected,str) else expected):
            raise ValueError(f'HES mismatch {node} {key}')
    expect('/rootparam','qcom,product_name','HES-W00')
    model='260_494 8p4 1440 x 2304 project_HD224 ver_002'
    expect(panel,'qcom,mdss-dsi-lcd-model',model)
    if (root/'private/display-storage.txt').read_text().splitlines()[0]!=model:
        raise ValueError('panel identity differs from original HES unit')
    expect(panel,'qcom,mdss-dsi-panel-type','dsi_cmd_mode')
    expect('/soc/apps-smmu@15000000','reg',[0,0x15000000,0,0x100000])
    source=(root/'hes/display/HesDpu.cpp').read_text()
    if (base,size,sid,mask,dsi,vig,read(mdp,'qcom,sde-ctl-off')[0]) != (
        const('kMdssPa'),0x1c8800,const('kDisplaySid'),2,[0x18f000,0x190000],[0x2c000,0x35000,0x3e000,0x47000],0x20000):
        raise ValueError('HES MDSS layout')
    rates=[]
    for i in range(6):
        timing=panel+'/qcom,mdss-dsi-display-timings/timing@'+str(i)
        expect(timing,'qcom,display-topology',[2,2,1])
        for key,value in [('dsi-panel-width',1440),('dsi-panel-height',2304),('dsc-slice-width',720),
                          ('dsc-slice-height',16),('dsc-bit-per-component',10),('dsc-bit-per-pixel',8)]:
            expect(timing,'qcom,mdss-'+key,[value])
        rates.extend(read(timing,'qcom,mdss-dsi-panel-framerate'))
    if sorted(rates)!=[60,90,120,165,185,240]:raise ValueError('HES panel rates')
    print('HES-W00 HD224 ver_002 command mode, DSC 720x16 x2, single DSI, Hz',sorted(rates))
    # Decode the stock linear AB4H record. The offsets below are specific to
    # this exact module, not to other releases with similar symbol names.
    import hashlib,struct
    for i in range(2):
        for func in ('csc','gc','igc','unmult'):
            expect(mdp+'/qcom,sde-sspp-vig-blocks/vcm@'+str(i),
                   'qcom,sde-fp16-'+func,[0x1150+i*0x2000,0x10000])
    ko=(root/'private/hes-android/msm_drm.ko').read_bytes()
    if hashlib.sha256(ko).hexdigest()!='86caa0a2822cc3628d148a3024f3b505e2a6a26623f016d1afb922e5acde9f82':
        raise ValueError('Unexpected stock display module, recheck SSPP v1 fields')
    shoff=struct.unpack_from('<Q',ko,40)[0]
    entsize,count,idx=struct.unpack_from('<HHH',ko,58)
    def section(i):
        return struct.unpack_from('<IIQQQQ',ko,shoff+entsize*i)
    names=section(idx)[4]
    off,sz=next(section(i)[4:] for i in range(count)
                if ko.startswith(b'.rodata\0',names+section(i)[0]))
    ro=ko[off:off+sz]
    record=ro[0xcb70:0xcba0]
    if record[:4]!=b'AB4H' or ro[0xac58:0xac68]!=b'AB4H'+bytes(12) or record[23]!=8 or record[28:36]!=bytes.fromhex('0000000010000000'):
        raise ValueError('stock linear FP16 record mismatch')
    # sde_hw_sspp_setup_format_v1 0x143880..0x14391c, interleaved RGB.
    fmt=(sum(record[12+j]<<(2*j) for j in range(4)) | record[24]<<8 |
         (record[23]-1)<<9 | (record[22]-1)<<12 | record[21]<<17 | record[20]<<18)
    unpack=struct.unpack_from('<I',record,8)[0]
    source=(root/'hes/display/HesDpuPolicy.h').read_text().replace(',HalfUnpack',';HalfUnpack')
    if (fmt,unpack)!=(const('HalfFormat'),const('HalfUnpack')):
        raise ValueError('stock FP16 encoding differs from HES driver')
    print(f'Stock VIG linear AB4H format={fmt:#x} unpack={unpack:#010x} pitch={1440*record[23]}')
