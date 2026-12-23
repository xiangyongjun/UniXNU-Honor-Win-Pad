"""Build just the Iceland display components with the HES XNU compile recipe."""
from pathlib import Path
import hashlib, json, os, sys
root=Path(__file__).resolve().parents[2]
os.chdir(root)
os.environ['PATH']='/opt/homebrew/opt/llvm/bin:'+os.environ['PATH']
os.environ['DEVELOPER_DIR']='/Applications/Xcode.app/Contents/Developer'
tree=next(root.glob('upstream/out/hes/*/*/tree'))
if os.getenv('HES_DESKTOP')=='1':
    import subprocess
    subprocess.run(['bash','hes/gpu-check.sh',str(tree)],check=True)
pkg=root/'iceland/package'
d107=os.getenv('HES_D107')=='1'
d108=os.getenv('HES_D108')=='1'
d114=os.getenv('HES_D114')=='1'
assert sum((d107,d108,d114))<=1
d117=d114 and os.getenv('HES_REV')=='117'
d118=d114 and os.getenv('HES_REV')=='118'
d129=d114 and os.getenv('HES_REV')=='129'
d243=d114 and os.getenv("HES_REV")=="243"
d242=d114 and os.getenv("HES_REV")=="242"
d241=d114 and os.getenv("HES_REV")=="241"
d240=d114 and os.getenv("HES_REV")=="240"
d239=d114 and os.getenv("HES_REV")=="239"
d238=d114 and os.getenv("HES_REV")=="238"
d237=d114 and os.getenv("HES_REV")=="237"
d236=d114 and os.getenv("HES_REV")=="236"
d235=d114 and os.getenv("HES_REV")=="235"
d234=d114 and os.getenv("HES_REV")=="234"
d233=d114 and os.getenv("HES_REV")=="233"
d232=d114 and os.getenv("HES_REV")=="232"
d231=d114 and os.getenv("HES_REV")=="231"
d230=d114 and os.getenv("HES_REV")=="230"
d229=d114 and os.getenv("HES_REV")=="229"
d228=d114 and os.getenv("HES_REV")=="228"
d227=d114 and os.getenv("HES_REV")=="227"
d226=d114 and os.getenv("HES_REV")=="226"
d225=d114 and os.getenv("HES_REV")=="225"
d224=d114 and os.getenv("HES_REV")=="224"
d223=d114 and os.getenv("HES_REV")=="223"
d222=d114 and os.getenv("HES_REV")=="222"
d221=d114 and os.getenv("HES_REV")=="221"
d220=d114 and os.getenv("HES_REV")=="220"
d219=d114 and os.getenv("HES_REV")=="219"
d218=d114 and os.getenv("HES_REV")=="218"
d217=d114 and os.getenv("HES_REV")=="217"
d216=d114 and os.getenv("HES_REV")=="216"
d215=d114 and os.getenv("HES_REV")=="215"
d214=d114 and os.getenv("HES_REV")=="214"
d213=d114 and os.getenv("HES_REV")=="213"
d212=d114 and os.getenv("HES_REV")=="212"
d211=d114 and os.getenv("HES_REV")=="211"
d210=d114 and os.getenv("HES_REV")=="210"
d209=d114 and os.getenv("HES_REV")=="209"
d208=d114 and os.getenv("HES_REV")=="208"
d207=d114 and os.getenv("HES_REV")=="207"
d206=d114 and os.getenv("HES_REV")=="206"
d205=d114 and os.getenv("HES_REV")=="205"
d204=d114 and os.getenv("HES_REV")=="204"
d203=d114 and os.getenv("HES_REV")=="203"
d202=d114 and os.getenv("HES_REV")=="202"
d201=d114 and os.getenv("HES_REV")=="201"
d200=d114 and os.getenv("HES_REV")=="200"
d199=d114 and os.getenv("HES_REV")=="199"
d198=d114 and os.getenv("HES_REV")=="198"
d197=d114 and os.getenv("HES_REV")=="197"
d196=d114 and os.getenv("HES_REV")=="196"
d195=d114 and os.getenv("HES_REV")=="195"
d194=d114 and os.getenv("HES_REV")=="194"
d193=d114 and os.getenv("HES_REV")=="193"
d192=d114 and os.getenv("HES_REV")=="192"
d191=d114 and os.getenv("HES_REV")=="191"
d190=d114 and os.getenv("HES_REV")=="190"
d189=d114 and os.getenv("HES_REV")=="189"
d188=d114 and os.getenv("HES_REV")=="188"
d187=d114 and os.getenv("HES_REV")=="187"
d186=d114 and os.getenv("HES_REV")=="186"
d185=d114 and os.getenv("HES_REV")=="185"
d184=d114 and os.getenv("HES_REV")=="184"
d183=d114 and os.getenv("HES_REV")=="183"
d182=d114 and os.getenv("HES_REV")=="182"
d181=d114 and os.getenv("HES_REV")=="181"
d180=d114 and os.getenv("HES_REV")=="180"
d179=d114 and os.getenv("HES_REV")=="179"
d178=d114 and os.getenv("HES_REV")=="178"
d177=d114 and os.getenv("HES_REV")=="177"
d176=d114 and os.getenv("HES_REV")=="176"
d175=d114 and os.getenv("HES_REV")=="175"
d174=d114 and os.getenv("HES_REV")=="174"
d173=d114 and os.getenv("HES_REV")=="173"
d172=d114 and os.getenv("HES_REV")=="172"
d171=d114 and os.getenv("HES_REV")=="171"
d170=d114 and os.getenv("HES_REV")=="170"
d169=d114 and os.getenv("HES_REV")=="169"
d168=d114 and os.getenv("HES_REV")=="168"
d167=d114 and os.getenv("HES_REV")=="167"
d166=d114 and os.getenv("HES_REV")=="166"
d165=d114 and os.getenv("HES_REV")=="165"
d164=d114 and os.getenv("HES_REV")=="164"
d159=d114 and os.getenv("HES_REV")=="159"
d157=d114 and os.getenv("HES_REV")=="157"
d156=d114 and os.getenv("HES_REV")=="156"
d155=d114 and os.getenv("HES_REV")=="155"
d154=d114 and os.getenv("HES_REV")=="154"
d153=d114 and os.getenv("HES_REV")=="153"
d152=d114 and os.getenv("HES_REV")=="152"
d151=d114 and os.getenv("HES_REV")=="151"
d150=d114 and os.getenv("HES_REV")=="150"
d149=d114 and os.getenv("HES_REV")=="149"
d148=d114 and os.getenv("HES_REV")=="148"
d147=d114 and os.getenv("HES_REV")=="147"
d146=d114 and os.getenv("HES_REV")=="146"
d145=d114 and os.getenv("HES_REV")=="145"
d144=d114 and os.getenv("HES_REV")=="144"
d143=d114 and os.getenv("HES_REV")=="143"
d142=d114 and os.getenv("HES_REV")=="142"
d141=d114 and os.getenv("HES_REV")=="141"
d139=d114 and os.getenv("HES_REV")=="139"
d138=d139 or d114 and os.getenv("HES_REV")=="138"
d137=d138 or d114 and os.getenv("HES_REV")=="137"
d136=d137 or d114 and os.getenv("HES_REV")=="136"
d135=d136 or d114 and os.getenv("HES_REV")=="135"
d134=d135 or d114 and os.getenv("HES_REV")=="134"
d133=d134 or d114 and os.getenv("HES_REV")=="133"
d132=d133 or d114 and os.getenv("HES_REV")=="132"
d131=d132 or d114 and os.getenv("HES_REV")=="131"
d130=d131 or d114 and os.getenv("HES_REV")=="130"
d128=d130 or d129 or (d114 and os.getenv('HES_REV')=='128')
d127=d114 and os.getenv('HES_REV')=='127'
d126=d128 or d127 or (d114 and os.getenv('HES_REV')=='126')
d125=d114 and os.getenv('HES_REV')=='125'
d124=d125 or (d114 and os.getenv('HES_REV')=='124')
d122=d126 or d124 or (d114 and os.getenv('HES_REV')=='122')
d121=d122 or (d114 and os.getenv('HES_REV')=='121')
d120=d114 and os.getenv('HES_REV')=='120'
d119=d114 and os.getenv('HES_REV')=='119'
out=root/'private'/('d243-work' if d243 else 'd242-work' if d242 else 'd241-work' if d241 else 'd240-work' if d240 else 'd239-work' if d239 else 'd238-work' if d238 else 'd237-work' if d237 else 'd236-work' if d236 else 'd235-work' if d235 else 'd234-work' if d234 else 'd233-work' if d233 else 'd232-work' if d232 else 'd231-work' if d231 else 'd230-work' if d230 else 'd229-work' if d229 else 'd228-work' if d228 else 'd227-work' if d227 else 'd226-work' if d226 else 'd225-work' if d225 else 'd224-work' if d224 else 'd223-work' if d223 else 'd222-work' if d222 else 'd221-work' if d221 else 'd220-work' if d220 else 'd219-work' if d219 else 'd218-work' if d218 else 'd217-work' if d217 else 'd216-work' if d216 else 'd215-work' if d215 else 'd214-work' if d214 else 'd213-work' if d213 else 'd212-work' if d212 else 'd211-work' if d211 else 'd210-work' if d210 else 'd209-work' if d209 else 'd208-work' if d208 else 'd207-work' if d207 else 'd206-work' if d206 else 'd205-work' if d205 else 'd204-work' if d204 else 'd203-work' if d203 else 'd202-work' if d202 else 'd201-work' if d201 else 'd200-work' if d200 else 'd199-work' if d199 else 'd198-work' if d198 else 'd197-work' if d197 else 'd196-work' if d196 else 'd195-work' if d195 else 'd194-work' if d194 else 'd193-work' if d193 else 'd192-work' if d192 else 'd191-work' if d191 else 'd190-work' if d190 else 'd189-work' if d189 else 'd188-work' if d188 else 'd187-work' if d187 else 'd186-work' if d186 else 'd185-work' if d185 else 'd184-work' if d184 else 'd183-work' if d183 else 'd182-work' if d182 else 'd181-work' if d181 else 'd180-work' if d180 else 'd179-work' if d179 else 'd178-work' if d178 else 'd177-work' if d177 else 'd176-work' if d176 else 'd175-work' if d175 else 'd174-work' if d174 else 'd173-work' if d173 else 'd172-work' if d172 else 'd171-work' if d171 else 'd170-work' if d170 else 'd169-work' if d169 else 'd168-work' if d168 else 'd167-work' if d167 else 'd166-work' if d166 else 'd165-work' if d165 else 'd164-work' if d164 else 'd159-work' if d159 else 'd157-work' if d157 else 'd156-work' if d156 else 'd155-work' if d155 else 'd154-work' if d154 else 'd153-work' if d153 else 'd152-work' if d152 else 'd151-work' if d151 else 'd150-work' if d150 else 'd149-work' if d149 else 'd148-work' if d148 else 'd147-work' if d147 else 'd146-work' if d146 else 'd145-work' if d145 else 'd144-work' if d144 else 'd143-work' if d143 else 'd142-work' if d142 else 'd141-work' if d141 else 'd139-work' if d139 else 'd138-work' if d138 else 'd137-work' if d137 else 'd136-work' if d136 else 'd135-work' if d135 else 'd134-work' if d134 else 'd133-work' if d133 else 'd132-work' if d132 else 'd131-work' if d131 else 'd130-work' if d130 else 'd129-work' if d129 else 'd128-work' if d128 else 'd127-work' if d127 else 'd126-work' if d126 else 'd125-work' if d125 else 'd124-work' if d124 else 'd122-work' if d122 else 'd121-work' if d121 else 'd120-work' if d120 else 'd119-work' if d119 else 'd118-work' if d118 else 'd117-work' if d117 else 'd115-work' if d114 and os.getenv('HES_REV')=='115' else 'd114-work' if d114 else 'd108-work' if d108 else 'd107-work' if d107 else 'd104-work')/'display'
passive=os.getenv('HES_PASSIVE_LINK')=='1'
if passive:
    if not d121 or d122: raise ValueError('Passive build requires D121')
    if os.getenv('HES_PASSIVE_PACKAGE')!='1': out=root/'private'/'ufs-passive-work'/'display'
