"""Inventory static reservations from unmerged HES DTBO, without inferring free RAM."""
from pathlib import Path
import subprocess
import csv
root=Path(__file__).resolve().parent.parent/'private'
dt=root/'1.dtbo'
def get(*args):
    return subprocess.check_output(['fdtget',*args],text=True).strip()
if get(dt,'/','honor,first-dtbo-product')!='HES':
    raise ValueError('wrong board')
rows=[]
for fix in get('-ts',dt,'/__fixups__','reserved_memory').split():
    overlay=fix.split(':')[0]+'/__overlay__'
    for name in get('-l',dt,overlay).splitlines():
        node=overlay+'/'+name
        keys=get('-p',dt,node).splitlines()
        status=get(dt,node,'status') if 'status' in keys else 'unspecified'
        if 'reg' not in keys:
            rows.append([node,status,'','','dynamic or unspecified'])
            continue
        cells=get('-tx',dt,node,'reg').split()
        if not cells or len(cells)%4:
            raise ValueError(node)
        for i in range(0,len(cells),4):
            a,b,c,d=[int(x,16) for x in cells[i:i+4]]
            base,size=(a<<32)|b,(c<<32)|d
            rows.append([node,status,hex(base),hex(size),hex(base+size) if size else 'placeholder'])
with (Path(__file__).parent/'reservations.csv').open('w',newline='') as f:
    writer=csv.writer(f)
    writer.writerow(['overlay_node','status','base','bytes','end_exclusive'])
    writer.writerows(rows)
print(len(rows),'reservation entries')
