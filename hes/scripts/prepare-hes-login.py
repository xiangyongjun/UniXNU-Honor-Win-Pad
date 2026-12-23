"""Create a separate, volatile HES standard-user seed. Never edit the base seed."""
import hashlib, os, plistlib, runpy, secrets, subprocess, tempfile, uuid
from pathlib import Path
if not __debug__: raise SystemExit('requires assertions')
helper=runpy.run_path(str(Path(__file__).with_name('prepare-od16.py')))
mount=helper['mount']
up=runpy.run_path('upstream/scripts/make-macos-data-seed.py')
original=helper['out']
assert hashlib.sha256(original.read_bytes()).hexdigest()=='265ef59a56e8d4a09c14a450bbfc3ce043301106bed1979d49bfbf90502b36b2'
out=original.with_name('data-hes-login.dbr')
secret=out.with_suffix('.password')
assert not any(p.exists() for p in (out,secret,out.with_suffix('.sha256')))
password=secrets.token_urlsafe(18)
uid='501'
guid=str(uuid.uuid4()).upper()
salt=os.urandom(32)
shadow=plistlib.dumps({'SALTED-SHA512-PBKDF2':dict(salt=salt,iterations=50000,entropy=hashlib.pbkdf2_hmac('sha512',password.encode(),salt,50000,128))},fmt=plistlib.FMT_BINARY)
record=dict(name=['hes'],realname=['hes'],uid=[uid],gid=['20'],home=['/Users/hes'],shell=['/bin/zsh'],generateduid=[guid],passwd=['********'],authentication_authority=[';ShadowHash;HASHLIST:<SALTED-SHA512-PBKDF2>'],ShadowHashData=[shadow],_writers_passwd=['hes'],_writers_realname=['hes'],_writers_hint=['hes'])
opts=['-imagekey','diskimage-class=CRawDiskImage','-owners']
with tempfile.TemporaryDirectory(dir=out.parent) as t:
    base=Path(t)
    raw=base/'data.raw'
    helper['expand'](original,raw)
    ids={}; homes=set(); saved={}
    def track(p,mode,user=False):
        assert p.resolve()==p and p.is_relative_to(m)
        p.chmod(mode)
        st=p.stat()
        ids[st.st_ino]=(p.name,p.parent.stat().st_ino,st.st_mode)
        if user:homes.add(st.st_ino)
    def put(p,blob,mode=0o644,user=False):
        assert p.resolve()==p and p.is_relative_to(m) and not p.exists()
        with p.open('xb') as f:f.write(blob)
        track(p,mode,user)
        saved[p.relative_to(m)]=blob
    with mount(raw,opts+['off']) as m:
        db=m/up['DSLOCAL']
        assert db.resolve()==db and db.stat().st_mode&0o777==0o600
        db.chmod(0o700)
        users=db/'users'
        assert all('501' not in plistlib.loads(p.read_bytes()).get('uid',[]) for p in users.iterdir() if p.suffix=='.plist')
        admin=db/'groups/admin.plist'
        admin_data=admin.read_bytes()
        assert 'hes' not in plistlib.loads(admin_data).get('users',[])
        put(users/'hes.plist',plistlib.dumps(record,fmt=plistlib.FMT_BINARY),0o600)
        staff=db/'groups/staff.plist'
        assert staff.resolve()==staff and staff.stat().st_nlink==1
        group=plistlib.loads(staff.read_bytes())
        assert group['gid']==['20']
        group.setdefault('users',[]).append('hes')
        group.setdefault('groupmembers',[]).append(guid)
        data=plistlib.dumps(group,fmt=plistlib.FMT_BINARY)
        staff.write_bytes(data)
        saved[staff.relative_to(m)]=data
        put(m/'private/var/db/.AppleSetupDone',b'')
        prefs=m/up['SETUP_SKIP']
        assert prefs.parent.resolve()==prefs.parent
        prefs.parent.mkdir()
        track(prefs.parent,0o755)
        put(prefs,plistlib.dumps({'SkipSetupItems':up['SETUP_SKIP_ITEMS']}))
        put(m/up['LOGINWINDOW_PREFS'],plistlib.dumps({'autoLoginUser':'hes'},fmt=plistlib.FMT_BINARY))
        put(m/up['KCPASSWORD'],up['kcpassword'](password),0o600)
        home=m/'Users/hes'
        assert home.resolve()==home
        for sub in ('','Desktop','Documents','Downloads','Movies','Music','Pictures','Public','Library','Library/Preferences','Library/Caches','Library/Application Support'):
            path=home/sub
            path.mkdir()
            track(path,0o750 if not sub else 0o700,True)
        put(home/'.skipbuddy',b'',0o600,True)
    helper['owners'](raw,ids,homes)
    candidate=base/'candidate.dbr'
    helper['d'].pack(raw,candidate)
    check=base/'check.raw'
    helper['expand'](candidate,check)
    with mount(check,opts+['off','-readonly']) as m:
        info=plistlib.loads(subprocess.check_output(['diskutil','info','-plist',m]))
        assert info['VolumeUUID'].upper()==Path('private/hes-data/uuid').read_text().strip().upper()
        assert all((m/path).read_bytes()==data for path,data in saved.items())
        assert (m/up['DSLOCAL']/'groups/admin.plist').read_bytes()==admin_data
        assert (m/'Users/hes/Desktop').is_dir()
        assert (m/'Library/Preferences/OpenDirectory/Configurations/Search.plist').is_file()
    with mount(check,opts+['on','-readonly']) as m:
        for path in ('Users/hes','Users/hes/.skipbuddy','Users/hes/Desktop',up['KCPASSWORD'],up['LOGINWINDOW_PREFS'],up['SETUP_SKIP'],'private/var/db/.AppleSetupDone',up['DSLOCAL']):
            st=(m/path).stat()
            assert (st.st_uid,st.st_gid)==((501,20) if st.st_ino in homes else (0,0))
            assert st.st_mode==(0o40700 if path==up["DSLOCAL"] else ids[st.st_ino][2])
    with secret.open('x') as f:f.write(password+'\n')
    out.with_suffix('.sha256').write_text(hashlib.sha256(candidate.read_bytes()).hexdigest()+'\n')
    os.link(candidate,out)
    print('Standard hes, unchanged admin group, setup flags, automatic login and UUID verified')
