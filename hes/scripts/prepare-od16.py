"""Offline HES Data copy. Preserve original APFS UUID and all existing accounts."""
import sys,struct,hashlib,subprocess as sp,plistlib,runpy,tempfile,os
from pathlib import Path
from contextlib import contextmanager
if not __debug__:raise SystemExit('requires assertions')
root=Path(__file__).resolve().parents[2]
os.chdir(root)
sys.path.insert(0,'upstream/drivers/DarwinBoot/Test')
sys.path.insert(0,'upstream/scripts')
import packed_ramdisk as d
fletcher=runpy.run_path('upstream/scripts/make-macos-data-seed.py')['fletcher64']
os.umask(0o077)
out=root/'private/hes16/data-od.dbr'

@contextmanager
def mount(path,opts,base=None):
 if base is None:base=path.parent
 m=base/'mnt'
 m.mkdir(exist_ok=True)
 disks=plistlib.loads(sp.check_output(['hdiutil','attach','-nobrowse','-plist','-mountpoint',str(m),*opts,str(path)]))['system-entities']
 try:
  assert os.path.ismount(m)
  yield m
 finally:sp.run(['hdiutil','detach',disks[0]['dev-entry']],check=True)

def owners(raw,ids,home_ids=()):
 # Only explicitly tracked inodes in a disposable, unmounted copy.
 found=set()
 with raw.open('r+b',buffering=0) as f:
  for lo,hi in d.data_ranges(f,raw.stat().st_size):
   for off in range(lo,hi,4096):
    f.seek(off)
    b=bytearray(f.read(4096))
    if b[24:26]!=b'\x03\x00' or b[28:30]!=b'\x0e\x00':continue
    flags,level,n,to,tl=struct.unpack_from('<HHIHH',b,32)
    if level or flags!=2:continue
    changed=False
    for i in range(n):
     ko,kl,vo,vl=struct.unpack_from('<HHHH',b,56+to+i*8)
     key=struct.unpack_from('<Q',b,56+to+tl+ko)[0]
     ino=key&((1<<60)-1)
     if key>>60!=3 or ino not in ids:continue
     name,parent,mode=ids[ino]
     v=4096-vo
     assert kl==8 and 56+to+tl<v and 92<=vl<=vo
     assert struct.unpack_from('<QQ',b,v)==(parent,ino)
     assert name.encode()+b'\0' in b[v+92:v+vl]
     uid,gid,actual=struct.unpack_from('<IIH',b,v+72)
     assert actual==mode and (uid,gid) in [(99,99),(0,0)],(name,oct(actual),oct(mode),uid,gid)
     if not changed:assert fletcher(b[8:])==b[:8]
     struct.pack_into('<II',b,v+72,*((501,20) if ino in home_ids else (0,0)))
     found.add(ino)
     changed=True
    if changed:
     b[:8]=fletcher(b[8:])
     f.seek(off);f.write(b)
 assert found==set(ids)
def expand(path,raw):
 logical,extents=d.regions(path.read_bytes())
 assert logical==1<<34
 with raw.open('xb') as f:
  f.truncate(logical)
  for off,buf in extents:f.seek(off);f.write(buf)
if __name__=='__main__':
 assert not out.exists()
 with tempfile.TemporaryDirectory(dir=out.parent) as t:
  base=Path(t)
  with mount(Path(Path('private/hes-data/location').read_text().strip())/'OS.dmg',['-readonly'],base) as m:
   blob=(m/'System/Library/OpenDirectory/Configurations/Search.plist').read_bytes()
   assert hashlib.sha256(blob).hexdigest()=='5bf8e06856d538becc769da0d4741c88c6406c1ea72d737e147729f1096613a4'
  raw=base/'data.raw'
  source=Path('private/hes-data/data.dbr')
  assert hashlib.sha256(source.read_bytes()).hexdigest()=='0168c850997c80ac865352b82f11b19509659c92cfd54958c630d0e001c56177'
  expand(source,raw)
  opts=['-imagekey','diskimage-class=CRawDiskImage','-owners']
  path=Path('Library/Preferences/OpenDirectory/Configurations/Search.plist')
  with mount(raw,opts+['off']) as m:
   dest=m/path
   assert dest.resolve()==dest and not dest.parent.parent.exists()
   dest.parent.mkdir(parents=True)
   dest.write_bytes(blob)
   ids={}
   for p in (dest.parent.parent,dest.parent,dest):
    p.chmod(0o755 if p.is_dir() else 0o600)
    st=p.stat()
    ids[st.st_ino]=(p.name,p.parent.stat().st_ino,st.st_mode)
  owners(raw,ids)
  candidate=base/'candidate.dbr'
  d.pack(raw,candidate)
  copy=base/'check.raw'
  expand(candidate,copy)
  with mount(copy,opts+['on','-readonly']) as m:
   info=plistlib.loads(sp.check_output(['diskutil','info','-plist',m]))
   assert info['GlobalPermissionsEnabled']
   assert info['VolumeUUID'].upper()==Path('private/hes-data/uuid').read_text().strip().upper()
   for p in ((m/path).parent.parent,(m/path).parent,m/path):
    st=p.stat()
    assert (st.st_uid,st.st_gid)==(0,0) and st.st_mode==ids[st.st_ino][2]
   assert (m/'private/var/db/dslocal/nodes/Default').is_dir()
  with mount(copy,opts+['off','-readonly']) as m:
   assert (m/path).read_bytes()==blob
  out.with_suffix('.sha256').write_text(hashlib.sha256(candidate.read_bytes()).hexdigest()+'\n')
  os.link(candidate,out)
  print('OD seed verified',out,hashlib.sha256(out.read_bytes()).hexdigest())