out.mkdir(parents=True,exist_ok=True)
abi=json.loads((pkg/'legacy-display-26C5035r.json').read_text())
assert hashlib.sha256(Path('private/d12-work/mac17j').read_bytes()).hexdigest()==abi['kernelcache_sha256']
probe=(pkg/'IcelandLegacyDisplayProbe.cpp').read_text()
# Exclude OnePlus stats sampling, direct scanout and peripheral startup.
probe=probe[:probe.index('extern void native_keystore_probe')]+'''void native_legacy_display_late_probe(void);
void native_legacy_display_late_probe(void) {
'''+probe[probe.index('    IOService *display = pendingLegacyDisplay;'):]
probe=probe.replace('iceland_power_log("%s", rline);','IOLog("%s", rline);')
probe=probe[:probe.index('            // OnePlus Pad')]+probe[probe.index('            {\n                const uint32_t dotsPerInch'):]
probe=probe.replace('dotsPerInch = 315','dotsPerInch = 323')
probe=probe.replace('video.v_baseAddr && video.v_width && video.v_height &&','video.v_baseAddr == 0xfc800000ULL && video.v_width == 1440 && video.v_height == 2304 && video.v_rowBytes == 5760 &&')
assert 'video.v_width == 1440' in probe and '3392' not in probe.split('#include',1)[1]
local=root/'hes/display'
gop=root/'upstream/drivers/GopFramebuffer'
probe='#include "'+str(gop/'NativeGOPWire.h')+'"\n#include "'+str(local/'card.h')+'"\n'+probe
presenter=(gop/'NativeGOPPresenter.cpp').read_text()
presenter=presenter.replace('class NativeGOPClient;', """
extern "C" IOReturn hes_present(IOService *,const NGPPresent &,NGPTransfer *);
class NativeGOPClient;""",1).replace('friend class NativeGOPClient;',"""
    friend class NativeGOPClient;
    friend IOReturn hes_present(IOService *,const NGPPresent &,NGPTransfer *);""")
