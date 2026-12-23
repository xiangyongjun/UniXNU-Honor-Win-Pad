#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
umask 077
export PATH="$PWD/private/bin:/opt/homebrew/opt/llvm/bin:$PATH"
rev=${HES_PACK_REV:-46}
[[ "$rev" =~ ^(4[6-9]|[5-8][0-9]|9[0-9]|100|101|102|103|104|107|108|110|111|112|113|114|115|116|117|118|119|120|121|122|124|125|126|127|128|129|130|131|132|133|134|135|136|137|138|139|141|142|143|144|145|146|147|148|149|150|151|152|153|154|155|156|157|159|164|165|166|167|168|169|170|171|172|173|174|175|176|177|178|179|180|181|182|183|184|185|186|187|188|189|190|191|192|193|194|195|196|197|198|199|200|201|202|203|204|205|206|207|208|209|210|211|212|213|214|215|216|217|218|219|220|221|222|223|224|225|226|227|228|229|230|231|232|233|234|235|236|237|238|239|240|241|242|243|211)$ ]]
out=private/hes-d$rev
mkdir -p "$out"
fw=private/silicium/Build/hesPkg/DEBUG_CLANGPDB/FV
work=upstream/out/hes/macos-27.3-26C5035r/hes_macos
clang --target=aarch64-none-elf -c hes/scripts/hes-shim.S -o "$out/shim.o"
ld.lld --image-base=0 -Ttext=0 --oformat=binary "$out/shim.o" -o "$out/shim.bin"
python3.14 - "$out" <<'PY'
import sys
from pathlib import Path
rev=Path(sys.argv[1]).name.removeprefix('hes-d')
d=Path('private/d'+(rev if int(rev) >= 48 else '45')+'-work/packed').read_bytes()
assert d.startswith(b'HESLZMA1') and len(d)<=0x2600000
(Path(sys.argv[1])/'packed.pad').write_bytes(d.ljust(0x2600000,bytes(1)))
PY
dd if="$fw/SILICIUM_UEFI.fd" of="$out/fd.prefix" bs=1048576 count=1
cat "$out/shim.bin" "$out/fd.prefix" "$out/packed.pad" > "$out/Image"
python3.14 private/silicium/Resources/Scripts/mkbootimg.py --header_version 4 --kernel "$out/Image" --output "$out/candidate.tmp"
python3.14 - "$out" "$fw" "$work" <<'PY'
import os,sys,struct,subprocess,hashlib
from pathlib import Path
o,f,w=map(Path,sys.argv[1:])
assert b"D46 VER %x CAP" in (f.parent/"AARCH64/hesPkg/DarwinBoot/DarwinBoot/OUTPUT/DarwinBoot.efi").read_bytes()
b=(o/'candidate.tmp').read_bytes()
assert b[1580:1584]==(4096).to_bytes(4,"little") and b[-4096:]==bytes(4096)
b=b[:1580]+bytes(4)+b[1584:-4096]
(o/"candidate.tmp").write_bytes(b)
assert int.from_bytes(b[4112:4120],'little') == len(b)-4096
if os.environ.get('HES_OFFLINE_OD')=='1':
 import lzma
 loader=(f.parent/'AARCH64/DarwinBoot.efi').read_bytes()
 prefix=b[8192:0x102000]
 header=b'\x5d\x00\x00\x00\x01'+(8+(f/'FVMAIN.Fv').stat().st_size).to_bytes(8,'little')
 assert prefix.count(header)==1
 volume=lzma.decompress(prefix[prefix.index(header):],format=lzma.FORMAT_ALONE)
 assert volume[8:]==(f/'FVMAIN.Fv').read_bytes() and volume.count(loader)==1
 assert '#define BLOCK_SIZE   SIZE_32MB' in Path('private/silicium/Platforms/Honor/hesPkg/DarwinBoot/DarwinBoot.c').read_text()
 print('Embedded DarwinBoot matches firmware build with 32 MiB alignment',hashlib.sha256(loader).hexdigest())
