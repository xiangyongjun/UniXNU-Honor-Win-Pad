"""Check the route and vote inputs against the Stock-117 linked interconnect graph."""
from pathlib import Path
import subprocess,re,struct
m=Path(__file__).resolve().parents[2]/'private/hes-android/stock-117/tree/vendor_boot_a/lib/modules/qnoc-canoe.ko'
def tool(*a):return subprocess.check_output(['xcrun',*a,m],text=True)
syms={int(v,16):(n,int(s,16)) for v,s,n in re.findall(r'^([0-9a-f]+) ([0-9a-f]+) [dD] (\w+)$',tool('nm','-S'),re.M)}
d=bytearray()
for l in tool('llvm-objdump','-s','-j','.data').splitlines():
 r=re.match(r'^\s*([0-9a-f]+) ((?:[0-9a-f]{8} ){4})',l)
 if r:assert int(r[1],16)==len(d);d.extend(bytes.fromhex(r[2]))
relocs=tool('llvm-objdump','-r').split('RELOCATION RECORDS FOR [.data]:')[1].split('RELOCATION RECORDS')[0]
def refs(section):
    pattern=r'^([0-9a-f]+) R_AARCH64_ABS64\s+'+re.escape(section)+r'\+0x([a-f0-9]+)'
    return {int(a,16):int(b,16) for a,b in re.findall(pattern,relocs,re.M)}
rel=refs('.data')
# Check the actual CMD-DB lookup keys, including SN0/SN2 in the short last row.
strings=bytearray()
for line in tool('llvm-objdump','-s','-j','.rodata.str1.1').splitlines():
    row=re.match(r'^\s*([0-9a-f]+) ([a-f0-9 ]{35}) ',line)
    if row:
        assert int(row[1],16)==len(strings)
        strings.extend(bytes.fromhex(row[2]))
names=refs('.rodata.str1.1')
for key in ('SN2','SN0','SH1','SH0','ACV','MC0','CN0'):
    v,= [v for v,(name,_) in syms.items() if name=='bcm_'+key.lower()]
    assert strings[names[v]:names[v]+4]==key.encode()+b'\0',key
nodes={}
bcm={}
for v,(n,s) in syms.items():
 if s==448:
  i,k,c,w=struct.unpack_from('<4H',d,v+264)
  if k<=128 and c and w:nodes[i]=(v,n,w,struct.unpack_from('<%dH'%k,d,v+8))
 if n.startswith('bcm_'):
  for a in range(v+176,v+s,8):
   if a in rel:bcm.setdefault(rel[a],[]).append((n,struct.unpack_from('<I',d,v+104)[0]))
def path(i,target,seen=()):
 if i in seen or i not in nodes:return
 if i==target:return seen+(i,)
 for j in nodes[i][3]:
  found=path(j,target,seen+(i,))
  if found:return found

expected=[
    ((58,549,8,553,32,554,3,512),[16,16,16,16,16,16,4,4],
     [[],[],[('bcm_sn2',0)],[('bcm_sn0',0)],[('bcm_sh1',1)],[('bcm_sh0',0)],[],
      [('bcm_acv',0),('bcm_mc0',0)]]),
    ((2,552,16,563,39,545),[32,16,16,4,4,4],
     [[('bcm_sh1',1)]]*2+[[('bcm_cn0',1)]]*4)]
for ids,widths,votes in expected:
    assert path(ids[0],ids[-1])==ids
    for i,width,vote in zip(ids,widths,votes):
        v,name,w,_=nodes[i]
        assert width==w and bcm.get(v,[])==vote,(i,name,w,bcm.get(v))
    print(' -> '.join(nodes[i][1] for i in ids))
for v,(name,size) in syms.items():
    if name=='bcm_acv':
        assert struct.unpack_from('<I',d,v+108)==(2,)
for variant in ('live','running'):
    dt=m.parents[6]/(variant+'.dtb')
    def sym(key):
        return subprocess.check_output(['fdtget','-ts',dt,'/__symbols__',key],text=True).strip()
    def cells(node,key):
        return tuple(map(int,subprocess.check_output(['fdtget','-tu',dt,node,key],text=True).split()))
    rsc,drv,voter=map(sym,('apps_rsc','apps_rsc_drv2','apps_bcm_voter'))
    assert drv.startswith(rsc+'/') and voter.startswith(drv+'/')
    assert cells(rsc,'reg')[8:]==(0,0x18920000,0,0x10000)
    assert cells(drv,'qcom,drv-id')==(2,)
    assert cells(drv,'qcom,tcs-offset')==(0xd00,) and cells(drv,'qcom,tcs-distance')==(0x2a0,)
    assert cells(drv+'/channel@0','qcom,tcs-config')[:2]==(2,3)
    node='/soc/ufshc@1d84000'
    spec=subprocess.check_output(['fdtget','-tu',dt,node,'interconnects'],text=True)
    assert tuple(map(int,spec.split()))[1::2]==(58,512,2,545)
    region=subprocess.check_output(['fdtget','-ts',dt,'/__symbols__','aop_cmd_db_mem'],text=True).strip()
    reg=subprocess.check_output(['fdtget','-tu',dt,region,'reg'],text=True)
    assert tuple(map(int,reg.split()))==(0,0x81c60000,0,0x20000)
print('Live and running DTBs, AOP command DB and Stock-117 BCM paths OK')