presenter+="""
extern "C" IOReturn hes_present(IOService *obj,const NGPPresent &q,NGPTransfer *out) {
    return static_cast<NativeGOPPresenter *>(obj)->transfer(kernel_task,q,out);
}
"""
(out/'NativeGOPPresenter.cpp').write_text(presenter)
anchor='void native_legacy_display_late_probe(void);'
assert probe.count(anchor)==1 and probe.count('OSSafeReleaseNULL(surface);')==1
present=(local/'present.inc').read_text()
if d107 or d108 or d114:
    assert present.count('    root->release();')==1
    present='#include "'+str(local/'ufs107.inc')+'"\n'+present.replace('    root->release();','    if(valid)hesUfs107(reinterpret_cast<volatile uint32_t *>(native_legacy_gop_virtual));\n    root->release();')
    if d114:present=present.replace('ufs107.inc','bank114.inc').replace('hesUfs107','hesUfs114')
    if d144 or d145:
        import time
        target=int(os.environ.get('HES_RTC_TARGET', int(time.time())+140))
        if not 256 < target < 0xffffff00:raise ValueError('invalid RTC target')
        (out/'rtc-target').write_text(str(target)+'\n')
        present='#define HES_RTC_TARGET '+str(target)+'u\n'+present
    if d243:
        present='#define HES_USB_FAST_PRESENT 1\n'+present.replace('bank114.inc','reason243.inc').replace('hesUfs114','hesReason243')
    if d242:present=present.replace('bank114.inc','reason242.inc').replace('hesUfs114','hesReason242')
    if d241:present=present.replace('bank114.inc','reason241.inc').replace('hesUfs114','hesReason241')
    if d240:present=present.replace('bank114.inc','reason240.inc').replace('hesUfs114','hesReason240')
    if d239:present=present.replace('bank114.inc','reason239.inc').replace('hesUfs114','hesReason239')
    if d238:present=present.replace('bank114.inc','reason238.inc').replace('hesUfs114','hesReason238')
    if d237:present=present.replace('bank114.inc','reason237.inc').replace('hesUfs114','hesReason237')
    if d236:present=present.replace('bank114.inc','reason236.inc').replace('hesUfs114','hesReason236')
    if d235:present=present.replace('bank114.inc','reason235.inc').replace('hesUfs114','hesReason235')
    if d234:present=present.replace('bank114.inc','reason234.inc').replace('hesUfs114','hesReason234')
    if d233:present=present.replace('bank114.inc','reason233.inc').replace('hesUfs114','hesReason233')
    if d232:present=present.replace('bank114.inc','reason232.inc').replace('hesUfs114','hesReason232')
    if d231:present=present.replace('bank114.inc','reason231.inc').replace('hesUfs114','hesReason231')
    if d230:present=present.replace('bank114.inc','reason230.inc').replace('hesUfs114','hesReason230')
    if d229:present=present.replace('bank114.inc','reason229.inc').replace('hesUfs114','hesReason229')
    if d228:present=present.replace('bank114.inc','reason228.inc').replace('hesUfs114','hesReason228')
    if d227:present=present.replace('bank114.inc','reason227.inc').replace('hesUfs114','hesReason227')
    if d226:present=present.replace('bank114.inc','reason226.inc').replace('hesUfs114','hesReason226')
    if d225:present=present.replace('bank114.inc','reason225.inc').replace('hesUfs114','hesReason225')
    if d224:present=present.replace('bank114.inc','reason224.inc').replace('hesUfs114','hesReason224')
    if d223:present=present.replace('bank114.inc','reason223.inc').replace('hesUfs114','hesReason223')
    if d222:present=present.replace('bank114.inc','reason222.inc').replace('hesUfs114','hesReason222')
    if d221:present=present.replace('bank114.inc','reason221.inc').replace('hesUfs114','hesReason221')
    if d220:present=present.replace('bank114.inc','reason220.inc').replace('hesUfs114','hesReason220')
    if d219:present=present.replace('bank114.inc','reason219.inc').replace('hesUfs114','hesReason219')
    if d218:present=present.replace('bank114.inc','reason218.inc').replace('hesUfs114','hesReason218')
    if d217:present=present.replace('bank114.inc','reason217.inc').replace('hesUfs114','hesReason217')
    if d216:present=present.replace('bank114.inc','reason216.inc').replace('hesUfs114','hesReason216')
    if d215:present=present.replace('bank114.inc','reason215.inc').replace('hesUfs114','hesReason215')
    if d214:present=present.replace('bank114.inc','reason214.inc').replace('hesUfs114','hesReason214')
    if d213:present=present.replace('bank114.inc','reason213.inc').replace('hesUfs114','hesReason213')
    if d212:present=present.replace('bank114.inc','reason212.inc').replace('hesUfs114','hesReason212')
    if d211:present=present.replace('bank114.inc','reason211.inc').replace('hesUfs114','hesReason211')
    if d210:present=present.replace('bank114.inc','reason210.inc').replace('hesUfs114','hesReason210')
    if d209:present=present.replace('bank114.inc','reason209.inc').replace('hesUfs114','hesReason209')
    if d208:present=present.replace('bank114.inc','reason208.inc').replace('hesUfs114','hesReason208')
    if d207:present=present.replace('bank114.inc','reason207.inc').replace('hesUfs114','hesReason207')
    if d206:present=present.replace('bank114.inc','reason206.inc').replace('hesUfs114','hesReason206')
    if d205:present=present.replace('bank114.inc','reason205.inc').replace('hesUfs114','hesReason205')
    if d204:present=present.replace('bank114.inc','reason204.inc').replace('hesUfs114','hesReason204')
    if d203:present=present.replace('bank114.inc','reason203.inc').replace('hesUfs114','hesReason203')
    if d202:present=present.replace('bank114.inc','reason202.inc').replace('hesUfs114','hesReason202')
    if d201:present=present.replace('bank114.inc','reason201.inc').replace('hesUfs114','hesReason201')
    if d200:present=present.replace('bank114.inc','reason200.inc').replace('hesUfs114','hesReason200')
    if d199:present=present.replace('bank114.inc','reason199.inc').replace('hesUfs114','hesReason199')
    if d198:present=present.replace('bank114.inc','reason198.inc').replace('hesUfs114','hesReason198')
    if d197:present=present.replace('bank114.inc','reason197.inc').replace('hesUfs114','hesReason197')
    if d196:present=present.replace('bank114.inc','reason196.inc').replace('hesUfs114','hesReason196')
    if d195:present=present.replace('bank114.inc','reason195.inc').replace('hesUfs114','hesReason195')
    if d194:present=present.replace('bank114.inc','reason194.inc').replace('hesUfs114','hesReason194')
    if d193:present=present.replace('bank114.inc','reason193.inc').replace('hesUfs114','hesReason193')
    if d192:present=present.replace('bank114.inc','reason192.inc').replace('hesUfs114','hesReason192')
    if d191:present=present.replace('bank114.inc','reason191.inc').replace('hesUfs114','hesReason191')
    if d190:present=present.replace('bank114.inc','reason190.inc').replace('hesUfs114','hesReason190')
    if d189:present=present.replace('bank114.inc','reason189.inc').replace('hesUfs114','hesReason189')
    if d188:present=present.replace('bank114.inc','reason188.inc').replace('hesUfs114','hesReason188')
    if d187:present=present.replace('bank114.inc','reason187.inc').replace('hesUfs114','hesReason187')
    if d186:present=present.replace('bank114.inc','reason186.inc').replace('hesUfs114','hesReason186')
    if d185:present=present.replace('bank114.inc','reason185.inc').replace('hesUfs114','hesReason185')
    if d184:present=present.replace('bank114.inc','reason184.inc').replace('hesUfs114','hesReason184')
    if d183:present=present.replace('bank114.inc','reason183.inc').replace('hesUfs114','hesReason183')
    if d182:present=present.replace('bank114.inc','reason182.inc').replace('hesUfs114','hesReason182')
    if d181:present=present.replace('bank114.inc','reason181.inc').replace('hesUfs114','hesReason181')
    if d180:present=present.replace('bank114.inc','reason180.inc').replace('hesUfs114','hesReason180')
    if d179:present=present.replace('bank114.inc','reason179.inc').replace('hesUfs114','hesReason179')
    if d178:present=present.replace('bank114.inc','reason178.inc').replace('hesUfs114','hesReason178')
    if d177:present=present.replace('bank114.inc','reason177.inc').replace('hesUfs114','hesReason177')
    if d176:present=present.replace('bank114.inc','reason176.inc').replace('hesUfs114','hesReason176')
    if d175:present=present.replace('bank114.inc','reason175.inc').replace('hesUfs114','hesReason175')
    if d174:present=present.replace('bank114.inc','reason174.inc').replace('hesUfs114','hesReason174')
    if d173:present=present.replace('bank114.inc','reason173.inc').replace('hesUfs114','hesReason173')
    if d172:present=present.replace('bank114.inc','reason172.inc').replace('hesUfs114','hesReason172')
    if d171:present=present.replace('bank114.inc','reason171.inc').replace('hesUfs114','hesReason171')
    if d170:present=present.replace('bank114.inc','reason170.inc').replace('hesUfs114','hesReason170')
    if d169:present=present.replace('bank114.inc','reason169.inc').replace('hesUfs114','hesReason169')
    if d168:present=present.replace('bank114.inc','reason168.inc').replace('hesUfs114','hesReason168')
    if d167:present=present.replace('bank114.inc','reason167.inc').replace('hesUfs114','hesReason167')
    if d166:present=present.replace('bank114.inc','reason166.inc').replace('hesUfs114','hesReason166')
    if d165:present=present.replace('bank114.inc','reason165.inc').replace('hesUfs114','hesReason165')
    if d164:present=present.replace('bank114.inc','reason164.inc').replace('hesUfs114','hesReason164')
    if d159:present=present.replace('bank114.inc','reason159.inc').replace('hesUfs114','hesReason159')
    if d157:present=present.replace('bank114.inc','reason157.inc').replace('hesUfs114','hesReason157')
    if d156:present=present.replace('bank114.inc','reason156.inc').replace('hesUfs114','hesReason156')
    if d155:present=present.replace('bank114.inc','reason155.inc').replace('hesUfs114','hesReason155')
    if d154:present=present.replace('bank114.inc','reason154.inc').replace('hesUfs114','hesReason154')
    if d153:present=present.replace('bank114.inc','reason153.inc').replace('hesUfs114','hesReason153')
    if d152:present=present.replace('bank114.inc','reason152.inc').replace('hesUfs114','hesReason152')
    if d151:present=present.replace('bank114.inc','reason151.inc').replace('hesUfs114','hesReason151')
    if d150:present=present.replace('bank114.inc','reason150.inc').replace('hesUfs114','hesReason150')
    if d149:present=present.replace('bank114.inc','reason149.inc').replace('hesUfs114','hesReason149')
    if d148:present=present.replace('bank114.inc','reason148.inc').replace('hesUfs114','hesReason148')
    if d147:present=present.replace('bank114.inc','reason147.inc').replace('hesUfs114','hesReason147')
    if d146:present=present.replace('bank114.inc','reason146.inc').replace('hesUfs114','hesReason146')
    if d145:present=present.replace('bank114.inc','reason145.inc').replace('hesUfs114','hesReason145')
    if d144:present=present.replace('bank114.inc','reason144.inc').replace('hesUfs114','hesReason144')
    if d143:present=present.replace('bank114.inc','reason143.inc').replace('hesUfs114','hesReason143')
    if d142:present=present.replace('bank114.inc','reason142.inc').replace('hesUfs114','hesReason142')
    if d141:present=present.replace('bank114.inc','reason141.inc').replace('hesUfs114','hesReason141')
    if d139:present='#define HES_PRE139 1\n'+present
    if d138:present='#define HES_PRE138 1\n'+present
    if d137:present='#define HES_PRE137 1\n'+present
    if d136:present='#define HES_PRE136 1\n'+present
    if d135:present='#define HES_PRE135 1\n'+present
    if d134:present='#define HES_PRE134 1\n'+present
    if d133:present='#define HES_PRE133 1\n'+present
    if d132:present='#define HES_PRE132 1\n'+present
    if d131:present='#define HES_PRE131 1\n'+present
    if d130:present='#define HES_PRE130 1\n'+present
    if d129:present='#define HES_PRE129 1\n'+present
    if d128:present='#define HES_PRE128 1\n'+present
    if d127:present='#define HES_PRE127 1\n'+present
    if d126:present='#define HES_PRE126 1\n'+present
    if d125:present='#define HES_PRE125 1\n'+present
    if d124:present='#define HES_PRE124 1\n'+present
    if d122:present='#define HES_PRE122 1\n'+present
    if os.getenv('HES_PASSIVE_LINK')=='1':
        present='#define HES_PASSIVE_LINK 1\n'+present
    if os.getenv('HES_EXIT_RECORD')=='1':
        if not passive: raise ValueError('Exit record requires passive diagnostics')
        present='#define HES_EXIT_RECORD 1\n'+present
    if os.getenv('HES_ACTIVE_BATCH')=='1':
        assert d121 and passive and all(os.getenv(k)=='1' for k in ('HES_D126','HES_RAM_STATUS','HES_RAM_RETURN','HES_EXIT_RECORD','HES_PASSIVE_RELEASE'))
        if os.getenv('HES_UFS_MCQ')=='1':
            assert all(os.getenv(k)=='1' for k in ('HES_JOINT_USB','HES_STORE_PROBE','HES_DESKTOP','HES_SYSTEM_ROOT'))
            if os.getenv('HES_UFS_WIDE')=='1':
                assert os.getenv('HES_QUIET_BOOT')=='1'
                generic='true' if os.getenv('HES_GENERIC_DMA')=='1' else 'false'
                present='static constexpr bool hesGenericDMA='+generic+';\n'+present
                present='#define HES_UFS_WIDE 1\n'+present
            if os.getenv('HES_UFS_PIN_ROUTES')=='1':present='#define HES_UFS_PIN_ROUTES 1\n'+present
            present='#define HES_UFS_MCQ 1\n'+present
            if os.getenv('HES_UFS_IDLE_OPP')=='1':present='#define HES_UFS_IDLE_OPP 1\n'+present
        if os.getenv('HES_STORE_PROBE')=='1':present='#define HES_STORE_PROBE 1\n'+present
        if os.getenv('HES_DESKTOP')=='1':present='#define HES_DESKTOP 1\n'+present
        if os.getenv('HES_HWSCHED_RENDER')=='1':present='#define HES_HWSCHED_RENDER 1\n'+present
        if os.getenv('HES_METAL')=='1':present='#define HES_SCANOUT_SYNC 1\n'+present
        if os.getenv('HES_JOINT_USB')=='1':present='#define HES_JOINT_USB 1\n'+present
        if os.getenv('HES_JOINT_USB')=='1' and os.getenv('HES_GOODIX')=='1':
            present='#define HES_TOUCH_GPI 1\n'+present
        present='#define HES_ACTIVE_BATCH 1\n'+present
        if os.getenv('HES_SYSTEM_ROOT')=='1':present='#define HES_SYSTEM_ROOT 1\n'+present
    if d121:present='#define HES_PRE121 1\n'+present
    if d120:present='#define HES_PRE120 1\n'+present
    if d119:present='#define HES_PRE119 1\n'+present
    if d118 or d119 or d120 or d121:present=present.replace('bank114.inc','check118.inc').replace('hesUfs114','hesRun118')
    if d121 and os.getenv("HES_RAM_RETURN")=="1":
        assert os.getenv("HES_RAM_STATUS")=="1" and os.getenv("HES_EXIT_RECORD")=="1"
        assert present.count('hesRun118(')==1
        present='#define HES_RAM_RETURN 1\n'+present.replace('hesRun118(', 'hesRunAndReturn(')
    if d117:present=present.replace('bank114.inc','hold117.inc').replace('hesUfs114','hesHold117')
    if d108:present=present.replace('ufs107.inc','smmu108.inc').replace('hesUfs107','hesUfs108')
