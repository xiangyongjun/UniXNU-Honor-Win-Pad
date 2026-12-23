from pathlib import Path
import re
import subprocess as sp
root=Path(__file__).resolve().parents[2]
work=root/'private'
def cells(node,key):
    return list(map(int,sp.check_output(['fdtget','-tu',work/'live.dtb',node,key],text=True).split()))
def require(ok,what):
    if not ok:
        raise ValueError(what)
tlmm=cells('/soc/pinctrl@f000000','phandle')[0]
require(cells('/soc/gpio_keys/vol_up','gpios')==[tlmm,101,1],'volume up')
require(cells('/soc/gpio_keys/vol_up','debounce-interval')==[15],'debounce')
pon='/soc/arbiter@c400000/spmi@c426000/pmk8850@0/pon_hlos@1300/'
for name,bit,code in [('resin',6,114),('pwrkey',7,116)]:
    require(cells(pon+name,'interrupts')==[0,19,bit,3] and cells(pon+name,'linux,code')==[code],name)
thp='/soc/qcom,qupv3_1_geni_se@ac0000/spi@a88000/honor_thp@0'
for key,pin in [('irq_gpio',158),('rst_gpio',13),('cs_gpio',43)]:
    require(cells(thp,key)==[tlmm,pin,0],key)
require(cells('/reserved-memory/splash_region','reg')==[0,0xfc800000,0,0x2b00000],'splash')
info=(work/'inputs.txt').read_text()
require('THESCI1500' in info and 'msmgpio 158' in info,'touch model')
for axis,v in [('POSITION_X',23039),('POSITION_Y',36863),('TRACKING_ID',9)]:
    require(re.search(r'ABS_MT_'+axis+r'.*min 0, max '+str(v)+',',info),axis)
require('1440x2304x60cmd' in (work/'display-storage.txt').read_text(),'display mode')
hid=(work/'build/NativeHidInput.cpp').read_text()
require('transformCoordinate(xs[i],23040),y=transformCoordinate(ys[i],36864)' in hid,'HID range')
lib=work/'build/libHesDrivers.a'
def names(flag):
    return {line.split()[-1] for line in sp.check_output(['nm',flag,lib],text=True).splitlines()
            if line.split() and line.split()[-1].startswith(('_native_','_hes_'))}
defined=names('-gU')
missing=names('-gu')-defined
require(not missing,missing)
require({'_hes_keys_poll','_hes_touch_frame','_hes_start_gop','_hes_start_input'}<=defined,'entry points')
print('HES live input, splash and driver symbol checks passed')
ipcc='/soc/qcom,ipcc@1106000'
edge='/soc/remoteproc-soccp@a3380000/glink-edge'
require(cells(ipcc,'reg')==[0,0x1106000,0,4096],'IPCC')
require(cells(edge,'qcom,remote-pid')==[19] and cells(edge,'mboxes')==cells(ipcc,'phandle')+[13,0],'SOCCP')
require(cells('/reserved-memory/smem_region@81d00000','reg')==[0,0x81d00000,0,0x200000],'SMEM')
def string(node,key):
    return sp.check_output(['fdtget','-ts',work/'live.dtb',node,key],text=True).strip()
require(string('/soc/pmic-glink','qcom,pmic-glink-channel')==string(edge+'/pmic-glink-rpmsg','qcom,glink-channels')=='PMIC_RTR_SOCCP_APPS','GLINK')
require(string(thp+'/goodix_thp','project_id_dummy')=='THESCI1500','Goodix project')
require(cells(thp,'support_b_protocol')==[0] and cells(thp,'res_scale')==[16],'touch protocol')
require(cells(thp+'/goodix_thp','support_dual_chip_arch')==[1] and cells(thp+'/goodix_thp','support_pad_frame_len_max_size')==[8192],'THP limits')
require({'_hes_soccp_start','_hes_battery_poll','_hes_panel_switch','_hes_touch_event','_hes_panel_present','_hes_start_digitizer','_hes_goodix_irq','_hes_start_goodix','_hes_stop_goodix'}<=defined,'HES drivers')
print('SOCCP channel, IPCC, SMEM and THP checks passed')
spi=thp.rsplit('/',1)[0]
require(cells(spi,'reg')==[0xa88000,0x4000] and cells(spi,'clocks')[-1]==85,'SE2')
require(string(spi,'compatible')=='qcom,spi-geni' and not cells(spi,'qcom,split-tx-dma-tre'),
        'HES spi-msm-geni split TX')
require(cells(thp,'spi-mode')==[0] and cells(thp,'spi-max-frequency')==[10000000]
        and cells(thp,'reg')==[0],'HES SPI mode, maximum clock and chip select')
bindings=work/'hes-android/stock-117/bindings.txt'
if bindings.is_file():
    modules={row[0].split('/')[-1]:row[-1].split('/')[-1]
             for line in bindings.read_text().splitlines() if len(row:=line.split())==3}
    for node,driver in (('a00000.qcom,gpi-dma','msm_gpi'),('a88000.spi','spi_msm_geni'),('spi2.0','thp')):
        require(modules.get(node)==driver,'HES stock module binding '+node)
    print('Stock HES controller, DMA and panel module bindings match')
require(cells(thp+'/goodix_thp','support_vendor_ic_type')==[6] and
        cells(thp+'/goodix_thp','boot_reset_after_delay_ms')==[200],'Goodix reset and type')
gpi='/soc/qcom,gpi-dma@a00000'
apps=cells('/soc/apps-smmu@15000000','phandle')
require(cells(gpi,'iommus')==apps+[0xb6,0] and cells(spi.rsplit('/',1)[0],'iommus')==apps+[0xa3,0],'GPI and QUP1 streams')
qup=spi.rsplit('/',1)[0]
require(not cells(qup,'dma-coherent') and cells(qup,'qcom,iommu-geometry')==[0,0x40000000,0,0x10000000],
        'QUP1 DMA coherence and IOVA window')
require(cells(gpi,'reg')==[0,0xa00000,0,0x60000] and cells(gpi,'qcom,gpi-ee-offset')==[0x10000]
        and cells(gpi,'qcom,gpii-mask')==[31] and not cells(gpi,'dma-coherent'),'GPI HLOS aperture')
ph=cells(gpi,'phandle')
require(cells(spi,'dmas')==ph+[0,2,1,64,0]+ph+[1,2,1,64,0],'GPI TX/RX SE2 SPI rings')
require(cells('/soc/pinctrl@f000000','interrupts')==[0,208,4],'GPIO summary INTID 240')
require(cells(thp+'/goodix_thp','irq_flag')==[2],'falling IRQ')
for pin,mv,ldo in [('iovdd',1800,4),('vcc',3200,14)]:
    prefix=f'/soc/rsc@18900000/drv@2/rpmh-regulator-l{ldo}b-e0'
    node=prefix+f'/regulator-pmh0101-l{ldo}'
    require(string(prefix,'qcom,resource-name')==f'L{ldo}B_E0','RPMh name')
    require(cells(thp,f'thp-{pin}-supply')==cells(node,'phandle'),'THP supply')
    require(cells(node,'regulator-min-microvolt')==cells(node,'regulator-max-microvolt')==[mv*1000],'rail voltage')
print('Goodix rails and GPIO summary match saved board FDT')
