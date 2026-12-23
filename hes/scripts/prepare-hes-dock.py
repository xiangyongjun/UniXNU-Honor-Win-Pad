"""Set Dock and Spotlight preferences in the disposable desktop seed."""
from pathlib import Path
import hashlib, os, plistlib, runpy, tempfile
h=runpy.run_path(str(Path(__file__).with_name('prepare-od16.py')))
source=h['out'].with_name('data-hes-awake.dbr')
target=source.with_name('data-hes-quiet.dbr')
rel=Path('Users/hes/Library/Preferences/com.apple.dock.plist')
settings={'autohide':False,'orientation':'bottom','tilesize':64,'magnification':False,
          'launchanim':False,'show-recents':False}
opts=['-imagekey','diskimage-class=CRawDiskImage','-owners']
if __name__=='__main__':
    if not __debug__: raise SystemExit("requires assertions")
    runtime=runpy.run_path(str(h['root']/'upstream/scripts/build-boot-runtime.py'))
    job=runtime['spotlight_off_job']()
    args=job['ProgramArguments']
    assert args[-1].count('mdutil -a -i off')==1
    args[-1]=args[-1].replace('mdutil -a -i off','mdutil -i off /')
    daemon=Path('Library/LaunchDaemons/org.unixnu.spotlight-off.plist')
    assert hashlib.sha256(source.read_bytes()).hexdigest()==source.with_suffix('.sha256').read_text().strip()
    with tempfile.TemporaryDirectory(dir=source.parent) as tmp:
        raw=Path(tmp)/'copy.raw'
        h['expand'](source,raw)
        with h['mount'](raw,opts+['off']) as m:
            f=m/rel
            assert f.resolve()==f and f.parent.is_dir()
            with f.open('xb') as out:plistlib.dump(settings,out,fmt=plistlib.FMT_BINARY)
            f.chmod(0o600)
            st=f.stat()
            ids={st.st_ino:(f.name,f.parent.stat().st_ino,st.st_mode)}
            home=set(ids)
            j=m/daemon
            assert j.resolve()==j and j.parent.is_dir()
            with j.open('xb') as stream: plistlib.dump(job,stream)
            j.chmod(0o644)
            st=j.stat()
            ids[st.st_ino]=(j.name,j.parent.stat().st_ino,st.st_mode)
        h['owners'](raw,ids,home)
        candidate=Path(tmp)/'dock.dbr'
        h['d'].pack(raw,candidate)
        check=Path(tmp)/'verify.raw'
        h['expand'](candidate,check)
        with h['mount'](check,opts+['on','-readonly']) as m:
            f=m/rel
            assert plistlib.loads(f.read_bytes())==settings
            st=f.stat()
            assert (st.st_uid,st.st_gid,st.st_mode&0o777)==(501,20,0o600)
            j=m/daemon
            assert j.resolve()==j and plistlib.loads(j.read_bytes())==job
            st=j.stat()
            assert (st.st_uid,st.st_gid,st.st_mode&0o777)==(0,0,0o644)
        digest=hashlib.sha256(candidate.read_bytes()).hexdigest()
        os.link(candidate,target)
        target.with_suffix('.sha256').write_text(digest+'\n')
        print('Dock preferences verified for user 501, original seed unchanged')