# A rendered desktop owns the framebuffer from its first successful transfer.
transfer='    native_legacy_transfer_calls = native_legacy_transfer_calls + 1;'
assert probe.count(transfer)==1
probe=probe.replace('volatile uint32_t native_legacy_transfer_calls;', 'volatile uint32_t native_legacy_transfer_calls; static unsigned hesDesktopFrame;')
handoff = '    if(status==kIOReturnSuccess && bytes && !__atomic_exchange_n(&hesDesktopFrame,1u,__ATOMIC_ACQ_REL)){\n'
if os.getenv('HES_DESKTOP')=='1':
    # Bits 0..9 record process events. Bit 10 denotes a successful nonempty
    # display transfer even when the first frame only contains black pixels.
    probe=probe.replace('static unsigned hesDesktopFrame;', 'static unsigned hesDesktopFrame; extern unsigned hes_gui_events;')
    handoff+='        __atomic_fetch_or(&hes_gui_events,1u<<10,__ATOMIC_RELEASE);\n'
    retired='native_legacy_retirement_calls = native_legacy_retirement_calls + 1;'
    assert probe.count(retired)==1
    probe=probe.replace(retired,retired+'\n    hes_note_frame(13);')
    probe='extern "C" void hes_note_frame(unsigned);\n'+probe
probe=probe.replace(transfer, transfer+'\n'+handoff+'    }')
if os.getenv('HES_QUIET_BOOT')=='1':
    assert d121 and os.getenv('HES_DESKTOP')=='1' and os.getenv('HES_SYSTEM_ROOT')=='1'
    call='    if(valid)hesRunAndReturn(reinterpret_cast<volatile uint32_t *>(native_legacy_gop_virtual));'
    assert present.count(call)==1
    present=present.replace(call,'').replace('n<=frames;n++','n<=hesBootFrames;n++')
    present=present.replace('for(unsigned i=0;i<2;i++){\n        hes_frame_state','for(unsigned i=0;i<1;i++){\n        hes_frame_state')
    present='static constexpr unsigned hesBootFrames=1;\n'+present
    release='    for(unsigned i=0;i<2;i++){\n        if(maps[i])'
    assert present.count(release)==1
    present='#define HES_QUIET_BOOT 1\nextern "C" void hes_first_mark(unsigned);\nextern "C" uint64_t hes_first_event[5];\n'+present.replace(release,
        '    if(valid && hes_frame_state==8)hesRunAndReturn(reinterpret_cast<volatile uint32_t *>(maps[0]->getVirtualAddress()));\n'+release)
probe=probe.replace(anchor,present+anchor)
probe=probe.replace('    OSSafeReleaseNULL(surface);','')
probe=probe.replace('                        native_legacy_stage = 10;', """                        native_legacy_stage = 10;
                        hes_frame_state=1;
                        thread_t worker=nullptr;
                        if(kernel_thread_start(hes_strip_worker,surface,&worker)==KERN_SUCCESS){
                            thread_deallocate(worker);
                            surface=nullptr;
                            // Let setconf wait for the UUID while the worker publishes media.
                        }
                        OSSafeReleaseNULL(surface);""")
i=probe.rindex('    native_legacy_display_checkpoint();')
probe=probe[:i]+'    OSSafeReleaseNULL(surface);\n'+probe[i:]
if d212 or d213 or d214 or d215 or d216 or d217 or d218 or d219 or d220 or d221 or d222 or d223 or d224 or d225 or d226 or d227 or d228 or d229 or d230 or d231 or d232 or d233 or d234 or d235 or d236 or d237 or d238 or d239 or d240 or d241 or d242 or d243:
    probe='extern "C" void hes_dwc3_init(void) __asm__("__GLOBAL__sub_I_HesDwc3.cpp");\n'+probe.replace('    native_gop_presenter_static_init();','    native_gop_presenter_static_init();\n    hes_dwc3_init();')
    (out/'HesDwc3.cpp').write_bytes((local.parent/'usb'/('HesDwc3_243.cpp' if d243 else 'HesDwc3_242.cpp' if d242 else 'HesDwc3_241.cpp' if d241 else 'HesDwc3_240.cpp' if d240 else 'HesDwc3_239.cpp' if d239 else 'HesDwc3_238.cpp' if d238 else 'HesDwc3_237.cpp' if d237 else 'HesDwc3_236.cpp' if d236 else 'HesDwc3_235.cpp' if d235 else 'HesDwc3_234.cpp' if d234 else 'HesDwc3_233.cpp' if d233 else 'HesDwc3_232.cpp' if d232 else 'HesDwc3_231.cpp' if d231 else 'HesDwc3_230.cpp' if d230 else 'HesDwc3_229.cpp' if d229 else 'HesDwc3_228.cpp' if d228 else 'HesDwc3_227.cpp' if d227 else 'HesDwc3_226.cpp' if d226 else 'HesDwc3_225.cpp' if d225 else 'HesDwc3_224.cpp' if d224 else 'HesDwc3_223.cpp' if d223 else 'HesDwc3_222.cpp' if d222 else 'HesDwc3_221.cpp' if d221 else 'HesDwc3_220.cpp' if d220 else 'HesDwc3_215.cpp' if d215 or d216 or d217 or d218 or d219 else 'HesDwc3_213.cpp' if d213 or d214 else 'HesDwc3.cpp')).read_bytes())
if os.getenv('HES_DATA_ROOT')=='1':
    probe=probe.replace('    IOService *display = pendingLegacyDisplay;', '    extern void native_keystore_probe(void);\n    native_keystore_probe();\n    IOService *display = pendingLegacyDisplay;')
    probe=probe.replace('    native_keystore_probe();','    native_keystore_probe();\n    extern void sheng_ethernet_probe(void);\n    sheng_ethernet_probe();')
    eth=(pkg/'ShengEthernet.cpp').read_text()
    eth=eth.replace('extern "C" void iceland_power_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));','extern "C" void hes_record(const char *);')
    eth=eth.replace('iceland_power_log(', 'IOLog(').replace('if (iceland_wifi_menu_uc_opened) iceland_wifi_menu_uc_opened();','')
    eth=eth.replace('thread_terminate(current_thread());','{ char msg[64]; snprintf(msg,sizeof(msg),"EN0 state=%d",sheng_ethernet_state); hes_record(msg); thread_terminate(current_thread()); return; }')
    (out/'ShengEthernet.cpp').write_text(eth)
    aks=(pkg/'KeyStoreProbe.cpp').read_text()
    aks=aks[:aks.index('static void aks_publish(void)')]+"""void hes_record(const char *);
static void aks_publish(void) {
    if (native_aks_calls > 12) return;
    char line[96];
    snprintf(line, sizeof(line), "AKS opens=%u calls=%u", native_aks_opens, native_aks_calls);
    hes_record(line);
}
"""+aks[aks.index('// The identity that keys software wrapping'):]
    aks=aks[:aks.index('volatile uint32_t native_keystore_stage;')]+"""void native_keystore_probe(void) {
    native_keyevents_probe();
    char line[96];
    snprintf(line, sizeof(line), "AKS stage=%u status=%x", native_keyevents_stage, (unsigned)native_keyevents_status);
    hes_record(line);
}
}
"""
    aks=aks.replace('    native_aks_calls = native_aks_calls + 1;', """    native_aks_calls = native_aks_calls + 1;
    if (native_aks_calls <= 12 || (result && native_aks_calls <= 64)) {
        char line[96];
        snprintf(line, sizeof(line), "AKS selector=%u rc=%x call=%u", selector, (unsigned)result, native_aks_calls);
        hes_record(line);
    }""").replace('    aks_publish();\n}\nstatic void native_keyevents_probe','}\nstatic void native_keyevents_probe')
    (out/'KeyStoreProbe.cpp').write_text(aks)
# The HES panel has no Iceland DP head or Iceland backlight controller.
dp=probe.index('                        // Start SM8850P DisplayPort Alt Mode')
probe=probe[:dp]+probe[probe.index('\n                        return;',dp):]
power=probe.index('        if (status == kIOReturnSuccess && iceland_backlight_display_power) {')
probe=probe[:power]+probe[probe.index('\n        }',power)+len('\n        }'):]
probe='\n'.join(line for line in probe.split('\n') if not line.startswith((
    'static IOService *activeDpOutDisplay,', 'extern "C" void iceland_power_log(',
    'extern "C" void iceland_backlight_display_power(', 'extern "C" void iceland_dp_init(')))
