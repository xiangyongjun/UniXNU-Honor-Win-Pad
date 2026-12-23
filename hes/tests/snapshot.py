"""Build one BATTMGR replay fixture from Android sysfs, not a wire capture."""
from pathlib import Path
import re
root=Path(__file__).resolve().parents[2]
work=root/'private'
supplies={}
for line in (work/'power/snapshot').read_text().splitlines():
    if line.startswith('['):
        current=supplies.setdefault(line[1:-1],{})
    elif line.startswith('POWER_SUPPLY_'):
        k,v=line[13:].split('=',1)
        current[k]=v
def field(n,k): return int(supplies[n][k])
b=supplies['bk_battery']
usb=supplies['usb']
selected=re.search(r'\[(\w+)\]',usb['USB_TYPE'])[1]
types='Unknown SDP DCP CDP ACA C PD PD_DRP PD_PPS BrickID'.split()
status=['Unknown','Charging','Discharging','Not charging','Full'].index(b['STATUS'])
raw=[status,int(b['PRESENT']),int(b['CAPACITY'])*100]+[int(b[k]) for k in ('VOLTAGE_NOW','TEMP','CYCLE_COUNT','CHARGE_FULL_DESIGN','CHARGE_FULL')]+[int(usb[k]) for k in ('ONLINE','VOLTAGE_NOW','CURRENT_NOW')]+[types.index(selected)]
if selected!='CDP' or not usb['TYPE']=='USB_CDP' or supplies['ucsi*']['USB_TYPE'].split()[0]!='[C]':
    raise ValueError('Expected original CDP capture')
(work/'build/BatteryFixture.h').write_text('constexpr int32_t capture[]={'+','.join(map(str,raw))+'};\n')
print('Android power snapshot:',selected,usb['VOLTAGE_NOW'],'uV',usb['CURRENT_NOW'],'uA')
