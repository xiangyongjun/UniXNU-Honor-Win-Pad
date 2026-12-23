"""Describe this RAM-only diagnostic boot set. No Apple ticket or verified-root claim."""
from pathlib import Path
import os
rev = os.environ.get('HES_REV', '88')
assert rev in ('88', '89', '90', '91', '92', '93', '94', '95', '96', '97', '98', '99', '100', '101', '102', '103', '104', '107','108','110','111','112','113','114','115','116','117','118','119','120','121','122','124','125','126','127','128','129','130','131','132','133','134','135','136','137','138','139','141','142','143','144','145','146','147','148','149','150','151','152','153','154','155','156','157','159','164','165','166','167','168','169','170','171','172','173','174','175','176','177','178','179','180','181','182','183','184','185','186','187','188','189','190','191','192','193','194','195','196','197','198','199','200','201','202','203','204','205','206','207','208','209','210','211','212','213','214','215','216','217','218','219','220','221','222','223','224','225','226','227','228','229','230','231','232','233','234','235','236','237','238','239','240','241','242','243')
import hashlib, json, plistlib, shutil, sys, tomllib
root=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root/'upstream/kits/XnuPrelink'))
from kc_image import Image
w=root/f'private/d{rev}-work'
def personalities(data):
    image=Image(data)
    s=next(s for s in image.segments if s['name']=='__PRELINK_INFO')
    info=plistlib.loads(data[s['fileoff']:s['fileoff']+s['filesize']].split(b'\0')[0])
    return {e['CFBundleIdentifier']:e['IOKitPersonalities'] for e in info['_PrelinkInfoDictionary']
            if e.get('CFBundleIdentifier') in ('com.apple.security.Image4','com.apple.security.AppleImage4')}
raw=(root/'private/d12-work/mac17j').read_bytes()
assert hashlib.sha256(raw).hexdigest()=='d1003b5143ffd88439b4d45b6017f587171cfe6855660bed05370a2ea5db9fe9'
expected=personalities(raw)
assert len(expected)==2 and personalities((w/'kernel.macho').read_bytes())==expected
print('Both original Image4 personalities match mac17j')
domain='HES-W00.RAMDiagnostic.v1'
files={n:hashlib.sha384((w/n).read_bytes()).hexdigest() for n in ('kernel.macho','root.img','trust.bin')}
manifest=json.dumps(dict(domain=domain,sha384=files),sort_keys=True,separators=(',',':')).encode()
digest=hashlib.sha384(manifest).hexdigest()
board=w/'hes'
shutil.copytree(root/'hes',board,dirs_exist_ok=True,symlinks=True)
cfg=board/'board.toml'
text=cfg.read_text().replace('HES-W00 D45',f'HES-W00 D{rev}')
if rev in ('102','103','104','107','108','110','111','112','113','114','115','116','117','118','119','120','121','122','124','125','126','127','128','129','130','131','132','133','134','135','136','137','138','139','141','142','143','144','145','146','147','148','149','150','151','152','153','154','155','156','157','159','164','165','166','167','168','169','170','171','172','173','174','175','176','177','178','179','180','181','182','183','184','185','186','187','188','189','190','191','192','193','194','195','196','197','198','199','200','201','202','203','204','205','206','207','208','209','210','211','212','213','214','215','216','217','218','219','220','221','222','223','224','225','226','227','228','229','230','231','232','233','234','235','236','237','238','239','240','241','242','243'):
    flags=['offline-mobile-graphics-load=1','offline-legacy-register=1','offline-legacy-gop=1','offline-legacy-phase=4','offline-legacy-pm=1','offline-legacy-validate=1','offline-legacy-transfer=1','offline-legacy-cpu-present=1']
    text=text.replace('"rd=md0"]','"rd=md0",'+','.join(map(json.dumps,flags))+']')
    assert all(flag in tomllib.loads(text)['payload']['kernel_args'] for flag in flags)
assert 'boot-manifest-hash' not in text and 'owner-boot-manifest-domain' not in text
if os.getenv('HES_SYSTEM_ROOT')=='1':
    import re
    pins=bytes.fromhex(''.join(re.findall(r'\\x(..)',(w/'display/PagePins.inc').read_text())))
    assert len(pins)==(61774592-57510656)//512*32
    domain="VerifiedRoot.OwnerBootSet.v1"
    data=bytearray(domain.encode()+bytes(1))
    for role,uuid in enumerate(('84581E99-85BE-4957-AC53-2947E887B3E4','6678E466-2F88-4C56-9408-DC7361BAA0BA'),1):
        data.append(role)
        data.extend(hashlib.sha384(b'UniXNU.HES.PagePins.v1'+bytes(1)+uuid.encode()+pins).digest())
    digest=hashlib.sha384(data).hexdigest()
    (w/'owner-set.bin').write_bytes(data)