assert not any(name in probe for name in ('iceland_dp_init','iceland_backlight_display_power','iceland_power_log','activeDpOut'))
(out/'HesProbe.cpp').write_text(probe)
builder=pkg/'build-iceland-legacy-display.py'
s=builder.read_text().split('    # 5. Compile AppleKeyStoreState')[0]
sheng=root/'sheng/scripts/legacy-display-26C5035r.json'
other=json.loads(sheng.read_text())
for key in ('kernelcache_sha256','collection_slide','slots'):
    assert abi[key]==other[key],key
notify='_native_legacy_relbufinfo_notify_dispatch'
abi['bindings'][notify]=other['bindings'][notify]
(out/'combined.json').write_text(json.dumps(abi))
s=s.replace("gop_dir / 'NativeGOPPresenter.cpp'", "out / 'NativeGOPPresenter.cpp'")
s=s.replace("pkg / 'legacy-display-26C5035r.json'", "out / 'combined.json'")
# Resolve optional weak function addresses as absent on the CPU-only build.
import re
def cpu_only(text):
    if os.getenv('HES_DESKTOP')=='1' and 'native_legacy_transfer_observed(' in text:
        if os.getenv('HES_METAL')=='1':
            # Only the CPU fallback reaches here, after the asynchronous GPU
            # offer declined and the source mapping passed all bounds checks.
            flush='        flush_dcache64((addr64_t)source->getVirtualAddress(),(unsigned)source->getLength(),false);'
            if text.count(flush)!=1:raise ValueError('HES CPU scanout cache anchor')
            probe=(local/'surface_probe.inc').read_text()
            # A pending writer may precede registration of a vblank client.
            # Keep the existing timer alive until the queue head is retried.
            wanted='    bool vsyncWanted() const {'
            if text.count(wanted)!=1:raise ValueError('HES vblank retry anchor')
            text=text.replace(wanted,wanted+'\n        if(timedKickDeferred)return true;')
            if os.getenv('HES_HWSCHED_RENDER')=='1':
                anchor='            installBootDimensions((uint32_t)video.v_width,(uint32_t)video.v_height);'
                assert text.count(anchor)==1
                text='extern "C" void hesDisplayReadback(unsigned,unsigned,unsigned long long,unsigned);\n'+text.replace(
                    anchor,'            hesDisplayReadback(1,0,mapping->getPhysicalAddress(),video.v_rowBytes);\n'+anchor)
                probe+='\n        if(hesSample)hesDisplayReadback(2,copyId,bootMapping->getPhysicalAddress(),video.v_rowBytes);\n'
            proto='extern "C" bool native_adreno_surface_fence('
            if text.count(proto)!=1:raise ValueError('HES surface query anchor')
            text=text.replace(proto,'''extern "C" bool hes_surface_state(uint64_t,uint64_t,uint64_t,uint64_t,
    NativeAdrenoSurfaceFenceInfo *,uint64_t *,uint32_t *);
extern "C" void hes_adreno840_irq_diag(uint32_t *);
extern "C" bool hes_offline_frames();
extern "C" void hes_black_frame(volatile unsigned *,unsigned long long,unsigned,unsigned,unsigned,
    unsigned,unsigned,unsigned,unsigned,const char *,const unsigned *);
'''+proto)
            # This state belongs to the pending head. Disconnect and timeout
            # must discard it even when the family reuses a request address.
            text=text.replace(wanted,'    uint64_t hesDeferredRings=0;\n'+wanted)
            for obj in ('','d->'):
                reset=' '+obj+'snapshotPin.cancelPendingWork();'
                if text.count(reset)!=1:raise ValueError('HES pending reset anchor')
                text=text.replace(reset,reset+obj+'hesDeferredRings=0;')
            text=('#include <stdint.h>\nextern "C" void hes_record(const char *);\nextern "C" uint64_t hes_wait_scanout(void);\nextern "C" bool hes_retry_writer(unsigned,unsigned,bool);\n'
                  +text.replace(flush,probe+flush))
            # Count pixels as the mapped source is read. Do not read it again
            # after retirement or include bytes from stride padding.
            start=text.index('static bool convertHalfRows(')
            end=text.index('\n}',start)+2
            func=text[start:end]
            store='            out[x]=0xff000000u|(rv<<16)|(gv<<8)|bv;'
            assert func.count(store)==1 and func.count('return true;')==1
            assert func.count('uint32_t height) {')==1
            audited=func.replace('static bool convertHalfRows(', 'static bool hesAuditHalfRows(')
            audited=audited.replace('uint32_t height) {', '''uint32_t height,unsigned copyId,
        unsigned &raw,unsigned &alpha,unsigned &lit,unsigned *bounds) {
    unsigned peak=0,left=width,top=height,right=0,bottom=0,first=0,changes=0;
    raw=alpha=lit=0;''')
            audited=audited.replace(store,store+'''
            raw+=bool(p&0x00007fff7fff7fffULL);
            alpha+=bool((p>>48)&0x7fff);
            if(rv|gv|bv){
                const unsigned rgb=(rv<<16)|(gv<<8)|bv;
                if(!lit)first=rgb;
                changes+=rgb!=first;
                ++lit;
                if(x<left)left=x;
                if(x>right)right=x;
                if(y<top)top=y;
                bottom=y;
            }
            if(rv>peak)peak=rv;
            if(gv>peak)peak=gv;
            if(bv>peak)peak=bv;''')
            audited=audited.replace('    return true;','''    if(lit){
        bounds[0]=left;bounds[1]=top;bounds[2]=right;bounds[3]=bottom;
    }
    if(!copyId)return true;
    char line[96];
    if(lit){
        snprintf(line,sizeof(line),"MARK BOX %u xy=%u,%u-%u,%u rgb=%06x other=%u",
            copyId,left,top,right,bottom,first,changes);
        hes_record(line);
    }
    snprintf(line,sizeof(line),"MARK PIX %u raw=%u alpha=%u lit=%u peak=%u pitch=%llu",
        copyId,raw,alpha,lit,peak,(unsigned long long)srcStride);
    hes_record(line);
    return true;''')
            # Sample adjacent audited and regular copies. Time CPU stores only,
            # before BOX/PIX logging, without a barrier halfway down the screen.
            def timed_rows(body,kind):
                loop='    for(uint32_t y=0;y<height;++y) {'
                assert body.count(loop)==1
                body=body.replace(') {',',unsigned timingId=0) {',1)
                body=body.replace(loop, '''    const uint64_t begin=timingId?mach_absolute_time():0;
    uint64_t middle=begin;
'''+loop+'''
        if(timingId && y==height/2)middle=mach_absolute_time();''')
                marker='    if(lit){\n        bounds' if kind else '    return true;'
                assert body.count(marker)==1
                return body.replace(marker,'''    if(timingId){
        const uint64_t finish=mach_absolute_time();
        uint64_t upper=0,lower=0;
        absolutetime_to_nanoseconds(middle-begin,&upper);
        absolutetime_to_nanoseconds(finish-middle,&lower);
        char timing[96];
        snprintf(timing,sizeof(timing),"MARK ROWS %u audit=@ us=%llu/%llu",timingId,
            (unsigned long long)(upper/1000),(unsigned long long)(lower/1000));
        hes_record(timing);
    }
'''.replace('@',str(kind))+marker)
            text=text[:start]+timed_rows(func,0)+'\n'+timed_rows(audited,1)+text[end:]
            call='if(!convertHalfRows('
            assert text.count(call)==1
            at=text.index(call)
            stop=text.index(')) {',at)
            args=text[at+len(call):stop]
            text=(text[:at]+'const unsigned hesTiming=(hesSample || (copyId>8 && copyId<=257 && !((copyId-1)&(copyId-2))))?copyId:0;\n            unsigned hesRaw=0,hesAlpha=0,hesLit=0,hesBounds[4]={};\n            if(!(hesAudit ? hesAuditHalfRows('+
                  args+',hesSample?copyId:0,hesRaw,hesAlpha,hesLit,hesBounds,hesTiming) : convertHalfRows('+args+',hesTiming))) {'+text[stop+4:])
            if os.getenv('HES_HWSCHED_RENDER')=='1':
                field='    void *shadow=nullptr;'
                assert text.count(field)==1
                text=text.replace(field,'    HesStage hesStage;\n'+field)
                # Non-half presenters, power changes and any other framebuffer
                # writers invalidate the saved image before it can be reused.
                for anchor in ('if(!native_legacy_fill_pixels(',
                               'if(!logicalPM)return IOMobileFramebufferLegacy::setPowerState(',
                               'shadowValid=false;gpuRequest=request;', 'bootMapping=mapping;mapping=nullptr;'):
                    assert text.count(anchor)==1,anchor
                    text=text.replace(anchor,'hesStage.invalidate();\n            '+anchor)
                anchor='noteSurface(surface,memory);\n        if(half) {'
                assert text.count(anchor)==1
                text=text.replace(anchor,'if(!nativeFull || !half)hesStage.invalidate();\n        '+anchor)
                begin=text.index('static bool convertHalfRows(')
                text=text[:begin]+(local/'hes_stage.inc').read_text()+text[begin:]
                first=text.index('            if(!(hesAudit ? hesAuditHalfRows(')
                barrier=text.index('            __asm__ volatile("dsb sy"',first)
                end=text.index('\n',barrier)
                part=text[first:barrier]
                dest='reinterpret_cast<volatile void *>(bootMapping->getVirtualAddress()),bootMapping->getLength()'
                assert part.count(dest)==2 and part.count('OSSafeReleaseNULL(source);')==1
                part=part.replace(dest,'hesTarget,bootMapping->getLength()').replace(
                    'OSSafeReleaseNULL(source);','if(hesScratch){hesStage.release();} OSSafeReleaseNULL(source);')
                text=text[:first]+'''            volatile uint32_t *hesOut=reinterpret_cast<volatile uint32_t *>(bootMapping->getVirtualAddress());
            if(hes_offline_frames())hesStage.invalidate();
            uint32_t *hesScratch=hesStage.acquire(width,height,video.v_rowBytes,bootMapping->getLength());
            volatile uint32_t *hesTarget=hesScratch?hesScratch:hesOut;
'''+part+'''            const uint64_t hesStart=hesTiming?mach_absolute_time():0;
            const unsigned hesBytes=hesScratch?hesStage.present(hesOut):0;
'''+text[barrier:end]+'''
            if(hesScratch)hesStage.release();
            if(hesTiming){
                uint64_t ns=0;
                absolutetime_to_nanoseconds(mach_absolute_time()-hesStart,&ns);
                char line[80];
                snprintf(line,sizeof(line),"MARK PRESENT %u staged=%u us=%llu",hesTiming,
                    hesScratch?1u:0u,(unsigned long long)(ns/1000));
                hes_record(line);
                if(hesScratch){
                    snprintf(line,sizeof(line),"MARK DIRTY %u bytes=%u",hesTiming,hesBytes);
                    hes_record(line);
                }
            }'''+text[end:]
        # Preserve conditional GPU completion, including its failure branch.
        for length,count in [('blankLength',1),('length',3),('gpuLength',2)]:
            transfer=f'native_legacy_transfer_observed(kIOReturnSuccess,request,{length})'
            assert text.count(transfer)==count, (length,text.count(transfer))
            note='hes_note_frame(12)'
            if length=='blankLength':
                note='hes_boot_blank(reinterpret_cast<volatile unsigned *>(bootMapping->getVirtualAddress()),bw,bh,blank.v_rowBytes)'
            if length=='length':
                # All three CPU copies have checked PE_Video, bootMapping and
                # destination bounds. The async GPU and blank paths do not.
                sample=('hes_scanout_sample(reinterpret_cast<const volatile unsigned *>('
                        'bootMapping->getVirtualAddress()),bootMapping->getLength(),'
                        'width,height,video.v_rowBytes,!nativeFull?1u:half?2u:3u)')
                note=f'{note},{sample}'
            text=text.replace(transfer,f'({note},{transfer})')
        # Measure the half-float source while its validated mapping is still
        # retained. No pointer from this scope is stored by the observer.
        release='            shadowValid=false;OSSafeReleaseNULL(source);transferred=true;countFormat(9);'
        half_note=f'hes_note_frame(12),{sample},'
        if text.count(release)!=1 or text.count(half_note)!=3:raise ValueError('HES half-copy anchors')
        at=text.index(release)
        before=text[:at]
        after=text[at:].replace(half_note,'hes_note_frame(12),',1)
        if os.getenv('HES_METAL')=='1':
            after='''            if(hesAudit)hes_black_frame(reinterpret_cast<volatile unsigned *>(bootMapping->getVirtualAddress()),
                bootMapping->getLength(),width,height,video.v_rowBytes,copyId,hesRaw,hesAlpha,hesLit,hesFenceRow,hesBounds);
'''+after
        if os.getenv('HES_HWSCHED_RENDER')=='1':
            after='            if(hesSample)hesDisplayReadback(3,copyId,bootMapping->getPhysicalAddress(),video.v_rowBytes);\n'+after
        text=before+'''            hes_compare_half(reinterpret_cast<const volatile unsigned *>(bootMapping->getVirtualAddress()),
                bootMapping->getLength(),width,height,video.v_rowBytes,reinterpret_cast<const void *>(source->getVirtualAddress()),
                source->getLength(),sourceStride,halfTable());
'''+after
        text=('extern "C" void hes_boot_blank(volatile unsigned *,unsigned,unsigned,unsigned);\n'
              'extern "C" void hes_compare_half(const volatile unsigned *,unsigned long long,unsigned,unsigned,unsigned,const void *,unsigned long long,unsigned long long,const unsigned char *);\n'
              'extern "C" void hes_scanout_sample(const volatile unsigned *,unsigned long long,unsigned,unsigned,unsigned,unsigned);\n'
              'extern "C" void hes_note_frame(unsigned);\n'+text)
    if os.getenv('HES_DPU')=='1' and 'native_legacy_transfer_observed(' in text:
        import runpy
        text=runpy.run_path(str(local/'dpu_presenter.py'))['inject'](text)
    # Linear GOP has no UBWC backend. Match only optional companion hooks,
    # leaving the normal display registration and scanout callbacks intact.
    text=re.sub(r'&(native_dpu_(?:set_scanout_slot|ubwc_ready|retain_ubwc_companion|ubwc_companion_matches))\b',
                r'static_cast<decltype(&\1)>(nullptr)',text)
    return re.sub(r'&((?:native_adreno_|native_gpu_trace_)\w+)',r'static_cast<decltype(&\1)>(nullptr)',text)