assert b[:8]==b'ANDROID!' and len(b)==0x2702000 and len(b)<(Path('private/boot-input/boot_a.img').stat().st_size)
assert struct.unpack_from('<4I',b,8)==(0x2701000,0,0,1584)
assert struct.unpack_from('<I',b,40)==(4,) and b[4152:4156]==b'ARMd'
assert b[4096:]==(o/'Image').read_bytes()
assert b[8192:0x102000]+bytes([255])*0x200000==(f/'SILICIUM_UEFI.fd').read_bytes()
assert b[0x102000:]==(o/'packed.pad').read_bytes()
assert b[:4160]==Path('private/hes-d11/hes-w00-d11-debug-v4.img').read_bytes()[:4160]
sys.path.insert(0,'hes/scripts')
import hes_lzma as ramdisk
ramdisk.decode(o/'packed.pad',o/'decoded.img')
fat=(o/'decoded.img').read_bytes()
assert fat==(w/'payload/payload.img').read_bytes()
bps,spc,reserved,copies=struct.unpack_from('<HBHB',fat,11)
sectors,spf=struct.unpack_from('<II',fat,32)
assert bps==512 and sectors*bps==len(fat) and spc and not spc&(spc-1)
assert fat[510:512]==b'\x55\xaa' and fat[22:24]==bytes(2) and copies and spf
clusters=(sectors-reserved-copies*spf)//spc
assert clusters>=0xfff5 and (clusters+2)*4<=spf*bps,clusters
print('FAT32 clusters',clusters)
for guid in ['1B64AF87','75CA63AD','9B665204','29B950CF','DCFD1E6D','6B38F7B4']:
 assert guid in (f/'FVMAIN.Fv.txt').read_text().upper(),guid
def get(path):return subprocess.check_output(['mtype','-i',str(o/'decoded.img'),'::EFI/UniXNU/'+path])
import hmac,json
sys.path.insert(0,'upstream/kits/XnuPrelink')
from kc_image import Image
k=get('Payloads/kernel.macho')
rev=o.name.removeprefix('hes-d') if int(o.name.removeprefix('hes-d')) >= 48 else '45'
d=Path('private/d'+rev+'-work')
report=json.loads((d/'kernel.json').read_text())
assert k==(d/'kernel.macho').read_bytes() and hashlib.sha256(k).hexdigest()==report['candidate_sha256']
assert report['mapping_complete'] and not report['missing'] and not report['stubbed']
assert b'MD0 FOUND - START STORAGE' in k and b'HFS START OK' in k
root=Image(k)
assert root.kind==12
missing_entries={n for n in report['closure'] if n not in root.entries and not n.startswith('com.apple.kpi.')}
if missing_entries:
 # Codeless bundles live only in the prelink plist. Verify against the original cache.
 import plistlib
 def bundle(data,name):
  image=Image(data)
  assert name not in image.entries
  sec,=[s for s in image.sections if s['segment']=='__PRELINK_INFO' and s['name']=='__info']
  start=image.offset(sec['va'],sec['size'])
  info=plistlib.loads(data[start:start+sec['size']].split(bytes(1),1)[0])
  entry,=[e for e in info['_PrelinkInfoDictionary'] if e['CFBundleIdentifier']==name]
  assert entry.get('_CodelessKextBundlePath') and not entry.get('CFBundleExecutable')
  return entry
 original=Path('private/d12-work/mac17j').read_bytes()
 for name in missing_entries:
  expected=bundle(original,name)
  if name in report['personalities_dropped']:expected.pop('IOKitPersonalities')
  personalities=expected.get('IOKitPersonalities',{})
  for key,item in list(personalities.items()):
   target=isinstance(item,dict) and (item.get('CFBundleIdentifierKernel') or item.get('CFBundleIdentifier'))
   if isinstance(target,str) and target not in report['closure'] and target!='com.apple.kernel' and not target.startswith('com.apple.kpi.'):
    del personalities[key]
  assert bundle(k,name)==expected,name
  print('Codeless metadata verified',name)
