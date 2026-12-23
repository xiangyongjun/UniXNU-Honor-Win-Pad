"""Exercise HES GPI rings, SMMU, Goodix and THP without an attached device."""
from pathlib import Path
import os, subprocess, tempfile
root=Path(__file__).resolve().parents[2]
with tempfile.TemporaryDirectory() as d:
    for name in ('gpi','se_dma','goodix','thp'):
        src=[f'hes/tests/{name}.cpp']
        if name=='se_dma':
            obj=os.path.join(d,'GeniSpi.o')
            subprocess.run(['xcrun','clang','-std=c11','-O1','-fsanitize=address,undefined',
                            '-c','upstream/drivers/QcomGeniSpi/GeniSpi.c','-o',obj],cwd=root,check=True)
            src.append(obj)
        if name in ('goodix','thp'):
            src+=['hes/package/HesThp.cpp']
        if name=='goodix':
            src+=['hes/package/HesGoodix.cpp']
        subprocess.run(['xcrun','clang++','-std=c++17','-O1','-Wall','-Wextra','-Werror',
                        '-fsanitize=address,undefined','-Iupstream/drivers/QcomGeniSpi',
                        *src,'-o',os.path.join(d,name)],cwd=root,check=True)
        subprocess.run([os.path.join(d,name)],cwd=root,check=True)