# Keep the kernel recipe's optimization level. Iceland's -Oz merges named
# storage counters and locks into __MergedGlobals, breaking fileset audits.
assert s.count("cmd += ['-Oz', '-Wall'")==2
s=s.replace("cmd += ['-Oz', '-Wall'", "cmd += ['-Wall'")
# Iceland now selects an external DisplayPort fork. HES uses the internal GOP panel.
assert s.count("dp_dir = pkg / 'dp'")==1
s=s.replace("dp_dir = pkg / 'dp'", "dp_dir = gop_dir")
s=s.replace('disp_text = disp_orig.read_text()', 'disp_text = cpu_only(disp_orig.read_text())')
(out/'NativeGpuTrace.h').write_text(cpu_only((root/'upstream/drivers/GopFramebuffer/NativeGpuTrace.h').read_text()))
s=s.replace("-Wno-unused-but-set-global","-Wno-unused-but-set-variable")
s=s.replace("tree / 'build/native-legacy-display'",repr(out).replace('PosixPath','Path')).replace("tree / 'drivers/GopFramebuffer'","Path('"+str(root/"upstream/drivers/GopFramebuffer")+"')")
s=s.replace("gop_dir / 'NativeGOPPresenter.cpp'", "out / 'NativeGOPPresenter.cpp'")
s=s.replace("pkg / 'IcelandLegacyDisplayProbe.cpp'","out / 'HesProbe.cpp'")
s=s[:s.index('    dpu_src =')]+s[s.index('    support_src ='):]
if os.getenv('HES_DATA_ROOT')=='1':
    import subprocess
    ionet=root/'private/sm8850-ref/IONetworkingFamily-188'
    assert subprocess.check_output(['git','-C',ionet,'rev-parse','HEAD'],text=True).strip()=='bb910e2b458939f6b1f53c0fa6907f258b431ea4'
    recipe=builder.read_text().split('    # 6b. Compile ShengEthernet')[1]
    recipe=recipe[recipe.index('    eth_out ='):recipe.index('    # 6b. NativeSoftGpu')]
    recipe=recipe.replace("tree / '.cache/IONetworkingFamily-188'", "Path("+repr(str(ionet))+")").replace("pkg / 'ShengEthernet.cpp'","out / 'ShengEthernet.cpp'")
    s+=recipe