for n in ['com.apple.security.AppleImage4','com.apple.driver.AppleMobileFileIntegrity','com.apple.kext.CoreTrust']:assert n in root.entries
for name in ['com.apple.kernel','com.apple.kec.corecrypto']:
 s=Image(k,root.entries[name][1]).sections
 def read(sec):
  i=root.offset(sec['va'],sec['size'])
  return k[i:i+sec['size']]
 code,=[read(x) for x in s if x['segment']=='__TEXT_EXEC' and x['name']=='__text']
 seal,=[read(x) for x in s if x['name']=='__fips_hmacs']
 assert hmac.digest(bytes(1),code,'sha256')==seal,name
 print(name,'HMAC OK')
config=get('unixnu.toml')
assert ('HONOR HES-W00 D'+rev).encode() in config and b'use_contiguous_hint=0' in config
import os
if os.getenv("HES_SYSTEM_ROOT")=="1":
 assert b'rd=md0' not in config and b'offline-apfs-load=1' in config and b'native-ufs-root=1' in config
 assert 'com.apple.filesystems.apfs' in root.entries
 base=Path('private/d105-work/system-trust.bin').read_bytes()
 assert hashlib.sha256(base).hexdigest()=='002db2e6ee9000c891bad43247bfa9c55ad6d3b2ee62e6c0b9e1965e78926da6'
 if os.getenv('HES_DATA_ROOT')=='1':
  assert 'com.apple.security.sandbox' in root.entries
  assert 'com.apple.iokit.EndpointSecurity' in root.entries
  addon=get('Payloads/kernel.macho.gpuaddon')
  assert addon==(d/'bootshim.bin').read_bytes() and b'bootshim/apfs_boot_util' in addon and b'apfs-boot-shim=1' in config
  trust=(d/'trust.bin').read_bytes()
  n=struct.unpack_from('<I',base)[0]
  count=2 if b'gpu-metal=1' in config else 1
  assert struct.unpack_from('<I',trust)[0]==n+1 and trust[8+4*n:-(24+24*count)]==base[4+4*n:]
  assert struct.unpack_from('<I',trust,len(trust)-24*count-4)[0]==count
 else:
  assert (d/'trust.bin').read_bytes()==base
else:
 assert b'rd=md0' in config
assert b'initrd = "Payloads/scratch-data.img"' in config
assert 'com.apple.iokit.IOStorageFamily' in root.entries
assert 'com.apple.filesystems.hfs.kext' in root.entries
assert b'PID 1 USER GETPID RECEIVED' in k and b'PID 1 EXEC ERRNO' in k
assert b'IN %u %u %s' in k and b'OUT %u ERR %d %s' in k
assert all(m in k for m in (b'MIB %d %d LEN',b'HANDLER %s',b'LOOKUP %s',b'HANDLER RETURN'))
assert b'AES KAT %u IO' in k and b'NativeAESSoftwareKeysOnly' in k
assert all(m in k for m in (b'IMG4 LOAD',b'IMG4 REQUEST MATCH',b'IMG4 START ENTER',b'IMG4 WAIT'))
assert b'IMAGE4 START ENTER' in k and b'IMAGE4 LOAD %X START' in k
assert b'USER VA MIN MAX' in k and b'KERN VA MIN MAX' in k
assert b'MISS %u %u' in k
assert b'CHILD TEST' in k
assert b'FAULT PC' in k and b'ESR %016llX FAR' in k
assert b'FIRST CALLER FLAGS' in k
assert all(tag in k for tag in (b'TARGET %d', b'DYLD %d', b'MACH LOAD %d'))
assert all(t in k for t in (b'PID2 EXIT',b'GUARD ERR',b'JOB OPEN'))
assert b'FIRST SPAWN ERR' in k
assert b'FORK RESULT' in k and b'ABRT FROM' in k
assert b'PID1 SAMPLE' in k
assert b'PID1 ABORT NS' in k
assert b'PID1 KILL NS' in k and b'PID1 MACH LOAD RESULT' in k
assert all(m in k for m in (b'PID1 MAC RC', b'PID1 RETURN', b'PID1 MACH %u TRAP', b'PID1 BSD'))
disk=get('Payloads/scratch-data.img')
assert get('Payloads/kernel.macho.trustcache')==(d/'trust.bin').read_bytes()
assert b'TrustCache'.ljust(32,bytes(1)) in get('Payloads/kernel.macho.adt')
if os.getenv('HES_DATA_ROOT')=='1':
 assert disk==(d/'root.img').read_bytes()
 if os.getenv('HES_OFFLINE_OD')=='1' or json.loads((d/'kernel.json').read_text())['page_size']==16384:
  odseed=Path('private/hes16/data-hes-quiet.dbr' if os.getenv('HES_DOCK_VISIBLE')=='1' else 'private/hes16/data-hes-awake.dbr' if os.getenv('HES_DESKTOP_AWAKE')=='1' else 'private/hes16/data-hes-login.dbr' if os.getenv('HES_AUTO_LOGIN')=='1' else 'private/hes16/data-od.dbr')
  assert disk==odseed.read_bytes()
  assert hashlib.sha256(disk).hexdigest()==odseed.with_suffix('.sha256').read_text().strip()
 else:
  assert hashlib.sha256(disk).hexdigest()=='0168c850997c80ac865352b82f11b19509659c92cfd54958c630d0e001c56177'
 assert b'PackedRAMDisk'.ljust(32,bytes(1)) in get('Payloads/kernel.macho.adt')
