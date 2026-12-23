extern "C++" {
#include "pre121.h"
#ifdef HES_PASSIVE_LINK
#if defined(HES_PRE122) || defined(HES_PRE129)
#error Passive link capture requires the D121 baseline
#endif
#include "../ufs/passive_link.h"
#ifdef HES_EXIT_RECORD
#include "../ufs/exit_record.h"
#endif
#endif
#ifdef HES_PRE128
#include "nop128.h"
#ifdef HES_PRE130
#include "audit130.h"
#ifdef HES_PRE131
#include "../ufs/snapshot.h"
#ifdef HES_PRE132
#include "../ufs/geometry.h"
#ifdef HES_PRE133
#include "../ufs/rehearse.h"
#ifdef HES_PRE137
#include "../ufs/pair137.h"
#ifdef HES_PRE138
#include "../ufs/handoff138.h"
#ifdef HES_PRE139
#include "../ufs/lease139.h"
#endif
#endif
#endif
#ifdef HES_PRE134
#include "../ufs/routes.h"
#endif
#endif
#endif
#endif
#elif defined(HES_PRE129)
#include "native129.inc"
#endif
#endif
}
extern "C" vm_offset_t ml_io_map(vm_offset_t,vm_size_t);
static void hesUfs121(volatile uint32_t *screen
#ifdef HES_EXIT_RECORD
    ,const hesufs::ExitRecord &record
#endif
) {
    HesUfsSample u={};
    hesPanel(screen,340,1,0,u);
    __asm__ volatile("dsb sy" ::: "memory");
    vm_offset_t hc=ml_io_map(0x01d84000UL,0x1000UL);
    if(!hc)return;
    unsigned ready=hesSample(u,[hc](unsigned off)->uint32_t{
        uint32_t v=*reinterpret_cast<volatile uint32_t *>(hc+off);
        __asm__ volatile("dsb sy" ::: "memory");
        return v;
    });
    hesPanel(screen,340,1,ready,u);
    HesRoute s={};
#ifdef HES_PRE139
    cardText(screen,panelW,85,1080,"D139 P2 WAIT",16,0xffffbd4a);
#elif defined(HES_PRE138)
    cardText(screen,panelW,85,1080,"D138 P2 WAIT",16,0xffffbd4a);
#elif defined(HES_PRE137)
    cardText(screen,panelW,85,1080,"D137 P2 WAIT",16,0xffffbd4a);
#elif defined(HES_PRE136)
    cardText(screen,panelW,85,1080,"D136 P2 WAIT",16,0xffffbd4a);
#elif defined(HES_PRE135)
    cardText(screen,panelW,85,1080,"D135 P2 WAIT",16,0xffffbd4a);
#elif defined(HES_PRE134)
    cardText(screen,panelW,85,1080,"D134 P2 WAIT",16,0xffffbd4a);
#elif defined(HES_PRE133)
    cardText(screen,panelW,85,1080,"D133 P2 WAIT",16,0xffffbd4a);
#elif defined(HES_PRE132)
    cardText(screen,panelW,85,1080,"D132 P2 WAIT",16,0xffffbd4a);
#elif defined(HES_PRE131)
    cardText(screen,panelW,85,1080,"D131 P2 WAIT",16,0xffffbd4a);
#elif defined(HES_PRE130)
    cardText(screen,panelW,85,1080,"D130 P2 WAIT",16,0xffffbd4a);
#elif defined(HES_PRE129)
    cardText(screen,panelW,85,1080,"D129 P2 WAIT",16,0xffffbd4a);
#elif defined(HES_PRE128)
    cardText(screen,panelW,85,1080,"D128 P2 WAIT",16,0xffffbd4a);
#elif defined(HES_PRE127)
    cardText(screen,panelW,85,1080,"D127 P2 WAIT",16,0xffffbd4a);
#elif defined(HES_PRE126)
    cardText(screen,panelW,85,1080,"D126 P2 WAIT",16,0xffffbd4a);
#elif defined(HES_PRE125)
    cardText(screen,panelW,85,1080,"D125 P2 WAIT",16,0xffffbd4a);
#elif defined(HES_PRE124)
    cardText(screen,panelW,85,1080,"D124 P2 WAIT",16,0xffffbd4a);
#elif defined(HES_PRE122)
    cardText(screen,panelW,85,1080,"D122 P2 WAIT",16,0xffffbd4a);
#else
    cardText(screen,panelW,85,1080,"D121 P2 WAIT",16,0xffffbd4a);
#endif
    __asm__ volatile("dsb sy" ::: "memory");
    if(ready!=9)return;
#ifdef HES_QUIET_BOOT
    IOSleep(HesBootPoll::controllerMs);
#else
    IOSleep(2000);
#endif
    vm_offset_t va=ml_io_map(0x15000000UL,0x1000UL);
    if(!va)return;
    vm_offset_t attr=0,mode=0;
    Hes121 previous={};
#ifdef HES_PASSIVE_LINK
    hesufs::PassiveLink passive;
#endif
#ifdef HES_PRE130
    Audit130 first={};
#ifdef HES_PRE132
    hesufs::Geometry initialGeometry={};
#ifdef HES_PRE134
    hesufs::Inventory inventory134;
#ifdef HES_PRE138
    vm_offset_t bank138=0;
    hesufs::Bank138 prior138{};
#ifdef HES_PRE139
    static hesufs::Slot139 slot139;
    hesufs::Lease139<hesufs::XnuPages> lease139(slot139);
#endif
#endif
#endif
#endif
#elif defined(HES_PRE129)
    uint32_t confirmed129=0;
#endif
    for(unsigned pass=1;pass<=2;pass++){
        unsigned state=hesRoute(s,[va](unsigned off)->uint32_t{
            uint32_t v=*reinterpret_cast<volatile uint32_t *>(va+off);
            __asm__ volatile("dsb sy" ::: "memory");
            return v;
        });
        if(state!=8){hesRoutePanel(screen,pass,state,s);break;}
        auto mapBank=[&](uint64_t page)->bool{
            if(page!=gr0Base+gr1 && page!=gr0Base+cb0)return false;
            vm_offset_t &mapped=page==gr0Base+gr1?attr:mode;
            if(!mapped)mapped=ml_io_map(page,0x1000UL);
            return mapped!=0;
        };
        uint64_t result=bankMode(s,mapBank,[&](unsigned off)->uint32_t{
            vm_offset_t address=off==gr1?attr:off==cb0?mode:va+off;
            uint32_t value=*reinterpret_cast<volatile uint32_t *>(address);
            __asm__ volatile("dsb sy" ::: "memory");
            return value;
        });
        state=hesBankPanel(screen,pass,s,result);
        if(state!=8)break;
        auto load=[](vm_offset_t a)->uint32_t{
            uint32_t v=*reinterpret_cast<volatile uint32_t *>(a);
            __asm__ volatile("dsb sy" ::: "memory");
            return v;
        };
        Hes121 v={};
        state=hesPre121(v,u,pass==1?nullptr:&previous,
            [&](unsigned off){return load(hc+off);},[&](){return load(mode+0x58);});
        previous=v;
        unsigned y=pass==1?340:1060;
        for(unsigned r=y;r<y+700;r++)
            for(unsigned x=0;x<panelW;x++)screen[r*panelW+x]=0xff101d32;
#ifdef HES_PRE122
        uint32_t bad=0xffffffffu;
        unsigned memoryState=hesRecheck122(bad);
#ifdef HES_PRE126
        uint32_t slot126=0,base126=0;
        bool found126=PE_parse_boot_argn("heshold117",&slot126,sizeof(slot126));
        hesDecode117(found126,slot126,base126);
#ifdef HES_PRE128
        HesNop128 scratch={};
        unsigned plan=hesPlan128(scratch,state,memoryState,base126,
            (uint64_t(u.hi)<<32)|u.lo,(uint64_t(v.hi)<<32)|v.lo);
#ifdef HES_PRE130
        Audit130 a={load(hc+0x50),v.lo,load(hc+0x60),v.run,load(hc+0x30),
                    load(hc+0x24),load(attr),load(mode),base126,memoryState,v.is,v.fsr};
        if(pass==1)first=a;
        unsigned delta=first.diff(a);
        if((state==7 || state==8) && (u.hi || v.hi || a.tr!=u.lo || a.run!=1 ||
           (a.hcs&15)!=15 || load(hc+0x58) || load(hc+0x78) ||
           load(hc+0x80)!=a.task || load(hc+0x70)!=a.tm ||
           load(hc+0x54) || load(hc+0x74) || delta))state=6;
#ifdef HES_PRE131
        auto snap=hesufs::sample([&](unsigned off){return load(hc+off);});
#ifdef HES_PRE132
        auto captureGeometry=[&](){
            return hesufs::Geometry{load(va+0x28),load(attr+0x800),load(mode+0x30),load(mode+0x10)};
        };
        auto geometry=captureGeometry();
        if(pass==1)initialGeometry=geometry;
        if(!geometry.same(captureGeometry()))delta|=0x40;
        if(!geometry.same(initialGeometry))delta|=0x80;
#ifdef HES_PRE133
        hesufs::Check133 report{};
        if(state==7 && !delta && !snap.mismatch() && geometry.id2==0x5211 &&
           geometry.summary()==0x282424 && a.cbar==0x1f000 && geometry.cba2r==1 &&
           !geometry.tcr && geometry.tcr2==0x60 && a.sctlr==0x0a9f00e0 && a.fsr==0x400){
            hesufs::Rehearsal<hesufs::XnuPages> test(report);
            test.run();
            if(!geometry.same(captureGeometry()) ||
               hesufs::sample([&](unsigned off){return load(hc+off);}).mismatch() ||
               load(mode)!=a.sctlr || load(mode+0x58)!=a.fsr)delta|=0x100;
        }
#ifdef HES_PRE134
        auto read134=[&](unsigned off){return load(va+off);};
        auto routes=inventory134.inspect(read134,pass==1);
        if(pass==1 && !routes.errors)routes=inventory134.inspect(read134,false);
#ifdef HES_PRE135
        auto usb135=[](const char *name)->uint32_t{
            uint32_t word=0;
            return PE_parse_boot_argn(name,&word,sizeof(word)) && word>=0x10000 && word<=0x9ffff ?
                word:0xffffffffu;
        };
#ifdef HES_PRE136
#ifdef HES_PRE137
        hesufs::PairResult pair137{};
        if(report.stage==8 && !delta && !routes.errors && !routes.changed &&
           !routes.usbMatches && routes.ufsMatches==1 && !routes.ufsRoute &&
           usb135("cb136a")==0x80010 && usb135("cb136b")==0x8ff10){
            hesufs::Pair137<hesufs::XnuPages> trial;
            pair137=trial.run();
            auto post=inventory134.inspect(read134,false);
            if(post.errors || post.changed || hesufs::sample([&](unsigned off){return load(hc+off);}).mismatch())delta|=0x200;
        }
#ifdef HES_PRE138
        hesufs::Bank138 b138{};
        if(pair137.stage==8 && !delta){
            uint64_t reg=0;
            auto readBank=[&](unsigned off,uint32_t &value){
                if(!bank138)bank138=ml_io_map(gr0Base+cb0+3*4096,4096);
                if(!bank138)return false;
                if(off==0x100c)value=load(attr+12);
                else if(off==0 || off==0x30 || off==0x58)value=load(bank138+off);
                else if(off==0x20 || off==0x28){
                    reg=*reinterpret_cast<volatile uint64_t *>(bank138+off);
                    __asm__ volatile("dsb sy" ::: "memory");
                    value=uint32_t(reg);
                }else if(off==0x24 || off==0x2c)value=uint32_t(reg>>32);
                else return false;
                return true;
            };
            b138=hesufs::inspect138(inventory134,read134,readBank,usb135("usb135a"),usb135("usb135b"),
                usb135("cb136a"),usb135("cb136b"));
        }
        if(pass==1)prior138=b138;
        else if(b138.stage!=prior138.stage || b138.flags!=prior138.flags ||
          b138.attr!=prior138.attr || b138.mode!=prior138.mode || b138.fsr!=prior138.fsr ||
          b138.smr!=prior138.smr || b138.route!=prior138.route || b138.refs!=prior138.refs)delta|=0x400;
#ifdef HES_PRE139
        uint32_t rel139=usb135("rel139");
        unsigned result139=lease139.step(pass,rel139,b138,delta);
        IOLog("HES D139 P%u S%u bank %u lease %u delta %x plan %u bad %x\n",pass,state,b138.stage,result139,delta,plan,bad);
        char label[]="D139 P0 S0";
#else
        IOLog("HES D138 P%u S%u bank %u flags %x delta %x plan %u bad %x\n",pass,state,b138.stage,b138.flags,delta,plan,bad);
        char label[]="D138 P0 S0";
#endif
#else
        IOLog("HES D137 P%u S%u pair %u delta %x plan %u bad %x\n",pass,state,pair137.stage,delta,plan,bad);
        char label[]="D137 P0 S0";
#endif
#else
        IOLog("HES D136 P%u S%u USB %u err %x delta %x plan %u bad %x\n",pass,state,routes.usbMatches,routes.errors,delta,plan,bad);
        char label[]="D136 P0 S0";
#endif
#else
        IOLog("HES D135 P%u S%u USB %u err %x delta %x plan %u bad %x\n",pass,state,routes.usbMatches,routes.errors,delta,plan,bad);
        char label[]="D135 P0 S0";
#endif
#else
        IOLog("HES D134 P%u S%u USB %u err %x delta %x plan %u bad %x\n",pass,state,routes.usbMatches,routes.errors,delta,plan,bad);
        char label[]="D134 P0 S0";
#endif
#else
        IOLog("HES D133 P%u S%u stage %u delta %x plan %u bad %x\n",pass,state,report.stage,delta,plan,bad);
        char label[]="D133 P0 S0";
#endif
#else
        IOLog("HES D132 P%u S%u ID2 %x diff %x delta %x plan %u bad %x\n",pass,state,geometry.id2,snap.mismatch(),delta,plan,bad);
        char label[]="D132 P0 S0";
#endif
#else
        IOLog("HES D131 P%u S%u diff %x delta %x plan %u bad %x\n",pass,state,snap.mismatch(),delta,plan,bad);
        char label[]="D131 P0 S0";
#endif
#else
        IOLog("HES D130 P%u S%u delta %x plan %u memory %u bad %x\n",pass,state,delta,plan,memoryState,bad);
        char label[]="D130 P0 S0";
#endif
#elif defined(HES_PRE129)
        IOLog("HES D129 P%u S%u plan %u memory %u bad %x\n",pass,state,plan,memoryState,bad);
        char label[]="D129 P0 S0";
#else
        IOLog("HES D128 P%u S%u plan %u memory %u bad %x\n",pass,state,plan,memoryState,bad);
        char label[]="D128 P0 S0";
#endif
#elif defined(HES_PRE127)
        uint32_t info=0,bounds=0;
        bool valid=PE_parse_boot_argn("hesinfo127",&info,sizeof(info)) &&
            PE_parse_boot_argn("hesbound127",&bounds,sizeof(bounds)) &&
            (info>>30)==1 && (bounds>>30)==1;
        IOLog("HES D127 P%u S%u info %x bounds %x\n",pass,state,info,bounds);
        char label[]="D127 P0 S0";
#else
        IOLog("HES D126 P%u S%u base %x memory %u bad %x\n",pass,state,base126,memoryState,bad);
        char label[]="D126 P0 S0";
#endif
#elif defined(HES_PRE125)
        uint32_t diag=0;
        if(!PE_parse_boot_argn("hesdiag125",&diag,sizeof(diag)) || (diag>>24)!=0x51)
            diag=0xffffffffu;
        IOLog("HES D125 P%u S%u diag %x memory %u bad %x\n",pass,state,diag,memoryState,bad);
        char label[]="D125 P0 S0";
#elif defined(HES_PRE124)
        IOLog("HES D124 P%u S%u memory %u bad %x\n",pass,state,memoryState,bad);
        char label[]="D124 P0 S0";
#else
        IOLog("HES D122 P%u S%u memory %u bad %x\n",pass,state,memoryState,bad);
        char label[]="D122 P0 S0";
#endif
#else
#ifdef HES_PASSIVE_LINK
        auto observed=passive.capture(pass,[&](unsigned off){return load(hc+off);},
            [&](unsigned off){return load(va+off);},(uint64_t(u.hi)<<32)|u.lo,
            (uint64_t(v.hi)<<32)|v.lo,load(attr),load(mode),v.fsr,v.is,state==7);
#ifdef HES_EXIT_RECORD
        char label[]="D121 P0 S0 E0 F0";
        label[15]+=record.valid?1:0;
#else
        char label[]="D121 P0 S0 E0";
#endif
        label[12]+=observed.status;
#else
        char label[]="D121 P0 S0";
#endif
#endif
        label[6]+=pass;label[9]+=state;
#ifdef HES_PASSIVE_LINK
        cardText(screen,panelW,85,y+20,label,20,0xffffbd4a);
#else
        cardText(screen,panelW,85,y+20,label,20,state==8?0xff50efbc:0xffffbd4a);
#endif
#ifdef HES_PASSIVE_LINK
        hesRow(screen,y+144,'A',observed.hci.hcs,observed.hci.is);
#ifdef HES_EXIT_RECORD
        if(state==7 && record.valid && !observed.hci.tdb && !observed.hci.mdb){
            unsigned q=pass-1,span=record.span(q);
            uint64_t addr=(uint64_t(record.data[4+2*q]&15)<<32)|record.data[3+2*q];
            uint64_t start=(addr&~4095ULL)-(uint64_t(span&0x3fff)<<12);
            if(pass==1)hesRow(screen,y+250,'R',span?unsigned(start>>12):0,span>>14);
            else hesRow(screen,y+250,'B',record.inventory()>>12,record.inventory()&4095);
        }else
#endif
        hesRow(screen,y+250,'B',observed.hci.tdb,observed.hci.mdb);
        hesRow(screen,y+356,'C',u.lo,v.lo);
#ifdef HES_EXIT_RECORD
        unsigned deltaExit=state==7?record.difference(observed.hci,(uint64_t(u.hi)<<32)|u.lo,(uint64_t(v.hi)<<32)|v.lo):0xffff;
        hesRow(screen,y+462,'D',v.fsr,(deltaExit<<16)|observed.hci.mismatch());
#ifdef HES_RAM_RETURN
        if(record.valid && !deltaExit && observed.status==hesufs::LinkHandoff::unowned &&
           !observed.hci.mismatch() && !observed.routes.errors && !observed.routes.changed){
            hesRouteReport[pass-1]=hesufs::PassiveLink::evidence(observed.routes,
                (uint64_t(u.hi)<<32)|u.lo,(uint64_t(v.hi)<<32)|v.lo);
            if(pass==2 && hesUfsSamples==1)hesPeerSlot=passive.peer(observed,hesPeer);
            hesPageReport[pass-1]=record.pageReport(PAGE_SHIFT,[](unsigned pn)->unsigned{
                const unsigned cpuPage=hesufs::cpuPageFor4K(pn,PAGE_SHIFT);
                return hesufs::ExitRecord::pageClass(pn,vm_first_phys,vm_last_phys,
                    vm_outside_first_phys,vm_outside_last_phys,pmap_valid_address(uint64_t(pn)<<12),
                    pmap_valid_page(cpuPage),pmap_bootloader_page(cpuPage));
            });
            if(pass==1 || hesUfsSamples==1){
                if(pass==2){
                    hesLateHciPage=hc;
#ifdef HES_ACTIVE_BATCH
                    hesBatchMode=mode;
#endif
                    hesEarlySpi=armcpu_spi_observe(297);
                    hesLateHci.transfer=(uint64_t(u.hi)<<32)|u.lo;
                    hesLateHci.task=(uint64_t(v.hi)<<32)|v.lo;
                }
                hesGrPage=va;hesGrAttr=attr;
                hesAuditRoutes(va);
            }
            hesUfsSamples|=1u<<(pass-1);
            hesHciReport[0]=observed.hci.ver;
            hesHciReport[1]=observed.hci.cap;
            hesHciReport[2]=observed.hci.hcs;
            hesHciReport[3]=observed.hci.is;
            hesHciReport[4]=observed.hci.tr;
            hesHciReport[5]=observed.hci.tm;
        }
#endif
        IOLog("HES UFS EXIT delta %x\n",deltaExit);
#else
        hesRow(screen,y+462,'D',v.fsr,observed.hci.mismatch());
#endif
        unsigned resultCode=observed.status;
#ifdef HES_EXIT_RECORD
        resultCode|=(record.valid?record.data[0]:0xffffu)<<16;
        IOLog("HES UFS block identity %x\n",resultCode);
#endif
        hesRow(screen,y+568,'E',(observed.routes.errors<<16)|observed.routes.changed,resultCode);
#elif defined(HES_PRE139)
        hesRow(screen,y+144,'A',rel139,result139);
        hesRow(screen,y+250,'B',b138.stage,b138.flags);
        hesRow(screen,y+356,'C',b138.attr,b138.mode);
        hesRow(screen,y+462,'D',b138.fsr,b138.refs);
        hesRow(screen,y+568,'E',delta,pair137.stage);
#elif defined(HES_PRE138)
        hesRow(screen,y+144,'A',b138.stage,b138.flags);
        hesRow(screen,y+250,'B',b138.smr,b138.route);
        hesRow(screen,y+356,'C',b138.attr,b138.mode);
        hesRow(screen,y+462,'D',b138.fsr,b138.refs);
        hesRow(screen,y+568,'E',delta,(pair137.stage<<8)|unsigned(hesufs::Bank138::atos(s.id0)));
#elif defined(HES_PRE137)
        hesRow(screen,y+144,'A',snap.mismatch(),delta);
        hesRow(screen,y+250,'B',pair137.stage,pair137.clean);
        hesRow(screen,y+356,'C',pair137.paired,pair137.survived);
        hesRow(screen,y+462,'D',usb135("cb136a"),usb135("cb136b"));
        hesRow(screen,y+568,'E',(routes.errors<<16)|routes.changed,(report.stage<<8)|routes.usbMatches);
#elif defined(HES_PRE135)
        hesRow(screen,y+144,'A',usb135("usb135a"),usb135("usb135b"));
        hesRow(screen,y+250,'B',usb135("usb135c"),usb135("usb135d"));
#ifdef HES_PRE136
        hesRow(screen,y+356,'C',usb135("cb136a"),usb135("cb136b"));
#else
        hesRow(screen,y+356,'C',routes.usbMatches,routes.usbSmr);
#endif
        hesRow(screen,y+462,'D',routes.usbMatches?routes.usbRoute:0xffffffffu,routes.ufsRoute);
        hesRow(screen,y+568,'E',(routes.errors<<16)|routes.changed,(delta<<16)|(report.stage<<8)|unsigned(routes.distinct(0)));
#elif defined(HES_PRE134)
        hesRow(screen,y+144,'A',snap.mismatch(),delta);
        hesRow(screen,y+250,'B',routes.valid,routes.bankZero);
        hesRow(screen,y+356,'C',routes.usbMatches,routes.usbSmr);
        hesRow(screen,y+462,'D',routes.usbMatches?routes.usbRoute:0xffffffffu,routes.ufsRoute);
        hesRow(screen,y+568,'E',(routes.errors<<16)|routes.changed,(report.stage<<8)|unsigned(routes.distinct(0)));
#elif defined(HES_PRE133)
        hesRow(screen,y+144,'A',snap.mismatch(),delta);
        hesRow(screen,y+250,'B',report.stage,report.clean);
        hesRow(screen,y+356,'C',report.verified,report.cleared);
        hesRow(screen,y+462,'D',report.slotsChecked,geometry.summary());
        hesRow(screen,y+568,'E',a.sctlr,a.fsr);
#elif defined(HES_PRE132)
        hesRow(screen,y+144,'A',snap.mismatch(),delta);
        hesRow(screen,y+250,'B',geometry.id2,geometry.summary());
        hesRow(screen,y+356,'C',a.cbar,geometry.cba2r);
        hesRow(screen,y+462,'D',geometry.tcr,geometry.tcr2);
        hesRow(screen,y+568,'E',a.sctlr,a.fsr);
#elif defined(HES_PRE131)
        hesRow(screen,y+144,'A',snap.mismatch(),delta);
        hesRow(screen,y+250,'B',snap.hcs,snap.ahit);
        hesRow(screen,y+356,'C',snap.ie,snap.is);
        hesRow(screen,y+462,'D',snap.tr,snap.tm);
        hesRow(screen,y+568,'E',snap.tdb,snap.mdb);
#elif defined(HES_PRE130)
        hesRow(screen,y+144,'A',a.tr,a.tm);
        hesRow(screen,y+250,'B',a.run,a.task);
        hesRow(screen,y+356,'C',a.hcs,a.ie);
        hesRow(screen,y+462,'D',a.cbar,a.sctlr);
        hesRow(screen,y+568,'E',a.base,(delta<<16)|(a.memory<<8)|plan);
#else
#ifdef HES_PRE127
        unsigned total=(info>>3)&4095;
        hesRow(screen,y+144,'A',valid?total:0xffffffffu,valid?((info>>15)&2047):0xffffffffu);
        hesRow(screen,y+250,'B',valid&&total?0xb8000000u+(((bounds>>11)&2047)<<16):0,
               valid&&total?0xb8000000u+((bounds&2047)<<16):0);
#else
        hesRow(screen,y+144,'A',v.is,v.fsr);
        hesRow(screen,y+250,'B',v.task,v.run);
#endif
#ifdef HES_PRE126
        hesRow(screen,y+356,'C',base126,base126?65536:0);
#ifdef HES_PRE128
        hesRow(screen,y+462,'D',plan,scratch.trd[4]);
#elif defined(HES_PRE127)
        hesRow(screen,y+462,'D',0xbd220000u,valid?(info&7):0xffffffffu);
#else
        hesRow(screen,y+462,'D',u.hi,u.lo);
#endif
#elif defined(HES_PRE125)
        hesRow(screen,y+356,'C',diag&255,(diag>>8)&255);
        hesRow(screen,y+462,'D',(diag>>16)&15,(diag>>20)&15);
#else
        hesRow(screen,y+356,'C',v.hi,v.lo);
        hesRow(screen,y+462,'D',u.hi,u.lo);
#endif
#ifdef HES_PRE122
        hesRow(screen,y+568,'E',memoryState,bad);
#else
        hesRow(screen,y+568,'E',v.endFsr,v.endRun);
#endif
#endif
        __asm__ volatile("dsb sy" ::: "memory");
#ifndef HES_PRE122
#ifdef HES_PASSIVE_LINK
        IOLog("HES D121 P%u S%u passive UFS E%u\n",pass,state,unsigned(observed.status));
#else
        IOLog("HES D121 P%u S%u IS %x FSR %x TASK %x RUN %x\n",pass,state,v.is,v.fsr,v.task,v.run);
#endif
#endif
#ifdef HES_PRE129
        if(plan==4 && state==7 && !u.hi && !v.hi && v.is==0x400 && v.fsr==0x400){
            if(pass==1)confirmed129=base126;
            else if(confirmed129==base126)live129({hc,mode,va,0,screen},base126,u.lo,v.lo);
        }
#endif
        // Repeat read-only sampling even on a fault or stopped task list.
        if((state!=8 && state!=7 && state!=2 && state!=5) || pass==2)break;

#ifdef HES_QUIET_BOOT
        IOSleep(HesBootPoll::routeMs);
#elif defined(HES_SYSTEM_ROOT)
        IOSleep(750);
#else
        IOSleep(10000);
#endif
    }
}