s+='''
    compile_cpp(pkg.parent.parent/'hes/display/HesBoardHooks.cpp',out/'HesBoardHooks.o',('-DHES_GOODIX=1',) if os.getenv('HES_GOODIX')=='1' else ())
    archive=out/'libHesDisplay.a'
    archive.unlink(missing_ok=True)
    files=[disp_late,gop_late,out/'HesBoardHooks.o',out/'IcelandLegacyDisplayProbe.o',out/'LegacyDisplaySupport27.o',out/'original-bindings.o',out/'original-addresses.o']
    if os.getenv('HES_DPU')=='1':
        compile_cpp(pkg.parent.parent/'hes/display/HesDpu.cpp',out/'HesDpu.o')
        files.append(out/'HesDpu.o')
    if os.getenv('HES_REV') in ('212','213','214','215','216','217','218','219','220','221','222','223','224','225','226','227','228','229','230','231','232','233','234','235','236','237','238','239','240','241','242','243'):
        compile_cpp(out/'HesDwc3.cpp',out/'HesDwc3.o')
        make_late(objcopy,out/'HesDwc3.o',out/'HesDwc3.late.o','HesDwc3.cpp')
        files.append(out/'HesDwc3.late.o')
    if os.getenv('HES_REV') in ('215','216','217','218','219','220','221','222','223','224','225','226','227','228','229','230','231','232','233','234','235','236','237','238','239','240','241','242','243'):
        import runpy
        build=runpy.run_path(str(pkg.parent.parent/'hes/usb/build_xdci.py'))['build']
        files.extend(build(pkg,out,slide,abi['kernelcache_sha256'],PURE_TARGET,objcopy,compile_cpp,assemble,make_late,object_symbols,object_vtable,discriminator,require))
    if os.getenv("HES_ACTIVE_BATCH")=="1":
        import runpy
        files.extend(runpy.run_path(str(pkg.parent.parent/"hes/system/build_storage.py"))["build"](tree,out,pkg,compile_cpp,make_late,objcopy))
    if os.getenv('HES_DATA_ROOT')=='1':
        compile_cpp(pkg.parent.parent/'upstream/drivers/AppleKeyStoreState/NativeKeyStoreEvents.cpp',out/'NativeKeyStoreEvents.o')
        make_late(objcopy,out/'NativeKeyStoreEvents.o',out/'NativeKeyStoreEvents.late.o','NativeKeyStoreEvents.cpp')
        compile_cpp(out/'KeyStoreProbe.cpp',out/'KeyStoreProbe.o')
        files.extend([out/'NativeKeyStoreEvents.late.o',out/'KeyStoreProbe.o',eth_late,eth_out/'eth-bindings.o',eth_out/'eth-addresses.o'])
    if os.getenv("HES_GOODIX")=="1":
        import runpy
        adapter=runpy.run_path(str(pkg.parent.parent/"hes/package/build_goodix.py"))
        files.extend(adapter["build"](dict(globals(),**locals())))
    run(['xcrun','ar','rcs',archive,*files])
    print('Verified slots',len(slots),'bindings',len(bindings),archive)
main()
'''
sys.argv=[str(builder),'--tree',str(tree),'--device',str(pkg.parent)]
import runpy
relocate=runpy.run_path(str(root/'hes/package/recipe.py'))['relocate']
s=relocate(s,root,True)
exec(compile(s,str(builder),'exec'),{'__file__':str(builder),'cpu_only':cpu_only})
if passive and os.getenv('HES_PASSIVE_PACKAGE')!='1': sys.exit(0)  # Preserve the published display archive.
import shutil
target=tree/'build/native-legacy-display'
target.mkdir(parents=True,exist_ok=True)
archive=target/'libNativeLegacyDisplay.late.a'
shutil.copyfile(out/'libHesDisplay.a',archive)
def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()
sources=[local/"HesBoardHooks.cpp",local/"card.h",local/"present.inc",Path(__file__).resolve(),sheng,builder,pkg/'IcelandLegacyDisplayProbe.cpp',pkg/'legacy-display-26C5035r.json',*sorted((root/'upstream/drivers/GopFramebuffer').glob('*.h')),*(root/'upstream/drivers/GopFramebuffer'/n for n in ('NativeLegacyDisplay.cpp','NativeGOPPresenter.cpp'))]
if os.getenv('HES_DPU')=='1':sources.extend(local/name for name in ('HesDpu.cpp','HesDpuPolicy.h','HesSourceSample.h','dpu_presenter.py'))
if d107 or d108 or d114:sources.append(local/"row.h")
if os.getenv("HES_DATA_ROOT")=="1":sources.extend([pkg/'ShengEthernet.cpp',pkg/'net-ether-26C5035r.json',pkg/'KeyStoreProbe.cpp',root/'upstream/drivers/AppleKeyStoreState/NativeKeyStoreEvents.cpp'])
if os.getenv("HES_JOINT_USB")=="1":sources.append(local/"joint.inc")
if d243 or os.getenv("HES_JOINT_USB")=="1":sources.extend([local.parent/"usb/cb3_243.h",local.parent/"ufs/context-io.h",local.parent/"ufs/tlb.h",local/"checkpoint243.h",local.parent/"usb/xdci_setup243.h",local.parent/"ufs/usb_pages.h",local.parent/"usb/stock243.h",local.parent/"usb/ss243.h",local.parent/"usb/reset_time243.h",local.parent/"usb/photo243.h",local.parent/"usb/hs243.h",local.parent/"usb/utmi194.h",local.parent/"usb/prepare216.h",local.parent/"usb/HesDwc3_243.cpp",local.parent/"usb/HesXdci.cpp",local.parent/"usb/build_xdci.py",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason243.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d242:sources.extend([local.parent/"usb/prepare216.h",local.parent/"usb/HesDwc3_242.cpp",local.parent/"usb/HesXdci.cpp",local.parent/"usb/build_xdci.py",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason242.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d241:sources.extend([local.parent/"usb/prepare216.h",local.parent/"usb/HesDwc3_241.cpp",local.parent/"usb/HesXdci.cpp",local.parent/"usb/build_xdci.py",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason241.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d240:sources.extend([local.parent/"usb/prepare216.h",local.parent/"usb/HesDwc3_240.cpp",local.parent/"usb/HesXdci.cpp",local.parent/"usb/build_xdci.py",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason240.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d239:sources.extend([local.parent/"usb/prepare216.h",local.parent/"usb/HesDwc3_239.cpp",local.parent/"usb/HesXdci.cpp",local.parent/"usb/build_xdci.py",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason239.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d238:sources.extend([local.parent/"usb/prepare216.h",local.parent/"usb/HesDwc3_238.cpp",local.parent/"usb/HesXdci.cpp",local.parent/"usb/build_xdci.py",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason238.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d237:sources.extend([local.parent/"usb/prepare216.h",local.parent/"usb/HesDwc3_237.cpp",local.parent/"usb/HesXdci.cpp",local.parent/"usb/build_xdci.py",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason237.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d236:sources.extend([local.parent/"usb/prepare216.h",local.parent/"usb/HesDwc3_236.cpp",local.parent/"usb/HesXdci.cpp",local.parent/"usb/build_xdci.py",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason236.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d235:sources.extend([local.parent/"usb/prepare216.h",local.parent/"usb/HesDwc3_235.cpp",local.parent/"usb/HesXdci.cpp",local.parent/"usb/build_xdci.py",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason235.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d234:sources.extend([local.parent/"usb/prepare216.h",local.parent/"usb/HesDwc3_234.cpp",local.parent/"usb/HesXdci.cpp",local.parent/"usb/build_xdci.py",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason234.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d233:sources.extend([local.parent/"usb/prepare216.h",local.parent/"usb/HesDwc3_233.cpp",local.parent/"usb/HesXdci.cpp",local.parent/"usb/build_xdci.py",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason233.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d232:sources.extend([local.parent/"usb/prepare216.h",local.parent/"usb/HesDwc3_232.cpp",local.parent/"usb/HesXdci.cpp",local.parent/"usb/build_xdci.py",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason232.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d231:sources.extend([local.parent/"usb/prepare216.h",local.parent/"usb/HesDwc3_231.cpp",local.parent/"usb/HesXdci.cpp",local.parent/"usb/build_xdci.py",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason231.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d230:sources.extend([local.parent/"usb/prepare216.h",local.parent/"usb/HesDwc3_230.cpp",local.parent/"usb/HesXdci.cpp",local.parent/"usb/build_xdci.py",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason230.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d229:sources.extend([local.parent/"usb/prepare216.h",local.parent/"usb/HesDwc3_229.cpp",local.parent/"usb/HesXdci.cpp",local.parent/"usb/build_xdci.py",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason229.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d228:sources.extend([local.parent/"usb/prepare216.h",local.parent/"usb/HesDwc3_228.cpp",local.parent/"usb/HesXdci.cpp",local.parent/"usb/build_xdci.py",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason228.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d227:sources.extend([local.parent/"usb/prepare216.h",local.parent/"usb/HesDwc3_227.cpp",local.parent/"usb/HesXdci.cpp",local.parent/"usb/build_xdci.py",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason227.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d226:sources.extend([local.parent/"usb/prepare216.h",local.parent/"usb/HesDwc3_226.cpp",local.parent/"usb/HesXdci.cpp",local.parent/"usb/build_xdci.py",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason226.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d225:sources.extend([local.parent/"usb/prepare216.h",local.parent/"usb/HesDwc3_225.cpp",local.parent/"usb/HesXdci.cpp",local.parent/"usb/build_xdci.py",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason225.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d224:sources.extend([local.parent/"usb/prepare216.h",local.parent/"usb/HesDwc3_224.cpp",local.parent/"usb/HesXdci.cpp",local.parent/"usb/build_xdci.py",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason224.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d223:sources.extend([local.parent/"usb/prepare216.h",local.parent/"usb/HesDwc3_223.cpp",local.parent/"usb/HesXdci.cpp",local.parent/"usb/build_xdci.py",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason223.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d222:sources.extend([local.parent/"usb/prepare216.h",local.parent/"usb/HesDwc3_222.cpp",local.parent/"usb/HesXdci.cpp",local.parent/"usb/build_xdci.py",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason222.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d221:sources.extend([local.parent/"usb/prepare216.h",local.parent/"usb/HesDwc3_221.cpp",local.parent/"usb/HesXdci.cpp",local.parent/"usb/build_xdci.py",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason221.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d220:sources.extend([local.parent/"usb/prepare216.h",local.parent/"usb/HesDwc3_220.cpp",local.parent/"usb/HesXdci.cpp",local.parent/"usb/build_xdci.py",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason220.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d219:sources.extend([local.parent/"usb/prepare216.h",local.parent/"usb/HesDwc3_215.cpp",local.parent/"usb/HesXdci.cpp",local.parent/"usb/build_xdci.py",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason219.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d218:sources.extend([local.parent/"usb/prepare216.h",local.parent/"usb/HesDwc3_215.cpp",local.parent/"usb/HesXdci.cpp",local.parent/"usb/build_xdci.py",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason218.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d217:sources.extend([local.parent/"usb/prepare216.h",local.parent/"usb/HesDwc3_215.cpp",local.parent/"usb/HesXdci.cpp",local.parent/"usb/build_xdci.py",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason217.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d216:sources.extend([local.parent/"usb/prepare216.h",local.parent/"usb/HesDwc3_215.cpp",local.parent/"usb/HesXdci.cpp",local.parent/"usb/build_xdci.py",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason216.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d215:sources.extend([local.parent/"usb/HesDwc3_215.cpp",local.parent/"usb/HesXdci.cpp",local.parent/"usb/build_xdci.py",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason215.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d214:sources.extend([local.parent/"usb/HesDwc3_213.cpp",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason214.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d213:sources.extend([local.parent/"usb/HesDwc3_213.cpp",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason213.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d212:sources.extend([local.parent/"usb/HesDwc3.cpp",local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason212.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d211:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason211.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d210:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason210.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d209:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason209.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d208:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason208.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d207:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason207.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d206:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason206.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d205:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason205.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d204:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason204.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d203:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason203.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d202:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason202.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d201:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason201.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d200:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason200.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d199:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason199.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d198:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason198.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d197:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason197.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d196:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason196.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d195:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason195.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d194:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason194.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d193:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason193.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d192:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","trial192.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason192.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","platform192.h","apps193.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d191:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason191.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d190:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason190.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d189:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial189.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason189.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d188:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial188.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason188.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d187:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial187.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason187.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d186:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial164.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason186.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d185:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial164.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason185.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d184:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial164.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason184.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d183:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial164.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason183.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d182:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial164.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason182.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d181:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial164.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason181.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d180:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial164.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason180.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d179:sources.extend([local.parent/"ufs/occupancy179.h",local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial164.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason179.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d178:sources.extend([local.parent/"usb/reset178.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial164.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason178.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d177:sources.extend([local.parent/"usb/reset177.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial164.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason177.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d176:sources.extend([local.parent/"usb/reset176.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial164.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason176.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d175:sources.extend([local.parent/"usb/reset175.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial164.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason175.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d174:sources.extend([local.parent/"usb/reset174.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial164.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason174.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d173:sources.extend([local.parent/"usb/reset173.h",local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial164.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason173.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d172:sources.extend([local.parent/"usb/preflight172.h",*[local.parent/"usb"/n for n in ("trial164.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason172.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d171:sources.extend([*[local.parent/"usb"/n for n in ("trial164.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason171.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d170:sources.extend([*[local.parent/"usb"/n for n in ("trial164.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason170.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d169:sources.extend([*[local.parent/"usb"/n for n in ("trial164.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason169.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d168:sources.extend([*[local.parent/"usb"/n for n in ("trial164.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason168.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d167:sources.extend([*[local.parent/"usb"/n for n in ("trial164.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason167.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d166:sources.extend([*[local.parent/"usb"/n for n in ("trial164.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason166.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d165:sources.extend([*[local.parent/"usb"/n for n in ("trial164.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason165.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d164:sources.extend([*[local.parent/"usb"/n for n in ("trial164.h","session161.h","command163.h","trb162.h","ep161.h","control160.h")],local/"reason164.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d159:sources.extend([local/"reason159.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d157:sources.extend([local/"reason157.inc",local.parent/"usb/audit157.h",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d156:sources.extend([local/"reason156.inc",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d155:sources.extend([local/"reason155.inc",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d154:sources.extend([local/"reason154.inc",local/"report154.h",local.parent/"usb/event154.h",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d153:sources.extend([local/"reason153.inc",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d152:sources.extend([local/"reason152.inc",local/"reason146.h",local/"usb151.h",*[local.parent/"ufs"/n for n in ("start152.h","plan153.h","usb152.h","provider.h","domain.h")],local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d151:sources.extend([local/"reason151.inc",local/"reason146.h",local/"usb151.h",local/"usb150.h",*[local.parent/"ufs"/n for n in ("handoff138.h","wired.h","tables.h","aperture.h","host.h","snapshot.h")],local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d150:sources.extend([local/"reason150.inc",local/"reason146.h",local/"usb150.h",local/"usb149.h",local/"../ufs/routes.h",local/"usb148.h"])
if d149:sources.extend([local/"reason149.inc",local/"reason146.h",local/"usb149.h",local/"usb148.h"])
if d148:sources.extend([local/"reason148.inc",local/"reason146.h",local/"usb148.h"])
if d147:sources.extend([local/"reason147.inc",local/"reason146.h",local/"usb147.h"])
if d121 and os.getenv("HES_RAM_RETURN")=="1":sources.extend([local.parent/"ufs"/name for name in ("usb_pages.h","nop_rehearsal.h","bootstrap_nop.h","handoff138.h","occupancy179.h","pool_probe.h","rehearse.h","mapping.h","wired.h","tables.h","aperture.h","host.h")]+[local.parent/"usb/audit157.h",local/"ufs-resource.inc",local/"ufs-observer.inc",local/"storage-registry.inc",local/"reason146.inc",local/"reason146.h"])
if d146:sources.extend([local/"reason146.inc",local/"reason146.h"])
if d145:sources.extend([local/"reason145.inc",local/"reason145.h"])
if d144:sources.extend([local/"reason144.inc",local/"reason144.h"])
if d143:sources.extend([local/"reason143.inc",local/"reason143.h"])
if d142:sources.extend([local/"reason142.inc",local/"reason142.h"])
if d141:sources.extend([local/"reason141.inc",local/"reason141.h"])
if d139:sources.append(local.parent/'ufs'/'lease139.h')
if d138:sources.append(local.parent/'ufs'/'handoff138.h')
if d137:sources.append(local.parent/'ufs'/'pair137.h')
if d134:sources.append(local.parent/'ufs'/'routes.h')
if d133:sources.extend(local.parent/'ufs'/name for name in ('rehearse.h','wired.h','mapping.h','tables.h','aperture.h','host.h'))
if d132:sources.append(local.parent/'ufs'/'geometry.h')
if d131:sources.append(local.parent/'ufs'/'snapshot.h')
if d130:sources.append(local/'audit130.h')
if d129:sources.extend([local/'native129.inc',local/'native129.h'])
if d128:sources.append(local/'nop128.h')
if os.getenv('HES_DATA_ROOT')=='1' and os.getenv('HES_METAL')=='1':
    sources.extend([local/'scanout_sync.h',local/'surface_probe.inc',local.parent/'gpu/surface_state.inc'])
    sources.extend([local.parent/'system/volatile_data.h', local.parent/'system/ram_pages.h',
                    local.parent/'system/ram_device.inc', local.parent.parent/'upstream/drivers/RamBlock/NativeRamBlock.cpp'])
if d122:sources.append(local/'recheck122.inc')
if os.getenv('HES_EXIT_RECORD')=='1':sources.append(local.parent/'ufs'/'exit_record.h')
if os.getenv('HES_UFS_MCQ')=='1':sources.extend([local/'canoe_io.inc',local/'canoe_s1.inc',local.parent/'ufs/canoe_s1.h',local.parent/'ufs/canoe_iova.h',local.parent/'ufs/tables.h',local.parent/'ufs/context-io.h',local.parent/'ufs/tlb.h',local/'canoe_dispatch.inc',local/'canoe_client.inc',local/'canoe_perf.inc',local.parent/'ufs/canoe_perf.h',local/'canoe_parallel.inc',local/'canoe_esi.inc',local.parent/'ufs/canoe_its.h',local.parent/'ufs/canoe_icc.h',local.parent/'ufs/canoe_rsc.h',local.parent/'ufs/canoe_pool.h',local.parent/'ufs/canoe_mcq.h',local.parent/'ufs/canoe_routes.h',local.parent/'ufs/canoe_latency.h',local.parent/'ufs/canoe_idle.h'])
if os.getenv('HES_STORE_PROBE')=='1':sources.append(local.parent/'system/store_probe.h')
if os.getenv("HES_ACTIVE_BATCH")=="1":sources.extend([local.parent/"system/page_hashes.py",local.parent/"system/store_callbacks.h",local.parent/"system/store_window.h",local.parent/"ufs/store_command.h",local.parent/"ufs/store_transport.h",local.parent/"ufs/store_slot.h",local.parent/"system/HesWindow.cpp",local.parent/"system/window_ahead.inc",local.parent/"system/build_storage.py",local/"batch.inc",local.parent/"ufs/batch.h",local.parent/"ufs/block_probe.inc",local.parent/"ufs/root_samples.inc",local.parent/"ufs/wake_evidence.h"])
if passive:sources.extend(local.parent/'ufs'/n for n in ('passive_link.h','link_handoff.h','link_trace.h','routes.h','snapshot.h'))
if d121:sources.extend([local/'pre121.inc',local/'pre121.h',local/'boot_poll.h'])
if d120:sources.extend([local/'pre120.inc',local/'pre120.h'])
if d119:sources.extend([local/'pre119.inc',local/'pre119.h'])
if d118 or d119 or d120 or d121:sources.extend([local/'check118.inc',local/'check118.h',local/'hold117.h'])
if d117:sources.extend([local/'hold117.inc',local/'hold117.h'])
if d114:sources.extend([local/n for n in ("bank114.inc","bank114.h","smmu108.h","ufs107.h","../system/route109.h")])
if d108:sources.extend([local/'smmu108.inc',local/'smmu108.h',local/'ufs107.h'])
if d107:sources.extend([local/'ufs107.inc',local/'ufs107.h'])
if os.getenv("HES_GOODIX")=="1":
    sources.extend(list((root/'hes/package').glob('Hes*.h'))+
        [root/'hes/package'/n for n in ('HesTouchBoard.cpp','HesInput.cpp','HesGoodix.cpp','HesThp.cpp','HesTouch.cpp','build_goodix.py')]+
        [root/'ShengHidInput/NativeHidInput.cpp',root/'sheng/package/QcomRpmh.c',root/'upstream/drivers/QcomGeniSpi/GeniSpi.c',pkg/'touch/build_touch.py',pkg/'hid-device-26C5035r.json'])
(target/'build-report.json').write_text(json.dumps(dict(archive_sha256=digest(archive),source_sha256={os.path.relpath(p,tree):digest(p) for p in sources}),indent=2))