else:
 for path in ['stage/sbin/launchd','stage/usr/lib/dyld','stage/usr/lib/libSystem.B.dylib']:
  assert (d/path).read_bytes() in disk
 assert all((d/p).read_bytes() in disk for p in ['stage/usr/libexec/rc.temporaryDataVolume','stage/bin/echo','stage/usr/libexec/xpcproxy','job.plist'])
 assert disk==(d/'root.img').read_bytes() and disk[1024:1026]==disk[-1024:-1022]==b'H+'
 assert b'RAMDisk'.ljust(32,bytes(1)) in get('Payloads/kernel.macho.adt')
adt=get('Payloads/kernel.macho.adt')
manifest=(d/'ram-manifest.json').read_bytes()
if os.getenv("HES_SYSTEM_ROOT")=="1":
 owner=(d/'owner-set.bin').read_bytes()
 assert owner.startswith(b'VerifiedRoot.OwnerBootSet.v1\0')
 for key,val in [('owner-boot-manifest-domain',b'VerifiedRoot.OwnerBootSet.v1\0'),('boot-manifest-hash',hashlib.sha384(owner).digest())]:
  field=key.encode().ljust(32,bytes(1))
  assert adt.count(field)==1 and field+struct.pack('<I',len(val))+val in adt
 assert b'root-matching' in adt and b'<string>84581E99-85BE-4957-AC53-2947E887B3E4</string>' in adt
else:
 for key,val in [('owner-boot-manifest-domain',b'HES-W00.RAMDiagnostic.v1'+bytes(1)),('boot-manifest-hash',hashlib.sha384(manifest).digest())]:
  field=key.encode().ljust(32,bytes(1))
  assert adt.count(field)==1 and field+struct.pack('<I',len(val))+val in adt
assert json.loads(manifest)['sha384']=={n:hashlib.sha384(data).hexdigest() for n,data in [('kernel.macho',k),('root.img',disk),('trust.bin',get('Payloads/kernel.macho.trustcache'))]}
assert (b'D47 RUN' in (f.parent/'AARCH64/hesPkg/DarwinBoot/DarwinBoot/OUTPUT/DarwinBoot.efi').read_bytes()) == (int(o.name.removeprefix('hes-d')) >= 47)
name=o.name.replace('hes-', 'hes-w00-')+'-debug-v4.img'
(o/'candidate.tmp').replace(o/name)
(o/'SHA256SUMS').write_text(hashlib.sha256(b).hexdigest()+'  '+name+'\n')
print(len(b),hashlib.sha256(b).hexdigest())
PY
