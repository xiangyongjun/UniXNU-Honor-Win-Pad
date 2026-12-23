"""Check a fresh exit-record build against its still-current generated firmware."""
from pathlib import Path
import hashlib,sys,struct
root=Path(__file__).resolve().parents[2]
w=Path(sys.argv[1]).resolve()
assert not sys.flags.optimize and (w/'status').read_text().strip()=='verified'
fw=root/'private/silicium'
src=(fw/'Platforms/Honor/hesPkg/DarwinBoot/DarwinBoot.c').read_text()
before=(root/'hes/scripts/exit_record.inc').read_text()
after=(root/'hes/scripts/exit_commit.inc').read_text()
assert src.count(before)==src.count(after)==1
assert before+'    Status = gBS->ExitBootServices (mImage, Key);\n    if (!EFI_ERROR (Status)) {\n'+after in src
d=w/'d121-work'
k=(d/'kernel.macho').read_bytes()
raw=(root/'hes/scripts/raw_queues.inc').read_text()
runtime=(root/'hes/scripts/runtime_overlap.inc').read_text()
assert src.count(runtime)==1 and src.index(raw)<src.index(runtime)<src.index(before)
counts=(root/'hes/scripts/block_count.inc').read_text()
for part in ['block_identity.inc','block_volume.inc','ufs_opens.inc','ufs_paths.inc','loaded_images.inc']:
    fragment=(root/'hes/scripts'/part).read_text()
    assert src.count(fragment)==1 and src.index(fragment)<src.index(counts)
assert src.count(counts)==1 and src.index(counts)<src.index(raw)
assert src.count(raw)==1 and src.rindex('gBS->GetMemoryMap') < src.index(raw) < src.rindex('DarwinDescribeInputs') < src.index(before)
assert b'HES UFS CPU-only NOP+USB isolation mask %x' in k
assert b'HES UFS block identity %x' in k
assert b'HES UFS EXIT delta %x' in k and b'passive UFS E%u' in k
assert '#define HES_EXIT_RECORD 1' in (d/'display/HesProbe.cpp').read_text()
o=w/'hes-d121'
img=(o/'hes-w00-d121-debug-v4.img').read_bytes()
sha=lambda b:hashlib.sha256(b).hexdigest()
assert sha(img)==(o/'SHA256SUMS').read_text().split()[0]
assert len(img)==0x2702000 and img[:8]==b'ANDROID!'
assert struct.unpack_from('<4I',img,8)==(len(img)-4096,0,0,1584)
assert struct.unpack_from('<I',img,40)==(4,)
fd=(fw/'Build/hesPkg/DEBUG_CLANGPDB/FV/SILICIUM_UEFI.fd').read_bytes()
assert img[4096:]==(o/'shim.bin').read_bytes()+fd[:1048576]+(d/'packed').read_bytes().ljust(0x2600000,b'\0')
stock=(root/'private/boot-input/boot_a.img').read_bytes()
assert len(stock)>len(img) and sha(stock)=='565f1e43e9f817e3bb07a5c7629ba286c021d658ed8cdb2535ddc464c01c98b2'
# Compare the embedded reference with the current FV, not stale build directories.
from uuid import UUID
fv_list=(fw/'Build/hesPkg/DEBUG_CLANGPDB/FV/FVMAIN.Fv.txt').read_text()
ids=sorted(UUID(line.split()[1]) for line in fv_list.splitlines() if line.startswith('0x'))
assert ids
reference=''.join('    {'+', '.join('0x%02x'%x for x in g.bytes_le)+'}, // '+str(g)+'\n' for g in ids)
assert 'KnownFiles[][16] = {\n'+reference+'  };' in src
print('FVMAIN reference checked',len(ids))
out=w/'release'
out.mkdir(mode=0o700,exist_ok=True)
active=b'HES ACTIVE UFS batch stage' in k
assert active == w.name.startswith('ufs-active.') == ('#define HES_ACTIVE_BATCH 1' in (d/'display/HesProbe.cpp').read_text())
if active:
    assert '#define HES_RANGE_MIN 0xBD220000ULL' in src
name='HES-W00-D121-UFS-'+('ACTIVE-' if active else 'exit-')+sha(img)[:8]+'.img'
(out/name).write_bytes(img)
(out/'SHA256SUMS').write_text(sha(img)+'  '+name+'\n')
print(name,len(img),sha(img))
