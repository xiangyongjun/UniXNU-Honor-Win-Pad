"""Optional HES one-hour display sleep diagnostic. Only edit an offline copy."""
from pathlib import Path
import runpy,hashlib,os,plistlib,tempfile
if not __debug__:raise SystemExit('requires assertions')
h=runpy.run_path(str(Path(__file__).with_name('prepare-od16.py')))
source=h['out'].with_name('data-hes-login.dbr')
target=source.with_name('data-hes-awake.dbr')
assert hashlib.sha256(source.read_bytes()).hexdigest()==source.with_suffix('.sha256').read_text().strip()
opts=['-imagekey','diskimage-class=CRawDiskImage','-owners']
rel=Path('Library/LaunchDaemons/local.hes.desktop-awake.plist')
job=dict(Label='local.hes.desktop-awake',RunAtLoad=True,
         ProgramArguments=['/usr/bin/caffeinate','-d','-i','-t','3600'])
with tempfile.TemporaryDirectory(dir=source.parent) as tmp:
    base=Path(tmp)
    with h['mount'](Path(Path('private/hes-data/location').read_text().strip())/'OS.dmg',['-readonly'],base) as m:
        assert b'[-t timeout]' in (m/'usr/bin/caffeinate').read_bytes()
    raw=base/'copy.raw'
    h['expand'](source,raw)
    with h['mount'](raw,opts+['off']) as m:
        f=m/rel
        assert f.resolve()==f
        with f.open('xb') as out:plistlib.dump(job,out)
        f.chmod(0o644)
        st=f.stat()
        ids={st.st_ino:(f.name,f.parent.stat().st_ino,st.st_mode)}
    h['owners'](raw,ids)
    candidate=base/'candidate.dbr'
    h['d'].pack(raw,candidate)
    check=base/'verify.raw'
    h['expand'](candidate,check)
    with h['mount'](check,opts+['on','-readonly']) as m:
        f=m/rel
        assert plistlib.loads(f.read_bytes())==job
        st=f.stat()
        assert (st.st_uid,st.st_gid,st.st_mode&0o777)==(0,0,0o644)
        assert f.parent.stat().st_uid==0 and not f.parent.stat().st_mode&0o022
    digest=hashlib.sha256(candidate.read_bytes()).hexdigest()
    assert not target.exists()
    os.link(candidate,target)
    target.with_suffix('.sha256').write_text(digest+'\n')
    print('Verified timed display assertion daemon')
