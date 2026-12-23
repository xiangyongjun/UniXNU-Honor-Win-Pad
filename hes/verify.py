from pathlib import Path
import subprocess as sp
import tomllib
base=Path(__file__).resolve().parent
soc=base.parent/'UniXNU-sm8850-common'
work=base.parent/'private'
live=work/'live.dtb'
# Sort siblings so libfdt resolves /soc/timer before timer@17810000.
sorted_tree=work/"sorted-live.dtb"
sp.run(["dtc","-qq","-s","-I","dtb","-O","dtb","-o",sorted_tree,live],check=True)
live=sorted_tree
dt=work/'hes-test.dtb'
feed=tomllib.loads((base/'feeds.toml').read_text())['source'][0]
if sp.check_output(['git','-C',soc,'rev-parse','HEAD'],text=True).strip()!=feed['commit']:
    raise ValueError('SoC revision mismatch')
board=tomllib.loads((base/'board.toml').read_text())
if {'userdata','firmware'} & board.keys():
    raise ValueError('offline board only')
sp.run(['dtc','-i',soc/'dts','-I','dts','-O','dtb','-o',dt,base/'dts/hes.dts'],check=True)
def get(file,node,key,fmt='x'):
    return sp.check_output(['fdtget','-t',fmt,file,node,key],text=True).strip()
def compare(src,dst,keys,fmt='x'):
    for key in keys.split():
        if get(live,src,key,fmt)!=get(dt,dst,key,fmt):
            raise ValueError((src,key))
for n in ('0','100','200','300','400','500','10000','10100'):
    p='/cpus/cpu@'+n
    compare(p,p,'reg')
    compare(p,p,'compatible','s')
g='/soc/interrupt-controller@17000000'
compare(g,g,'reg #interrupt-cells redistributor-stride')
compare('/soc/timer','/timer','clock-frequency interrupts')
compare('/soc/ufshc@1d84000','/soc/ufshc@1d84000','reg interrupts')
compare('/reserved-memory/gpu_microcode_region@9959a000','/reserved-memory/gpu-microcode@9959a000','reg')
compare('/reserved-memory/aop_cmd_db_region@81c60000','/reserved-memory/aop-cmd-db@81c60000','reg')
compare('/reserved-memory/splash_region','/reserved-memory/splash@fc800000','reg')
for node in ('/wlan','/soc/ufshc@1d84000','/soc/phy@1d80000','/soc/iommu@15000000'):
    if get(dt,node,'status','s')!='disabled':
        raise ValueError(node)
print('HES DTB matches live CPU, GIC, timer, UFS reg/IRQ and splash properties')