text+=f'\n[adt.chosen.string]\nowner-boot-manifest-domain = "{domain}"\n[adt.chosen.bytes]\nboot-manifest-hash = "{digest}"\n'
tomllib.loads(text)
if os.getenv("HES_SYSTEM_ROOT")=="1":
    assert rev=="121" and os.getenv("HES_ACTIVE_BATCH")=="1"
    text=text.replace("af64c7edf08583b68dd562f5cd64a1139d1b116ce2c6258a6d7f07da43968b6a","002db2e6ee9000c891bad43247bfa9c55ad6d3b2ee62e6c0b9e1965e78926da6")
    text=text.replace('"rd=md0"','"offline-apfs-load=1","native-ufs-root=1"')
    text=text.replace('[payload.adt]', '[payload.adt]\nroot_match_volume_uuid = "84581E99-85BE-4957-AC53-2947E887B3E4"')
    assert 'rd=md0' not in text and 'root_match_volume_uuid' in tomllib.loads(text)['payload']['adt']
if os.getenv('HES_DATA_ROOT')=='1':
    text=text.replace('[payload.adt]', '[payload.adt]\npacked_data_ramdisk = true')
    text=text.replace('"native-ufs-root=1"', '"native-ufs-root=1","apfs-boot-shim=1","offline-key-events=1","aks=1","ethernet=1","cs-lazy=1","timebase-hz=24000000"')
    if json.loads((w/'kernel.json').read_text())['page_size']==16384:
        # Iceland's CPU presenter settings. Keep GPU handoff disabled on HES.
        text=text.replace('"cs-lazy=1",','"vsync=60","fb-half=2","offline-legacy-unit-scale=2",')
    elif os.getenv('HES_OFFLINE_OD')=='1':
        text=text.replace('"cs-lazy=1",','"cs-lazy=1","vsync=60","fb-half=2","offline-legacy-unit-scale=2",')
    assert tomllib.loads(text)['payload']['adt']['packed_data_ramdisk']
    old=tomllib.loads(text)['payload']['trust_cache_sha256'][0]
    text=text.replace(old,hashlib.sha256((w/'trust.bin').read_bytes()).hexdigest())
if os.getenv("HES_DESKTOP")=="1":
    assert rev=='121' and os.getenv("HES_DATA_ROOT")=="1"
    # XNU otherwise caps this build at CONFIG_VNODES=1024. Match sheng's
    # desktop budget on a 4 GiB window. PE_get_default reads /defaults.
    defaults = '[adt.defaults.u32]'
    assert text.count(defaults) == 1
    text=text.replace(defaults, defaults+'\n"kern.maxvnodes" = 32768')
    assert tomllib.loads(text)['adt']['defaults']['u32']['kern.maxvnodes']==32768
    text=text.replace('device:dts/hes-single.dts','device:dts/hes-edge.dts' if os.getenv('HES_EDGE')=='1' else 'device:dts/hes.dts')
    text=text.replace('"vsync=60"', '"smp=1","armcpu-spi-ipi=1","armcpu-self-ipi=1","armcpu-spi-cpu=0","hes-gpu=10","data-persist=2","vsync=60"')
    if os.getenv("HES_UFS_WIDE")=="1" and os.getenv("HES_QUIET_BOOT")=="1":
        # Collect short interrupt-mask overruns in the desktop DEVELOPMENT
        # kernel. Keep the watchdog and IRQ handler checks enabled.
        text=text.replace('"smp=1"', '"smp=1","hes-irq-trace=1","hes-preempt-trace=1"')
    if os.getenv("HES_METAL")=="1":
        text=text.replace('"hes-gpu=10","data-persist=2"', '"hes-gpu=11","gpu-metal=1","gpu-addon=1","gpu-bundle-system=0"')
        if os.getenv('HES_STORE_PROBE') == '1':
            # /System/Volumes/VM resolves to the volatile Data disk. Paging
            # into that disk would charge wired RAM for the swap files.
            text=text.replace(defaults, defaults+'\n"kern.vm_compressor" = 2')
            assert tomllib.loads(text)['adt']['defaults']['u32']['kern.vm_compressor']==2
        # Optional dyld image alignment on native 4K. Keep the hardware granule unchanged.
        if os.getenv('HES_DYLD_ALIGN16K') == '1':
            assert json.loads((w/'kernel.json').read_text())['page_size'] == 4096
            text=text.replace('"gpu-bundle-system=0"', '"gpu-bundle-system=0","dyld-align16k=1"')
    if os.getenv("HES_EDGE")=="1":
        text=text.replace('"smp=1"', '"smp=1","armcpu-edge=1"')
    assert "smp=1" in tomllib.loads(text)["payload"]["kernel_args"]
