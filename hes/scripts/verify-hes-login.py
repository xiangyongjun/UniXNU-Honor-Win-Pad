"""Check the offline seed, or an extracted initrd, without printing credentials."""
from pathlib import Path
import hashlib, os, plistlib, runpy, sys, tempfile
if not __debug__: raise SystemExit('requires assertions')
seed=runpy.run_path(str(Path(__file__).with_name('prepare-od16.py')))
cfg=runpy.run_path('upstream/scripts/make-macos-data-seed.py')
out=seed['out'].with_name('data-hes-login.dbr')
secret=out.with_suffix('.password')
# exFAT may report owner execute on ordinary files.
assert not (secret.stat().st_mode & 0o077), 'login secret has group or other permissions'
password=secret.read_text().strip()
assert len(password)==24
awake=os.getenv('HES_DESKTOP_AWAKE')=='1'
if awake:out=out.with_name('data-hes-awake.dbr')
dock=os.getenv('HES_DOCK_VISIBLE')=='1'
if dock:
    assert awake
    out=out.with_name('data-hes-quiet.dbr')
disk=Path(sys.argv[1]) if len(sys.argv)>1 else out
assert hashlib.sha256(disk.read_bytes()).hexdigest()==out.with_suffix('.sha256').read_text().strip()
# Keep the raw image on the build volume. macOS can reject mount points on exFAT.
with tempfile.TemporaryDirectory(dir=out.parent) as t, tempfile.TemporaryDirectory(dir='/private/tmp') as base:
    raw=Path(t)/'check.raw'
    seed['expand'](disk,raw)
    with seed['mount'](raw,['-imagekey','diskimage-class=CRawDiskImage','-readonly','-owners','off'],Path(base)) as m:
        def read(path):return plistlib.loads((m/path).read_bytes())
        if dock:
            assert read('Users/hes/Library/Preferences/com.apple.dock.plist')==dict(
                autohide=False,orientation='bottom',tilesize=64,magnification=False,launchanim=False,**{'show-recents':False})
            spotlight=read('Library/LaunchDaemons/org.unixnu.spotlight-off.plist')
            assert spotlight['Label']=='org.unixnu.spotlight-off' and spotlight['RunAtLoad']
            command=spotlight['ProgramArguments'][-1]
            assert 'mdutil -i off / ' in command and 'mdutil -a' not in command
            assert '/private/var/db/.unixnu-spotlight-enable' in command
            print('Spotlight job limited to guest boot volume')
            print('Dock bottom, autohide disabled, 64 pt icons verified')
        if awake:
            job=read('Library/LaunchDaemons/local.hes.desktop-awake.plist')
            assert job==dict(Label='local.hes.desktop-awake',RunAtLoad=True,
                             ProgramArguments=['/usr/bin/caffeinate','-d','-i','-t','3600'])
            assert not (m/'Users/hes/Library/LaunchAgents/local.hes.start.Finder.plist').exists()
            assert not (m/'Users/hes/Library/LaunchAgents/local.hes.start.Dock.plist').exists()
            print('Verified one-hour display assertion job, stock desktop startup')
        db=Path(cfg['DSLOCAL'])
        user=read(db/'users/hes.plist')
        assert user['uid']==['501'] and user['gid']==['20'] and user['home']==['/Users/hes']
        guid,=user['generateduid']
        staff=read(db/'groups/staff.plist')
        admin=read(db/'groups/admin.plist')
        assert 'hes' in staff['users'] and guid in staff['groupmembers']
        assert 'hes' not in admin.get('users',[]) and guid not in admin.get('groupmembers',[])
        assert read(cfg['LOGINWINDOW_PREFS'])['autoLoginUser']=='hes'
        assert (m/cfg['KCPASSWORD']).read_bytes()==cfg['kcpassword'](password)
        assert (m/'private/var/db/.AppleSetupDone').is_file() and (m/'Users/hes/.skipbuddy').is_file()
        assert read(cfg['SETUP_SKIP'])['SkipSetupItems']==cfg['SETUP_SKIP_ITEMS']
        assert (m/'Users/hes/Library/Preferences').is_dir()
        assert (m/'Users/hes/Desktop').is_dir()
        assert (m/'Library/Preferences/OpenDirectory/Configurations/Search.plist').is_file()
        print('HES standard account, login preference, private credential, home and setup suppression verified')
