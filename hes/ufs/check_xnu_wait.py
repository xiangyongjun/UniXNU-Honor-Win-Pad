"""Compile only, using the existing local XNU C++ recipe and a private output."""
from pathlib import Path
import os, subprocess, tempfile
root=Path(__file__).resolve().parents[2]
os.chdir(root)
os.environ['DEVELOPER_DIR']='/Applications/Xcode.app/Contents/Developer'
os.environ['PATH']='/opt/homebrew/opt/llvm/bin:'+os.environ['PATH']
tree=next(root.glob('upstream/out/hes/*/*/tree'))
import json
recipe=tree/'build/xnu/ios-obj/DEVELOPMENT_ARM64_BCM2837/iokit/DEVELOPMENT/IOPlatformExpert.cpo.json'
rec=json.loads(recipe.read_text().strip().rstrip(','))
with tempfile.TemporaryDirectory() as tmp:
    obj=Path(tmp)/'wait.o'
    args=iter(rec['arguments'])
    cmd=[]
    for a in args:
        if a in ('-MF','-MT','-MQ','-MJ','-o'):
            next(args)
        elif a=='-I':
            directory=next(args)
            if Path(directory).is_dir() and directory!='/usr/local/include':
                cmd.extend([a,directory])
        elif a not in ('-MD','-MMD','-MP'):
            cmd.append(str(root/'hes/ufs/xnu_slot_wait.cpp') if a==rec['file'] else a)
    assert str(root/'hes/ufs/xnu_slot_wait.cpp') in cmd
    sdk=subprocess.check_output(['xcrun','--sdk','iphoneos','--show-sdk-path'],text=True).strip()
    proc=subprocess.run(cmd+['-isysroot',sdk,'-I',str(tree/'.cache/xnu-work/osfmk'),'-o',str(obj)],cwd=rec['directory'])
    if proc.returncode: raise SystemExit(proc.returncode)
    subprocess.run(['file',obj],check=True)
    def symbols(*args):
        lines=subprocess.check_output(['xcrun','nm',*args],text=True).splitlines()
        return {line.split()[-1] for line in lines if line.split()}
    nop=Path(tmp)/'nop.o'
    nopcmd=[str(root/'hes/ufs/xnu_nop.cpp') if a==str(root/'hes/ufs/xnu_slot_wait.cpp') else a for a in cmd]
    subprocess.run(nopcmd+['-isysroot',sdk,'-I',str(tree/'.cache/xnu-work/osfmk'),'-o',str(nop)],cwd=rec['directory'],check=True)
    required=symbols('-u',obj)|(symbols('-u',nop)-symbols('-U',obj))
    kernel=recipe.parents[2]/'mach.development.bcm2837.unstripped'
    missing=required-symbols('-U',kernel)
    if missing or not required: raise SystemExit(f'check external symbols: {missing}')
    print('Resolved in local XNU build:',sorted(required))