if os.getenv('HES_PERSONA_DIAG')=='1':
    # Only change the OS variant reported to userland. In the native ADT
    # builder persistent_data suppresses the implicit ephemeral-storage=1.
    # PackedRAMDisk, the RAM backend and all kernel arguments stay unchanged.
    assert all(os.getenv(k)=='1' for k in ('HES_AUTO_LOGIN','HES_DATA_ROOT','HES_DESKTOP','HES_METAL','HES_OFFLINE_OD','HES_DPU'))
    before=tomllib.loads(text)['payload']
    assert before['adt']['packed_data_ramdisk'] and 'tool' not in before['adt']
    assert not any(a.startswith('data-persist') for a in before['kernel_args'])
    assert text.count('[adt.chosen.u32]')==text.count('[payload.adt]')==1
    text=text.replace('[payload.adt]', '[payload.adt]\npersistent_data = true')
    text=text.replace('[adt.chosen.u32]', '[adt.chosen.u32]\n"ephemeral-storage" = 0')
    assert tomllib.loads(text)['payload']['kernel_args']==before['kernel_args']
if os.getenv('HES_DPU')=='1':
    assert all(os.getenv(k)=='1' for k in ('HES_HWSCHED_RENDER','HES_HWSCHED_PROBE','HES_A840_ONLY','HES_METAL','HES_DESKTOP'))
    assert text.count('"vsync=60"')==1
    text=text.replace('"vsync=60"','"vsync=60","hes-dpu=3"')
    if os.getenv('HES_ICELAND_CA')=='1':
        assert os.getenv('HES_AIR_PACK')=='1'
        text=text.replace('"vsync=60"','"vsync=60","ca-triple-buffer=1","ca-free-wakeup=1","ci-mps=0"')
if os.getenv('HES_HWSCHED_PROBE')=='1':
    assert json.loads((w/'kernel.json').read_text())['page_size']==4096
    assert text.count('"hes-gpu=11"')==1 and '"gpu-metal=1"' in text
    sched=2 if os.getenv('HES_HWSCHED_RENDER')=='1' else 1
    text=text.replace('"hes-gpu=11"', f'"hes-gpu=11","hes-hwsched={sched}"')
if os.getenv('HES_QUIET_BOOT')=='1':
    assert os.getenv('HES_DESKTOP')=='1' and text.count('"-v",')==1
    text=text.replace('"-v",','')
if os.getenv('HES_ISOLATE_DEXT')=='1':
    # XNU kIODKEnable | kIODKDisableDextLaunch. Keep signature and entitlement checks.
    assert '"dk=' not in text and text.count('"hes-gpu=11"')==1
    text=text.replace('"hes-gpu=11"', '"hes-gpu=11","dk=0x1001"')
elif os.getenv('HES_ISOLATE_DEXT')=='hid':
    assert '"dk=' not in text and text.count('"hes-gpu=11"')==1
    text=text.replace('"hes-gpu=11"', '"hes-gpu=11","hes-hid-only=1"')
if os.getenv('HES_CA_BGRA')=='1':
    # Iceland and Sheng share this QuartzCore framebuffer_pixel_format selection.
    # Keep the existing RGhA presenter if the system does not select BGRA.
    spec=tomllib.loads(text)
    assert spec['board']['os_profile']=='macos-27.3-26C5035r'
    assert os.getenv('HES_DPU')=='1' and 'text_fixups' not in spec['payload']
    bgra='dyld_shared_cache_arm64e.03,5de1134,08060037,1f2003d5'
    text=text.replace('[payload]\n','[payload]\ntext_fixups = '+json.dumps([bgra])+'\n',1)
    assert tomllib.loads(text)['payload']['text_fixups']==[bgra]
cfg.write_text(text)
(w/'ram-manifest.json').write_bytes(manifest)
