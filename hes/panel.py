"""Generate HES panel commands from the active Android tree, outside Git."""
from pathlib import Path
import subprocess as sp
root=Path(__file__).resolve().parents[1]
out=root/'private/build'
dt=root/'private/live.dtb'
panel='/soc/qcom,mdss_mdp@9800000/qcom,mdss_dsi_260_494_8p4_dphy_cmd_ver_002'
def get(node,prop,fmt='s'):
    return sp.check_output(['fdtget','-t',fmt,dt,node,prop],text=True).strip()
def cells(node,prop): return list(map(int,get(node,prop,'u').split()))
def require(ok,msg):
    if not ok: raise ValueError(msg)
def blob(node,prop):
    return bytes(int(x,16) for x in get(node,prop,'bx').split())
def array(name,b):
    return 'constexpr uint8_t '+name+'[]={'+','.join(map(str,b))+'};\n'
require(get('/rootparam','qcom,product_name')=='HES-W00','board')
require(get(panel,'qcom,mdss-dsi-lcd-model')==(root/'private/display-storage.txt').read_text().splitlines()[0],'panel mismatch')
require(get(panel,'qcom,mdss-dsi-panel-type')=='dsi_cmd_mode' and get(panel,'qcom,mdss-dsi-bl-pmic-control-type')=='bl_ctrl_dcs','interface')
require(cells(panel,'qcom,mdss-dsi-bl-min-level')==[8] and cells(panel,'qcom,mdss-dsi-bl-max-level')==[16383],'DBV range')
require(get(panel,'qcom,mdss-dsi-set-bl-commands-state')=='dsi_lp_mode','brightness state')
bl=blob(panel,'qcom,mdss-dsi-set-bl-commands')
require(bl==bytes.fromhex('15 01 00 40 00 00 02 fe 00 39 01 00 30 00 00 03 51 00 00'),'brightness template')
text='namespace hes {\n'+array('blTemplate',bl)
rows=[]
rates=[]
for i in range(6):
    node=panel+'/qcom,mdss-dsi-display-timings/timing@'+str(i)
    require(cells(node,'qcom,display-topology')==[2,2,1],'topology')
    for prop,val in [('dsi-panel-height',2304),('dsi-panel-width',1440),('dsc-slice-width',720),('dsc-slice-height',16),('dsc-bit-per-component',10),('dsc-bit-per-pixel',8)]:
        require(cells(node,'qcom,mdss-'+prop)==[val],prop)
    props=['panel-framerate','panel-clockrate','v-front-porch','v-back-porch','v-pulse-width']
    values=[cells(node,'qcom,mdss-dsi-'+p)[0] for p in props]
    rates.append(values[0])
    cmd=blob(node,'qcom,mdss-dsi-timing-switch-command')
    phy=blob(node,'qcom,mdss-dsi-panel-phy-timings')
    require(len(phy)==14 and get(node,'qcom,mdss-dsi-timing-switch-command-state')=='dsi_lp_mode','mode state')
    off=0
    while off<len(cmd):
        require(len(cmd)-off>=7 and cmd[off] in (0x15,0x39),'DSI packet')
        off+=7+int.from_bytes(cmd[off+5:off+7],'big')
    require(off==len(cmd)>0,'DSI bounds')
    text+=array(f'phy{i}',phy)+array(f'cmd{i}',cmd)
    rows.append('{'+','.join(map(str,values))+f',phy{i},cmd{i},{len(phy)},{len(cmd)}'+'}')
require(sorted(rates)==[60,90,120,165,185,240],'rates')
(out/'PanelData.h').write_text(text+'constexpr Mode modes[]={'+',\n'.join(rows)+'};\n}\n')
src=(root/'upstream/drivers/GopFramebuffer/NativeGOPPresenter.cpp').read_text()
key='            native_gop_transfers=native_gop_transfers+1;'
require(src.count(key)==1,'unexpected presenter version')
src=src.replace(key,'            if(!hes_panel_present(q.width,q.height,q.stride)) status=kIOReturnIOError;\n            else {\n'+key)
src=src.replace('native_gop_bytes=native_gop_bytes+q.bytes;','native_gop_bytes=native_gop_bytes+q.bytes;\n            }')
(out/'NativeGOPPresenter.cpp').write_text('#include "HesPanel.h"\n'+src)
print('HES HD224 ver_002 DSI modes:',sorted(rates))
