"""Decode HES154/155 diagnostic records from stdin, a saved log or a photo.

python3 hes/scripts/read154.py < console.log
uv run --with pillow --with zxing-cpp hes/scripts/read154.py --image photo.jpg
"""
import argparse
import json
import re
import sys
import zlib
from pathlib import Path

PREFIX = b"HES"
LENGTH = 96
PATTERN = re.compile(rb"HES(?:20[0123456789]|210|211|212|213|214|215|216|217|218|219|220|221|222|223|224|225|226|227|228|229|230|231|232|233|234|235|236|237|238|239|240|241|242|243|1(?:5[45679]|6[456789]|7[0123456789]|8[0123456789]|9[0123456789]))-[0-9A-F]{80}-[0-9A-F]{8}")


REGISTRY_NAMES=("IOMapper","QcomDwc3Nub","QcomDwc3Xdci","QcomDwc3Xhci",
           "AppleUSBXDCI","IOUSBHostDevice","IOResources")
def decode_registry(usb,rev,status):
    names=REGISTRY_NAMES
    usb["iokit_scanned"]=bool(status&0x4000)
    if rev>=207:
        complete=status&0x6000==0x6000
        usb["registry_complete"]=complete
        usb["registry_count_capped_63"]=(status>>7)&63 if complete else None
    usb["iokit_services"]={name:bool(status&(1<<i))
        if (complete if rev>=207 else status&0x4000 and status&(128<<i)) else None
        for i,name in enumerate(names)}

PREFLIGHT_FLAGS=("invalid_read","changed","not_halted","endpoints_enabled","ep0_out_busy",
                 "ep0_in_busy","event_size_or_count","role","event_address","device_events","device_address")
PREFLIGHT_REGS=("DCFG","DCTL","DEVTEN","DSTS","DALEPENA","DEPCMD0","DEPCMD1",
                "GEVNTADRLO0","GEVNTADRHI0","GEVNTSIZ0","GEVNTCOUNT0","GCTL")

STOCK_BITS=("clock_mux","wrapper_828","clock_gating_disabled","pipe_control",
            "link_010","usb2_phy_control","guctl1","session","speed_selection","reference_clock")
STOCK_STEPS={
    1:"map",2:"initial_link",3:"repeater",4:"m31",5:"initial_profile",6:"register_window",
    7:"usb3_reference",8:"usb2_reference",9:"clock_settle",10:"hs_speed",
    11:"mux_disable_or_ss_depochange",12:"utmi_or_ss_ux_exit",13:"software_phystatus",
    14:"clear_mux_bit9",15:"clock_restore",16:"wrapper_828",17:"gctl_clock_gating",
    18:"pipe_bit10",19:"pipe_ux_exit",20:"link_low",21:"link_high",22:"guctl1_bit24",
    23:"guctl1_bit31",24:"guctl1_field",25:"clear_enblslpm",26:"set_enblslpm",
    27:"session_guard",28:"session",29:"prepublish",30:"arm",
    32:"reset_guard",33:"dctl_nyet",34:"dctl_field",35:"bus_cfg0",36:"bus_cfg1",
    37:"clear_enblslpm",38:"clear_susphy",39:"pipe_bit0",40:"gctl_bit16",
    41:"device_role",42:"gctl_high",43:"dcfg_bit22",44:"speed",45:"final_idle"}
def stock_sample243(v):
    if not v&2048:
        names={0:"not_sampled",1:"guard",2:"invalid_read",3:"changed",9:"multiple_resets",
               10:"before_publication"}
        if v not in names:raise ValueError("invalid D243 stock sample")
        return dict(status=names[v])
    return dict(status="stable",path="inherited_ss" if v&1024 else "hs_utmi",
                mismatch=[key for i,key in enumerate(STOCK_BITS) if not v&(1<<i)])

def config_sample243(after):
    names=("missing","nonstring","standardBringup","iBridgeBringup","ncmAuxBringup",
           "ncmAuxOnlyBringup","ncmBringup","standard","default","none","empty","unknownHardware")
    original=after&15
    state=(after>>7)&7
    attempted=bool(after&16)
    written=bool(after&32)
    if (not 0x400<=after<0x800 or original in (12,13,14) or (written and not attempted)
            or (attempted and (state!=0 or original==2))):
        raise ValueError("inconsistent D243 C3 configuration sample")
    return dict(original=names[original] if original<len(names) else "other",
                   registered=bool(state&1),matched=bool(state&2),inactive=bool(state&4),
                   fallback_attempted=attempted,fallback_write_ok=written,
                   readback_standard=bool(after&64))

def decode_stock243(word,marker):
    tag=word>>24
    if tag in (0xc0,0xc1):
        step=(word>>16)&255
        cause=(word>>12)&15
        reasons=("","mapping","ownership_or_link","m31","repeater","unexpected",
                 "unstable","readback","not_idle","final_state")
        if (step not in STOCK_STEPS or not 0<cause<len(reasons) or
                (tag==0xc0)!=(step<32) or marker>>16!=(0xa502 if tag==0xc0 else 0xa503)):
            raise ValueError("inconsistent D243 stock USB failure")
        return dict(status="stopped",phase="before_publish" if tag==0xc0 else "after_reset",
                    step=step,operation=STOCK_STEPS[step],reason=reasons[cause],detail=word&4095)
    before=(word>>12)&4095
    after=word&4095
    if (tag!=0xbf or marker>>16!=0xa503 or before not in (0xbff,0xfff) or
            (after&2048 and (before^after)&1024)):
        raise ValueError("inconsistent D243 stock USB route")
    if after==10 and marker&0xff00:
        raise ValueError("reset flags in D243 C2 preview")
    if 0x400<=after<0x800:
        # C3 uses the empty second sample only if no reset callback ran.
        if marker&0xff00:
            raise ValueError("reset flags in D243 C3 configuration sample")
        selection=config_sample243(after)
        return dict(status="armed",before_publish=stock_sample243(before),
                    after_reset_call=stock_sample243(0),configuration_at_publish=selection)
    return dict(status="armed",before_publish=stock_sample243(before),after_reset_call=stock_sample243(after))

def decode_handoff243(word):
    # Before BE the stage-7 E word only contained the unrelated bank FSR.
    if word>>24!=0xbe:
        return dict(status="rejected",flags=None,bank_fsr=word&65535)
    changed=(word>>12)&4095
    flags=word&4095
    if flags&0x800 or flags in (0,0x100) or bool(flags&2)!=bool(changed):
        raise ValueError("inconsistent D243 BE preflight rejection")
    return dict(status="rejected",flags=flags,
                reasons=[name for i,name in enumerate(PREFLIGHT_FLAGS) if flags&(1<<i)],
                changed_mask=changed,
                changed_registers=[name for i,name in enumerate(PREFLIGHT_REGS) if changed&(1<<i)])

def decode_ss243(v):
    errors=("not_sampled","mapping_unavailable","power_profile_mismatch",
            "fabric_profile_mismatch","aux_clock_unavailable","controller_id_mismatch",
            "invalid_controls","invalid_pcs","changed","multiple_resets")
    if not v&0x800:
        if v>=len(errors):
            raise ValueError("invalid D243 BC status")
        return {"sample":errors[v]}
    # Report raw controls only. PHYSTATUS low alone does not prove PHY readiness.
    names=("sw_reset","sw_pwrdn","serdes_start","pcs_start","phystatus",
           "pipe_enabled","pipe_off","lane0_power_present","phy_soft_reset",
           "suspend_phy","utmi_mux_configured")
    return dict(sample="stable",**{name:bool(v&(1<<i)) for i,name in enumerate(names)})

def decode_combo243(v):
    if not v&0x800:
        if v==10:return {"sample":"invalid_hwparams"}
        if v==11:return {"sample":"invalid_common"}
        if v>11:raise ValueError("invalid D243 BD status")
        return decode_ss243(v)
    def reset(shift):
        software=bool(v&(2<<shift))
        request=bool(v&(1<<shift))
        return dict(source="software" if software else "hardware",sw_request=request,
                    software_asserted=request if software else None)
    return dict(sample="stable",ssphy_ifc=v&3,
                ss_capability=("disabled","gen1","gen2","reserved")[v&3],
                usb3_mode=bool(v&4),dp_mode=bool(v&8),
                common_sw_reset=bool(v&16),common_sw_pwrdn=bool(v&32),
                dp_reset=reset(6),usb3_reset=reset(8),pcs_sw_reset=bool(v&1024))

def decode_reset_time243(word):
    # BB replaces the old USB snapshot. Reserved codes do not imply a clear bit.
    special={0xbb000020:"multiple_resets",0xbb000800:"invalid_clock",0xbb000820:"no_return_sample"}
    if word in special:
        return {"status":special[word]}
    def observation(code):
        if code==0:
            return None
        if code==32:
            raise ValueError("reserved D243 reset timing code")
        lower=((code&31)-1)*100
        return dict(device_reset=bool(code&32),after_return_ms_min=lower,
                    after_return_ms_exclusive_max=lower+100 if lower<3000 else None)
    duration=(word>>12)&4095
    return dict(status="measured",native_elapsed_ms_floor=duration,
                native_elapsed_saturated=duration==4095,
                observe_1s=observation((word>>6)&63),observe_3s=observation(word&63))

def decode(raw):
    if not PATTERN.fullmatch(raw) or zlib.crc32(raw[:88]) != int(raw[88:], 16):
        raise ValueError("invalid D154/155 record or CRC")
    words = [raw[i:i+8].decode("ascii") for i in range(7, 87, 8)]
    rows = {label: words[2*i:2*i+2] for i, label in enumerate("ABCDE")}
    reset = int(words[9], 16)
    if raw.startswith((b"HES169-",b"HES170-",b"HES171-",b"HES172-",b"HES173-",b"HES174-",b"HES175-",b"HES176-",b"HES177-",b"HES178-",b"HES179-",b"HES180-",b"HES181-",b"HES182-",b"HES183-",b"HES184-",b"HES185-",b"HES186-",b"HES187-",b"HES188-",b"HES189-",b"HES190-",b"HES191-",b"HES192-",b"HES193-",b"HES194-",b"HES195-",b"HES196-",b"HES197-",b"HES198-",b"HES199-",b"HES200-",b"HES201-",b"HES202-",b"HES203-",b"HES204-",b"HES205-",b"HES206-",b"HES207-",b"HES208-",b"HES209-",b"HES210-",b"HES211-",b"HES212-",b"HES213-",b"HES214-",b"HES215-",b"HES216-",b"HES217-",b"HES218-",b"HES219-",b"HES220-",b"HES221-",b"HES222-",b"HES223-",b"HES224-",b"HES225-",b"HES226-",b"HES227-",b"HES228-",b"HES229-",b"HES230-",b"HES231-",b"HES232-",b"HES233-",b"HES234-",b"HES235-",b"HES236-",b"HES237-",b"HES238-",b"HES239-",b"HES240-",b"HES241-",b"HES242-",b"HES243-")):
        rev=int(raw[3:6])
        enable=rev>=170
        expected={169:0xa8280,170:0xb8280,171:0xc8280,172:0xc8280,173:0xc8280,174:0xc8280,175:0xc8280,176:0xc8280,177:0xc8280,178:0xc8280,179:0xc8280,180:0xc8280,181:0xc8280,182:0xc8280,183:0xc8280,184:0xc8280,185:0xc8280,186:0xc8280,187:0xc8280,188:0xc8280,189:0xc8280,190:0xc8280,191:0xc8280,192:0xc8280,193:0xc8280,194:0xc8280,195:0xc8280,196:0xc8280,197:0xc8280,198:0xc8280,199:0xc8280,200:0xc8280,201:0xc8280,202:0xc8280,203:0xc8280,204:0xc8280,205:0xc8280,206:0xc8280,207:0xc8280,208:0xc8280,209:0xc8280,210:0xc8280,211:0xc8280,212:0xc8280,213:0xc8280,214:0xc8280,215:0xc8280,216:0xc8280,217:0xc8280,218:0xc8280,219:0xc8280,220:0xc8280,221:0xc8280,222:0xc8280,223:0xc8280,224:0xc8280,225:0xc8280,226:0xc8280,227:0xc8280,228:0xc8280,229:0xc8280,230:0xc8280,231:0xc8280,232:0xc8280,233:0xc8280,234:0xc8280,235:0xc8280,236:0xc8280,237:0xc8280,238:0xc8280,239:0xc8280,240:0xc8280,241:0xc8280,242:0xc8280,243:0xc8280}[rev]
        fw=int(words[7],16)
        nub_stage=None
        value=int(words[6],16)
        detail=None
        irq219={}
        if rev in (219,220,221,222,223,224,225,226,227,228,229,230,231,232,233,234,235,236,237,238,239,240,241,242,243) and value>>24==0xdf and (value&0x3ffff)<65536 and ((value>>18)&63)<16:
            irq219=dict(irq_controllers=bool(value&8192),irq_specifiers=bool(value&16384),
                        irq_error_low12=(value&4095) if value&4096 else None,
                        irq_type_low12=None if value&4096 else value&4095)
            if rev in (222,223,224) and not value&4096 and value&1 and ((value>>18)&7)==7:
                if rev in (223,224,225,226,227,228,229,230,231,232,233,234,235,236,237,238,239,240,241,242,243):
                    irq219.update(gic_idle=bool(value&512),gic_triggered=bool(value&1024),gic_pending=bool(value&2048))
                mask=(value>>1)&255
                if rev==224:
                    irq219.update(event_source=bool(mask&2),loop_attached=bool(mask&4),workloop_callback=bool(mask&64))
                irq219.update(irq_type_low12=1,hw_mask=mask,hw_arrived=bool(mask&32),
                              hw_callback=bool(mask&64),hw_remasked=bool(mask&128))
            if rev==221 and not value&4096 and value&1 and ((value>>18)&7)==7:
                irq219.update(irq_type_low12=1,loop_mask=(value>>1)&255,loop_calls=(value>>9)&7)
            value=(value&0xfffc0000)|(0x38071 if value&32768 else 0x38011)
        if rev in (213,214,215,216,217,218,219,220,221,222,223,224,225,226,227,228,229,230,231,232,233,234,235,236,237,238,239,240,241,242,243) and value>>28==13 and value&0x3ffff in (0x38071,0x38011):
            detail=(value>>18)&63
            value&=~(63<<18)
        if rev in (212,213,214,215,216,217,218,219,220,221,222,223,224,225,226,227,228,229,230,231,232,233,234,235,236,237,238,239,240,241,242,243) and value>>28==13 and value&0xffffff in (0x38071,0x38011):
            nub_stage=(value>>24)&15
            if rev<215 and nub_stage>8:raise ValueError("invalid D212 nub stage")
            value&=0xffffff
            words[6]=f"{value:08X}"
        valid=value in (0x38011,0x38071)
        passed=words[0] in ("000000FA" if rev==171 else "000000F9" if enable else "000000E9","000000C1","000000A1") and words[1:4]==["00080007","00000003","00001800"] and words[5]=="00000000"
        if rev>=172:
            passed=words[0] in ("000000EF","000000FE","000000FD","000000FC","000000F2","000000F3","000000FB","000000F1","000000C1","000000A1") and words[1:4]==["00080007","00000003","00001800"] and words[5]=="00000000"
        usb={}
        if detail is not None and nub_stage>=6:
            if rev in (218,219,220,221,222,223,224,225,226,227,228,229,230,231,232,233,234,235,236,237,238,239,240,241,242,243) and nub_stage==15 and detail<16:
                usb.update(irq219)
                usb.update(provider_power_ok=bool(detail&1),provider_loop=bool(detail&2),
                           provider_level_irq=bool(detail&4),child_start_called=True,
                           child_start_ok=(detail&7)==7,start_detail=detail)
                detail=63 if detail&8 else 47
            elif rev in (217,218,219,220,221,222,223,224,225,226,227,228,229,230,231,232,233,234,235,236,237,238,239,240,241,242,243) and nub_stage==15:
                usb.update(child_start_called=detail!=24,child_start_ok=(detail&47)==47,
                           start_detail=detail)
                if detail in (25,26,27):detail=24
            if rev in (216,217,218,219,220,221,222,223,224,225,226,227,228,229,230,231,232,233,234,235,236,237,238,239,240,241,242,243) and nub_stage==15 and detail&32:
                usb.update(powered_halted=bool(detail&1),irq_attached=bool(detail&2),
                           irq_masked=bool(detail&4),irq_config_ok=bool(detail&8),irq_seen=bool(detail&16))
                detail=24
            usb["iokit_map"]=("id_ok","missing_range","wrong_physical_address","map_failed",
                              "null_address","short_map","id_mismatch","wrong_range_length")[detail&7]
            usb["direct_map"]=("not_run","map_failed","id_mismatch","id_ok")[(detail>>3)&3]
        if nub_stage is not None:
            usb["nub_stage"]=nub_stage
            usb["nub_result"]=("not_run","platform_missing","allocation_failed","init_failed",
                               "resources_failed","attach_failed","core_check_failed",
                               "start_failed","registration_requested")[min(8,nub_stage)]
            if rev in (215,216,217,218,219,220,221,222,223,224,225,226,227,228,229,230,231,232,233,234,235,236,237,238,239,240,241,242,243):
                usb["xdci_result"]=("base_class_or_size","pre_or_post_load","allocation_failed",
                    "init_failed","attach_failed","provider_or_id_failed","attached_verified")[nub_stage-9] if nub_stage>=9 else "not_attempted"
                usb["xdci_start_called"]=False
        if rev in (225,226,227,228,229,230,231,232,233,234,235,236,237,238,239,240,241,242,243) and words[0]=="00000038" and (int(words[3],16)>>16 & (0xfff0 if rev in (240,241,242,243) else 0xffff))==(0x2430 if rev==243 else 0x2420 if rev==242 else 0x2410 if rev==241 else 0x2400 if rev==240 else 0x2390 if rev==239 else 0x2380 if rev==238 else 0x2370 if rev==237 else 0x2360 if rev==236 else 0x2350 if rev==235 else 0x2340 if rev==234 else 0x2330 if rev==233 else 0x2320 if rev==232 else 0x2310 if rev==231 else 0x2300 if rev==230 else 0x2290 if rev==229 else 0x2280 if rev==228 else 0x2270 if rev==227 else 0x2260 if rev==226 else 0x2250):
            bits=int(words[2],16)
            usb.update(xdci_start_called=bool(bits&1),native_returned=bool(bits&2),
                       native_ok=bool(bits&4),native_power_request=bool(bits&8),
                       native_power_ready=bool(bits&16),native_irq_request=bool(bits&32))
            usb["child_start_ok"]=bool(bits&4)
            if rev in (227,228,229,230,231,232,233,234,235,236,237,238,239,240,241,242,243):
                usb["native_hooks"]=[k for i,k in enumerate(("keep_configs","transport_active","power_off","parameters","periodic_usage","periodic_set","get_workloop","loop_ready","loop_null"),16) if bits&(1<<i)]
                seq=(int(words[3],16)>>4)&4095
                if rev in (239,240,241,242,243):
                    usb["irq_trace"]={k:bool(seq&(1<<i)) for i,k in enumerate(("requested","invalid","busy","route_failed","registered","enabled","entered","returned","disabled","unregistered","mask_failed"))}
                    if rev in (240,241,242,243):
                        snap=int(words[3],16)>>15
                        field="offset304" if rev==240 else "event_size"
                        keys=("valid",field+"_register","ep0_register",field+"_unregister","ep0_unregister")
                        usb["irq_snapshots"]={k:bool(snap&(1<<i)) for i,k in enumerate(keys)}
                elif rev in (237,238):
                    pm={key:bool(seq&(1<<i)) for i,key in enumerate(("plane","parent_joined","child_joined","initial","set","nonzero","will","did"))}
                    pm["sampled"]=bool(seq&2048)
                    pm["level_capped_7"]=(seq>>8)&7 if pm["sampled"] and pm["child_joined"] else None
                    usb["power_trace"]=pm
                elif rev==236:
                    usb["transport_trace"]={key:bool(seq&(1<<i)) for i,key in enumerate(("queried","valid","run","halted","active_return","configurator","interface","mux","function_property","descendant","iterator_valid","scan_error"))}
                elif rev==235:
                    if seq&2048:
                        names=["missing","nonstring","standardBringup","iBridgeBringup","ncmAuxBringup","ncmAuxOnlyBringup","ncmBringup","standard","default","none","empty"]
                        usb.update(original_config=names[seq&15] if (seq&15)<len(names) else "other",write_attempted=bool(seq&16),write_ok=bool(seq&32),readback_ok=bool(seq&64))
                else:usb["missing_sequence"]=[("","usb-device-slp-ddr","eps-dir-bitmap","other")[(seq>>i)&3] for i in range(10,-1,-2) if (seq>>i)&3]
            if rev in (226,227,228,229,230,231,232,233,234,235,236,237,238,239,240,241,242,243):
                usb["native_access"]=[k for i,k in enumerate(("property_found","property_missing","memory_count","memory_index","memory_missing","nonzero_index","map","map_failed","irq_type","workloop"),6) if bits&(1<<i)]
                if rev in (229,230,231,232,233,234,235,236,237,238,239,240,241,242,243):
                    usb.update(hw_interrupters=(bits>>25)&63,count_initialized=bool(bits&0x80000000))
                if rev in (228,229,230,231,232,233,234,235,236,237,238,239,240,241,242,243):
                    if rev in (231,232,233,234,235,236,237,238,239,240,241,242,243):
                        v=int(words[4],16)
                        if rev<233 and v>>24==0xd1:
                            usb.update(publish_requested=bool(v&0x400000),state_before=(v>>16)&7,state_after=(v>>19)&7)
                            if v&0x800000:
                                usb.update(run_stop=bool(v&1),controller_halted=bool(v&2),ep0_mask=(v>>2)&3,speed_code=(v>>4)&15,event_enable_low=(v>>8)&255)
                    else:usb["middle_hash"]=words[4]
                    if rev in (232,233,234,235,236,237,238,239,240,241,242,243):
                        usb["timeline"]=[]
                        if rev in (238,239,240,241,242,243):
                            status=v>>24
                            usb["configuration"]=None
                            if rev==243 and seq&512 and 1 <= (status>>4) <= 12 and usb["native_ok"]:
                                if status>>4 <= 9:
                                    stages=("map_window","publish","observe_to_100ms","request_check",
                                            "observe_to_1s","observe_to_3s","inspect_transport",
                                            "sample_power","release_or_later")
                                    usb["first_irq_removal_stage"]=stages[(status>>4)-1]
                                    status=0xb0|(status&15)
                                usb["irq_removal_phase"]={10:"before_start_marker",11:"after_start_marker",12:"both"}[status>>4]
                                status=0xe0|(status&15)
                            if status>>4==14 and usb["native_ok"]:
                                usb["configuration"]=("standardBringup","missing_or_nonstring","provider_mismatch","other")[status&3]
                                usb["usable_request"]=("skipped","already_nonzero","returned_success","returned_error")[(status>>2)&3]
                        elif rev in (234,235,236,237):
                            usb["configuration"]={0xd4:"standardBringup",0xd5:"missing_or_nonstring",0xd6:"provider_mismatch",0xd7:"other"}.get(v>>24)
                        if (rev in (234,235,236,237,238,239,240,241,242,243) and usb["configuration"]) or (rev<234 and v>>24==(0xd3 if rev==233 else 0xd1)):
                            detail241=rev in (241,242,243) and bool(seq&16)
                            if detail241 and rev==243:
                                usb["reset_samples"]={}
                                for offset,key in ((0,"before_publish"),(6,"register"),(12,"unregister")):
                                    sample=(v>>offset)&63
                                    if sample&32:
                                        usb["reset_samples"][key]={name:bool(sample&(1<<bit)) for bit,name in enumerate(("ep0_out_active","ep0_in_active","device_reset","core_reset","halted"))}
                            if detail241 and rev==242:
                                usb["before_publish"]=dict(valid=bool(v&2048),command=v&15,active=bool(v&16),status=(v>>5)&15,event_size=bool(v&512),event_address=bool(v&1024))
                                usb["at_irq_register"]=dict(command=(v>>12)&15,active=bool(v&65536),address_changed=bool(v&131072))
                            if detail241:
                                for shift,key in ((0,"register"),(12,"unregister")):
                                    if shift and not seq&512:continue
                                    raw=(int(words[5],16)>>shift)&4095
                                    usb["irq_snapshots"][key]=dict(event_address=bool(raw&1),masked=bool(raw&2),device_events=bool(raw&4),run=bool(raw&8),reset=bool(raw&16),halted=bool(raw&32),ep0_mask=(raw>>6)&3,command_status=(raw>>8)&15)
                            for i,t in enumerate((0,100,1000,3000)):
                                if detail241 and i!=3:continue
                                x=(int(words[5],16)>>(8*i))&255
                                row=dict(ms=t,registered=bool(x&1),matched=bool(x&2),inactive=bool(x&4))
                                if x&128:row.update(run_stop=bool(x&8),halted=bool(x&16),ep0_mask=(x>>5)&3)
                                if rev==235 and seq&2048:row["standardBringup"]=bool(seq&(128<<i))
                                if rev in (233,234,235,236,237,238,239,240,241,242,243):
                                    c=(v>>(6*i))&63
                                    row["clients_valid"]=bool(c&32)
                                    if c&32:row.update(clients_capped_3=c&3,active_client=bool(c&4),matched_client=bool(c&8),opened=bool(c&16))
                                usb["timeline"].append(row)
                    else:
                        for label,shift in (("at_parameters",0),("after_start",16)):
                            v=int(words[5],16)>>shift
                            usb[label]=dict(field2628=v&63,field2638=(v>>6)&63,map448=bool(v&4096),map450=bool(v&8192)) if v&16384 else None
                else:usb["missing_property_hashes"]=words[4:6]
        if rev in (211,212,213,214,215,216,217,218,219,220,221,222,223,224,225,226,227,228,229,230,231,232,233,234,235,236,237,238,239,240,241,242,243) and fw>>29==5 and fw&0xfffff==0xc8280:
            status=fw>>20
            fw&=0xfffff
            usb["usb_kexts"]={name:dict(before=bool(status&(1<<i)),
                load_error=bool(status&(8<<i)),after=bool(status&(64<<i)))
                for i,name in enumerate(("IOUSBDeviceFamily","AppleUSBXDCI","IOUSBHostFamily"))}
        if rev==243 and words[0]=="00000038" and (
                (words[1].startswith("A503") and words[8].startswith(("BF","C1"))) or
                (words[1].startswith("A502") and words[8].startswith("C0"))):
            usb["stock_usb"]=decode_stock243(int(words[8],16),int(words[1],16))
            stock=usb["stock_usb"]
            if stock["status"]=="armed":
                if "configuration_at_publish" in stock and (
                        nub_stage!=15 or (int(words[2],16)&7)!=7 or not usb.get("native_ok")):
                    raise ValueError("D243 C3 configuration without native start")
                result=stock["after_reset_call"]["status"]
                if result=="before_publication":
                    if usb.get("nub_result")!="not_run":
                        raise ValueError("published provider in D243 C2 preview")
                    stock["frame"]="before_publication"
                elif result=="not_sampled" and usb.get("nub_result")=="not_run":
                    stock["frame"]="possible_bf_preview"
        elif rev==243 and words[0]=="00000038" and words[1].startswith("A503") and words[8].startswith(("B6","B7")):
            v=int(words[8],16)
            rep=(v>>16)&255
            state=(v>>13)&7
            bus1=words[8].startswith("B7")
            errors=("map_error","ambiguous","no_matching_ppid","read_error","changed",
                    "no_ee0_channel","invalid_bus_range") if bus1 else (
                    "map_error","ambiguous","no_owned_channel","read_error","changed")
            if (rep>=len(errors) and rep not in (8,9,10,11)) or state>2:
                raise ValueError("invalid D243 PHY record")
            usb["repeater"]={"sample":errors[rep] if rep<len(errors) else "stable",
                             "bus":int(bus1),"target_bus":bus1}
            if rep>=8:usb["repeater"].update(enabled=bool(rep&2),ready=bool(rep&1))
            usb["m31"]={"sample":("unavailable","changed","stable")[state]}
            if state==2:
                usb["m31"].update(fsel=(v>>4)&7)
                for bit,key in enumerate(("enabled","siddq_sel","siddq","sleepm",None,None,None,"por",
                                          "suspend_n","suspend_n_sel","override","fsel_sel","pll_en")):
                    if key:usb["m31"][key]=bool(v&(1<<bit))
        elif rev==243 and words[0]=="00000038" and (
                (words[1].startswith("A503") and words[8].startswith(("B8","B9","BA","BB","BC","BD"))) or
                (words[1].startswith("A508") and words[8].startswith("B7"))):
            # The tagged E word has replaced the generic USB flags.
            if words[8].startswith("BB"):
                usb["reset_timing"]=decode_reset_time243(int(words[8],16))
            elif words[8].startswith("BD"):
                pair=int(words[8],16)
                usb["combo_samples"]=dict(before_publish=decode_combo243((pair>>12)&4095),
                                          at_timeout=decode_combo243(pair&4095))
            elif words[8].startswith("BC"):
                pair=int(words[8],16)
                usb["ss_samples"]=dict(before_publish=decode_ss243((pair>>12)&4095),
                                       at_timeout=decode_ss243(pair&4095))
        elif rev==243 and words[0]=="00000038" and words[1].startswith("A509"):
            value=int(words[8],16)
            route=value&255
            stage=(value>>16)&255
            progress=(value>>12)&15
            pages=(value>>8)&15
            if (value>>24!=0xe2 or route>7 or words[1][4:6]!="00" or
                (route!=4 and (stage or progress or pages)) or progress>5 or pages>10 or
                (stage==0x57 and (progress!=5 or pages!=9))):
                raise ValueError("inconsistent USB route rejection")
            usb["prepublish_route"]=route
            usb["private_mapping"]=dict(stage=stage,progress=progress,pages=pages,
                                        verified=stage==0x57 and pages==9 and progress==5)
            usb["setup_submitted"]=False
        elif rev==243 and words[0]=="00000038" and words[1].startswith("A507"):
            usb["handoff_preflight"]=decode_handoff243(int(words[8],16))
        elif rev>=172:
            flags=int(words[8],16)>>20
            labels=PREFLIGHT_FLAGS
            usb.update(usb_flags=flags,usb_observations=[name for i,name in enumerate(labels) if flags&(1<<i)],
                     usb_snapshot_complete=((int(words[8],16)>>16)&15) in (4,13,14),
                     reset_stage=max(0,((int(words[8],16)>>16)&15)-8))
        if rev in (208,209,210,211,212,213,214,215,216,217,218,219,220,221,222,223,224,225,226,227,228,229,230,231,232,233,234,235,236,237,238,239,240,241,242,243) and words[0]=="000000F3" and words[1].endswith("0807"):
            status=int(words[1][:4],16)
            if status&0xc000!=0x4000:
                raise ValueError("invalid D208 registry marker")
            decode_registry(usb,rev,status)
            # Preserve raw rows for comparison with the screen.
            words[1]="00080007"
        if rev in (185,186,187,188,189,190,191,192,193,194,195,196,197,198,199,200,201,202,203,204,205,206,207,208,209,210,211,212,213,214,215,216,217,218,219,220,221,222,223,224,225,226,227,228,229,230,231,232,233,234,235,236,237,238,239,240,241,242,243) and words[0]=="000000F3" and usb["reset_stage"]==2:
            code=int(words[2],16)
            polls=(code>>16)&15
            if code>>24!=0x85 or polls>8:
                raise ValueError("invalid D185 timeout trace")
            usb.update(gcc_before=code&127,gcc_timeout=(code>>8)&127,
                       extra_wait_ms=polls*100,gcc_final_differs=bool(code&0x100000),
                       dsts_changed=bool(code&0x200000),gctl_changed=bool(code&0x400000),
                       initial_dctl="00F00000" if code&0x800000 else "00000000",
                       timeout_dctl=words[3],timeout_dsts=words[4],final_dctl=words[5],
                       reset_bit_set=bool(int(words[5],16)&0x40000000))
            passed=words[1]=="00080007"
        elif rev>=175 and words[0]=="000000F3" and int(words[2],16)>>24:
            code=int(words[2],16)
            names=("inventory_errors","route_changed","usb_matches","ufs_matches","ufs_route",
                   "bank_zero","smr3","s2cr3","sctlr","fsr","core_id","gctl","cb3_slot_plus_one",
                   "usb_flags","dctl","dsts","dalepena","event_size","event_count")
            usb.update(guard_phase=code>>24,guard_failures=[n for i,n in enumerate(names) if code&(1<<i)],
                       first_observed=words[3],dctl=words[4],dsts=words[5])
            passed=words[1]=="00080007"
        if rev>=174:usb["event_address_cleared"]=words[0]=="000000FD"
        if rev>=177:
            usb["disabled_address_roundtrip"]=words[0]=="000000FE"
            if usb["disabled_address_roundtrip"]:usb["event_address_cleared"]=True
            if words[0]=="000000F4":
                code=int(words[2],16)
                usb.update(address_step=code>>24,address_mask=code&0xffffff,
                           first_observed=words[3],address_read=words[4],address_restore=words[5])
                passed=words[1]=="00080007"
        if rev>=178:
            del usb["disabled_address_roundtrip"]
            usb["halted_ring_roundtrip"]=words[0]=="000000EF"
            if usb["halted_ring_roundtrip"]:usb["event_address_cleared"]=True
            if usb.get("address_step",0)>=3:
                usb["size_read"]=usb.pop("address_read")
                usb["size_restore"]=usb.pop("address_restore")
        if rev in (182,183,184,185,186,187,188,189,190,191,192,193,194,195,196,197,198,199,200,201,202,203,204,205,206,207,208,209,210,211,212,213,214,215,216,217,218,219,220,221,222,223,224,225,226,227,228,229,230,231,232,233,234,235,236,237,238,239,240,241,242,243):
            usb.update(asid_ownership_verified=False,local_cb3_asid3_cycle=words[0]=="000000EA")
            if words[0]=="000000EB":
                v=int(words[2],16)
                names=("ttbr0_zero","ttbr0_ff","ttbr1_ff","ttbr0_changed","ttbr1_changed",
                       "cbar_changed","cba2r_changed","ttbr0_asid3","ttbr1_asid3",
                       "cbar_format","cba2r_format","attribute_ff")
                if v==0x53000000: issues=["release_map"]
                elif v>>24!=0x52 or v==0x52000000: issues=["missing_handoff"]
                else: issues=[f"cb{bank}_{name}" for bank in (0,2) for bit,name in enumerate(names)
                              if v&(1<<(bank*6+bit))]
                if rev in (183,184,185,186,187,188,189,190,191,192,193,194,195,196,197,198,199,200,201,202,203,204,205,206,207,208,209,210,211,212,213,214,215,216,217,218,219,220,221,222,223,224,225,226,227,228,229,230,231,232,233,234,235,236,237,238,239,240,241,242,243):
                    m=int(words[3],16)
                    if m>>24!=0x54:
                        issues=["missing_handoff"]
                    else:
                        if v==0x52000000:issues=[]
                        usb["bank_modes"]={}
                        for bank in (0,2):
                            flags=(m>>(bank*6))&4095
                            if not flags&1:
                                issues.append(f"cb{bank}_not_sampled")
                                continue
                            names183=("sampled","sctlr_m","sctlr_zero","tcr_zero","epd0","epd1",
                                      "ttbr1_zero","sctlr_ff","tcr_ff","sctlr_changed","tcr_changed","ttbr0_zero")
                            usb["bank_modes"][f"cb{bank}"]={k:bool(flags&(1<<i)) for i,k in enumerate(names183)}
                            issues.extend(f"cb{bank}_{names183[i]}" for i in range(7,11) if flags&(1<<i))
                usb["retained_checks"]=issues
                passed=words[1]=="00080007" and words[5]=="00000000"
            elif words[0]=="000000EA":usb["retained_checks"]=[]
        if rev==181:
            usb.update(asid_ownership_verified=False,local_cb3_asid3_cycle=words[0]=="000000EA")
            if words[0]=="000000EB":
                v=int(words[2],16)
                usb["retained_checks"]=[name for bit,name in ((1,"release_map"),(2,"cb0_format"),(8,"cb2_format"),(16,"cb0_read"),(64,"cb2_read"),(256,"cb0_collision"),(1024,"cb2_collision")) if v&bit] if v&0xfffff800==0x1810000 else ["missing_handoff"]
                passed=words[1]=="00080007" and words[5]=="00000000"
            elif words[0]=="000000EA":usb["retained_checks"]=[]
        if rev==180:
            usb.update(local_cb3_asid3_cycle=words[0]=="000000EC",asid_ownership_verified=False)
        route_ok="000000EA" if rev>=181 else "000000EC" if rev==180 else "000000EE"
        if rev>=179 and words[0] in (route_ok,"000000ED"):
            lo,mid,hi,counts=map(lambda x:int(x,16),words[2:6])
            if rev in (191,192,193,194,195,196,197,198,199,200,201,202,203,204,205,206,207,208,209,210,211,212,213,214,215,216,217,218,219,220,221,222,223,224,225,226,227,228,229,230,231,232,233,234,235,236,237,238,239,240,241,242,243) and words[0]=="000000EA":
                if rev>=204 and lo&0xe000==0xc000:
                    pairs=[(j,i) for i in range(6) for j in range(i)]
                    usb.update(forward_mask=lo&31,reverse_mask=(lo>>5)&31,
                               blocks_16k=(lo>>10)&7,sorted_contiguous=bool(counts>>31),
                               shared_16k=[p for k,p in enumerate(pairs) if counts&(1<<(16+k))])
                    if rev in (206,207,208,209,210,211,212,213,214,215,216,217,218,219,220,221,222,223,224,225,226,227,228,229,230,231,232,233,234,235,236,237,238,239,240,241,242,243):
                        usb.pop("shared_16k")
                        decode_registry(usb,rev,counts>>16)
                    if rev>=205 and usb["sorted_contiguous"]:
                        rank=lo&1023
                        if rank>=720: raise ValueError("invalid six-page permutation")
                        remaining=list(range(6))
                        offsets=[]
                        for weight in (120,24,6,2,1,1):
                            index,rank=divmod(rank,weight)
                            offsets.append(remaining.pop(index))
                        edges=[b-a for a,b in zip(offsets,offsets[1:])]
                        roles=("L0","L1","L2","L3","event","transfer")
                        usb.update(page_offsets_4k=offsets,
                                   physical_order=[roles[offsets.index(i)] for i in range(6)],
                                   forward_mask=sum(1<<i for i,d in enumerate(edges) if d==1),
                                   reverse_mask=sum(1<<i for i,d in enumerate(edges) if d==-1))
                    counts &= 0xffff
                    lo=(lo&0xffff0000)|0xd105
                if rev in (201,202,203,204,205,206,207,208,209,210,211,212,213,214,215,216,217,218,219,220,221,222,223,224,225,226,227,228,229,230,231,232,233,234,235,236,237,238,239,240,241,242,243) and lo&0xffff==0xd105:
                    flags=lo>>16
                    usb.update(page_range_mask=flags&63,pages_distinct=bool(flags&64),
                               usb_registered=bool(flags&128),ufs_registered=bool(flags&256),
                               page_validator_present=bool(flags&512),cb3_registered=bool(flags&1024))
                    if rev>=203:usb["offset_mask_16k"]=flags>>12
                    if rev>=202:usb["local_page_check"]=bool(flags&2048)
                    lo=5
                if rev>=196:
                    trial=hi&0x1ffff
                    if rev in (198,199,200,201,202,203,204,205,206,207,208,209,210,211,212,213,214,215,216,217,218,219,220,221,222,223,224,225,226,227,228,229,230,231,232,233,234,235,236,237,238,239,240,241,242,243):
                        out,inc=(trial>>8)&15,trial>>12
                        trial &= 255
                        if out>4 or inc>4 or (inc and (out!=1 if rev==198 else not out)) or ((out or inc) and trial!=17):
                            raise ValueError("invalid EP0 parameter trial")
                        names=("skipped","restored","readback_failed","restore_failed","unstable")
                        usb.update(ep0_out_params=names[out],ep0_in_params=names[inc],ep0_command_sent=False)
                    if rev>=197:
                        session=trial>>4
                        trial &= 15
                        if session>4 or (session and trial not in (1,3,4)):
                            raise ValueError("invalid session trial")
                        usb["session_trial"]=("skipped","restored","unchanged","restore_failed","state_changed")[session]
                    if trial>4 or (trial and mid>>8!=(0xd19540 if rev==243 else 0xd09540 if rev==242 else 0xcf9540 if rev==241 else 0xce9540 if rev==240 else 0xcd9540 if rev==239 else 0xcc9540 if rev==238 else 0xcb9540 if rev==237 else 0xca9540 if rev==236 else 0xc99540 if rev==235 else 0xc89540 if rev==234 else 0xc79540 if rev==233 else 0xc69540 if rev==232 else 0xc59540 if rev==231 else 0xc49540 if rev==230 else 0xc39540 if rev==229 else 0xc29540 if rev==228 else 0xc19540 if rev==227 else 0xc09540 if rev==226 else 0xbf9540 if rev==225 else 0xbe9540 if rev==224 else 0xbd9540 if rev==223 else 0xbc9540 if rev==222 else 0xbb9540 if rev==221 else 0xba9540 if rev==220 else 0xb99540 if rev==219 else 0xb89540 if rev==218 else 0xb79540 if rev==217 else 0xb69540 if rev==216 else 0xb59540 if rev==215 else 0xb49540 if rev==214 else 0xb39540 if rev==213 else 0xb29540 if rev==212 else 0xb19540 if rev==211 else 0xb09540 if rev==210 else 0xa99540 if rev==209 else 0xa89540 if rev==208 else 0xa79540 if rev==207 else 0xa69540 if rev==206 else 0xa59540 if rev==205 else 0xa49540 if rev==204 else 0xa39540 if rev==203 else 0xa29540 if rev==202 else 0xa19540 if rev==201 else 0xa09540 if rev==200 else 0x999540 if rev==199 else 0x989540 if rev==198 else 0x979540 if rev==197 else 0x969540)):
                        raise ValueError("invalid speed trial")
                    usb["hs_trial"]=("skipped","restored","unchanged","restore_failed","state_changed")[trial]
                    hi &= ~0x1ffff
                if rev>=194:
                    sample=(mid>>9)&127
                    state=sample>>5
                    if state!=1 and sample&31:raise ValueError("invalid D194 registry record")
                    usb["clock_sample"]=("unmapped","stable","invalid","changed")[state]
                    if state==1:
                        usb.update(utmi_selected=bool(sample&1),pipe_status_sw=bool(sample&2),
                                   utmi_disabled=bool(sample&4),usb2_susphy=bool(sample&8),
                                   usb3_susphy=bool(sample&16))
                    if rev>=195:
                        profile=(mid>>16)&255
                        if state==1:
                            if not profile&128:raise ValueError("invalid D195 registry record")
                            usb.update(dcfg_speed=profile&7,utmi_vbus_valid_bit=bool(profile&8),
                                       sw_session_select=bool(profile&16),lane0_power_bit=bool(profile&32),
                                       phyif_bit=bool(profile&64))
                        elif profile:raise ValueError("invalid D195 registry record")
                        mid &= ~0xff0000
                    mid &= ~0xfe00
                if mid>>8!=(0xd10000 if rev==243 else 0xd00000 if rev==242 else 0xcf0000 if rev==241 else 0xce0000 if rev==240 else 0xcd0000 if rev==239 else 0xcc0000 if rev==238 else 0xcb0000 if rev==237 else 0xca0000 if rev==236 else 0xc90000 if rev==235 else 0xc80000 if rev==234 else 0xc70000 if rev==233 else 0xc60000 if rev==232 else 0xc50000 if rev==231 else 0xc40000 if rev==230 else 0xc30000 if rev==229 else 0xc20000 if rev==228 else 0xc10000 if rev==227 else 0xc00000 if rev==226 else 0xbf0000 if rev==225 else 0xbe0000 if rev==224 else 0xbd0000 if rev==223 else 0xbc0000 if rev==222 else 0xbb0000 if rev==221 else 0xba0000 if rev==220 else 0xb90000 if rev==219 else 0xb80000 if rev==218 else 0xb70000 if rev==217 else 0xb60000 if rev==216 else 0xb50000 if rev==215 else 0xb40000 if rev==214 else 0xb30000 if rev==213 else 0xb20000 if rev==212 else 0xb10000 if rev==211 else 0xb00000 if rev==210 else 0xa90000 if rev==209 else 0xa80000 if rev==208 else 0xa70000 if rev==207 else 0xa60000 if rev==206 else 0xa50000 if rev==205 else 0xa40000 if rev==204 else 0xa30000 if rev==203 else 0xa20000 if rev==202 else 0xa10000 if rev==201 else 0xa00000 if rev==200 else 0x990000 if rev==199 else 0x980000 if rev==198 else 0x970000 if rev==197 else 0x960000 if rev==196 else 0x950000 if rev==195 else 0x940100 if rev==194 else 0x930100 if rev==193 else 0x920100 if rev==192 else 0x910000) or lo!=5 or hi&0x1ffff:
                    raise ValueError("invalid D191 registry record")
                if rev>=193:usb["local_gate_checked"]=True
                if rev>=192:usb["pinned_after_unlock"]=True
                fields=("exclusive","coherent","quiescent","cb3","two_page_range",
                        "page_validator","usb_provider","idle")
                usb["registry_missing"]=[s for i,s in enumerate(fields) if mid&(1<<i)]
                mid=0
            bits=lo|(mid<<32)|((hi&0x1ffff)<<64)
            ok=words[0]==route_ok
            usb.update(active_banks=[i for i in range(81) if bits&(1<<i)],
                       route_samples=(hi>>17)&127,route_failure=hi>>24,
                       route_counts=dict(zip(("valid","translate","bypass","fault"),
                                             [(counts>>i)&255 for i in (0,8,16,24)])),
                       halted_ring_roundtrip=True if ok else None,
                       event_address_cleared=True if ok else None,asid_ownership_verified=False)
            passed=words[1]=="00080007"
        if rev in (186,187,188,189,190,191,192,193,194,195,196,197,198,199,200,201,202,203,204,205,206,207,208,209,210,211,212,213,214,215,216,217,218,219,220,221,222,223,224,225,226,227,228,229,230,231,232,233,234,235,236,237,238,239,240,241,242,243) and words[0] in ("000000EA","000000ED"):
            usb["retained_runtime_ok"]=words[0]=="000000EA"
            if usb["route_failure"]&128:
                usb.pop("route_counts")
                usb.update(bank_phase=(counts>>16)&255,cb0_issue=counts&255,cb2_issue=(counts>>8)&255)
        if rev in (188,189,190,191,192,193,194,195,196,197,198,199,200,201,202,203,204,205,206,207,208,209,210,211,212,213,214,215,216,217,218,219,220,221,222,223,224,225,226,227,228,229,230,231,232,233,234,235,236,237,238,239,240,241,242,243) and words[0] in ("000000EA","000000ED"):
            if words[0]=="000000EA":
                usb.update(cb3_detached_checks=3,private_mapping_rechecked=True)
            elif usb["route_failure"]&128:
                labels=("sctlr","ttbr0","ttbr1","tcr","tlb_busy","fsr","changed","invalid")
                usb["cb3_issues"]=[s for i,s in enumerate(labels) if counts&(1<<(24+i))]
        if rev in (189,190,191,192,193,194,195,196,197,198,199,200,201,202,203,204,205,206,207,208,209,210,211,212,213,214,215,216,217,218,219,220,221,222,223,224,225,226,227,228,229,230,231,232,233,234,235,236,237,238,239,240,241,242,243):
            usb["private_setup_verified"]=words[0]=="000000EA"
            usb["setup_submitted"]=False
            if usb.get("bank_phase")==5:
                usb["setup_issue"]=counts>>24
                usb.pop("cb3_issues",None)
        if rev in (209,210,211,212,213,214,215,216,217,218,219,220,221,222,223,224,225,226,227,228,229,230,231,232,233,234,235,236,237,238,239,240,241,242,243) and words[0] in ("000000EA","000000F3") and reset&0x80000000:
            driver=reset>>16
            reset&=65535
            usb["metaclasses"]={name:bool(driver&(1<<i)) if driver&0x4000 else None
                                for i,name in enumerate(REGISTRY_NAMES)}
            usb["matched_active"]={name:bool(driver&(128<<i)) if usb.get("registry_complete") else None
                                   for i,name in enumerate(REGISTRY_NAMES)}
        if rev==243 and words[0]=="00000038" and words[1].startswith("A5"):
            if words[1].startswith("A503") and words[8].startswith("B8"):
                def controller(v):
                    if not v&2048:raise ValueError("invalid D243 controller sample")
                    return dict(speed=v&7,port_cap=(v>>4)&3,core_reset=bool(v&8),
                                hs_suspend=bool(v&64),hs_reset=bool(v&128),
                                ss_suspend=bool(v&256),ss_reset=bool(v&512),
                                disable_clock_gating=bool(v&1024))
                pair=int(words[8],16)
                usb["controller_samples"]=dict(before_publish=controller(pair>>12),
                                               last_timeout=controller(pair))
            if words[1].startswith("A503") and words[8].startswith(("B9","BA")):
                def session(v):
                    return dict(utmi_selected=bool(v&1),phystatus_sw=bool(v&2),
                                clock_disabled=bool(v&4),vbus_valid_override=bool(v&8),
                                sw_session_select=bool(v&16),mock_utmi_enabled=bool(v&32),
                                mock_utmi_off=bool(v&64))
                pair=int(words[8],16)
                usb["session_samples"]=dict(before_publish=session(pair>>17),
                    last_timeout=session(pair>>10),timeout_refclkper=pair&1023)
                if words[8].startswith("BA"):
                    usb["session_samples"]["vbus_trial"]=True
                    if not (pair&0x1ffff):
                        usb["session_samples"].update(last_timeout=None,timeout_refclkper=None)
            marker=int(words[1],16)
            stage=(marker>>16)&255
            flags=(marker>>8)&255
            stages={1:"preflight_denied",2:"transition_failed",3:"utmi_ready",
                    6:"event_cleanup_failed",7:"other_preflight_flags",8:"session_check_failed",9:"usb_route_rejected"}
            if stage not in stages or flags>63:
                raise ValueError("invalid D243 HS photo marker")
            usb["hs_handoff"]=dict(stage=stages[stage],reset_flags=flags,
                native_reset={0:"not_observed",1:"entered",3:"error",5:"success",
                    11:"timeout_invalid_read",19:"timeout_still_set",35:"timeout_late_clear"}.get(flags,"mixed"),
                bank_stage=(marker>>4)&15,event_step=marker&15)
            if "stock_usb" in usb:
                stock=usb["stock_usb"]
                if stock["status"]=="armed":
                    usb["hs_handoff"]["stage"]=stock["before_publish"]["path"]+"_ready"
                elif stock["phase"]=="after_reset":
                    usb["hs_handoff"]["stage"]="post_reset_failed"
                    usb["hs_handoff"]["driver_reset_result"]="io_error"
        if rev==243 and words[0]=="00000038" and reset&0x8000:
            labels=("no_irq_sample","setting_zero","setting_nonzero","zero_return_zero",
                    "nonzero_return_zero","zero_return_nonzero","nonzero_return_nonzero",
                    "will_zero","will_nonzero","did_zero","did_nonzero")
            def pm_label(n):
                return labels[n] if n<len(labels) else "no_callback" if n==15 else "unknown"
            usb["power_at_irq"]={"register":pm_label((reset>>4)&15),
                                 "unregister":pm_label((reset>>8)&15),
                                 "final_level_capped_7_or_zero_if_unavailable":(reset>>12)&7}
            tag=reset>>28
            if tag in (14,15):
                value=int(words[5],16)
                if tag==15:
                    usb["removal_call_delta"]=value or None
                else:
                    regs=value>>28==13
                    stage=(value>>24)&15 if regs else value>>28
                    names=("no_sample","buffer_failed","buffer_created","command_failed",
                           "command_created","command_created","descriptor_ok","descriptor_failed")
                    if stage>=len(names):
                        raise ValueError("invalid D243 DMA stage")
                    if regs:
                        flags=("buffer_access","segment_requested","segment_ok","segment_failed",
                               "add_requested","add_ok","add_failed","irq_enable_called")
                        usb["event_registers"]={name:bool(value&(1<<bit)) for bit,name in enumerate(flags)}
                        usb["event_registers"]["first_error_low16"]=(value>>8)&65535 if value&8 else None
                        usb["event_dma"]={"stage":names[stage]}
                    else:
                        usb["event_dma"]={"stage":names[stage],
                            "mapper_argument":bool(value&0x08000000) if stage>=6 else stage==5 if stage>=4 else None,
                            "ioreturn_low27":value&0x07ffffff if stage>=6 else None}
                usb["irq_snapshots"].pop("register",None)
                usb["irq_snapshots"].pop("unregister",None)
                usb["timeline"]=[]
                tag=10
            if tag in (8,9,10,11,12,13):
                trace=(reset>>16)&4095
                usb["first_nonzero_power"]=dict(
                    level_capped_7=trace&7,
                    result=("pending" if trace else "not_seen","zero","positive","negative")[(trace>>3)&3],
                    registered=bool(trace&32), unregistered=bool(trace&64),
                )
                if tag!=13:
                    if tag!=11:
                        usb["workloop_removal"]={8:"not_observed",9:"releaseEventChain",
                                                 10:"mRemoveEvent",12:"both"}[tag]
                    names=("free","unregister_in_free","loop_attached","loop_detached","unregister_in_detach")
                    usb["event_source_trace"]={name:bool(trace&(128<<i)) for i,name in enumerate(names)}
                else:
                    usb["first_nonzero_power"].update(
                        another_nonzero=bool(trace&128), later_zero=bool(trace&256),
                        overlap=bool(trace&512), removal_before_registration=bool(trace&1024),
                        repeated_event=bool(trace&2048))
                reset &= 0xffff
            reset &= 0xffff000f
        return dict(revision=rev,**usb,local_sync_ok=rev>=171 and fw==expected and valid,sctlr_cycle_ok=enable and fw==expected and valid,rows=rows,reset_code=reset>>16,seconds=reset&65535,
                    page_audit_ok=passed,ep0_replay_ok=passed,hardware_dma_tested=False,
                    ttbr_roundtrip=(fw&0xfff)==0x280,high_ttbr_roundtrip=fw==expected and valid,
                    high_status=None if fw==0xffffffff else fw>>12,
                    tcr2_read=words[6],tcr2_xor=None if value==0xffffffff else f"{value^0x38011:08X}",
                    tcr2_fields_match=(value&0x3801f)==0x38011)
    if raw.startswith((b"HES165-",b"HES166-",b"HES167-",b"HES168-")):
        fw=int(words[7],16)
        passed=words[0] in ("000000E9" if raw.startswith(b"HES168-") else "000000D9" if raw.startswith(b"HES167-") else "000000C9","000000C1","000000A1") and words[1:4]==["00080007","00000003","00001800"] and words[5:7]==["00000000","00000000"]
        return dict(revision=int(raw[3:6]),rows=rows,reset_code=reset>>16,seconds=reset&65535,
                    page_audit_ok=passed,ep0_replay_ok=passed,hardware_dma_tested=False,
                    ttbr_roundtrip=(fw&0xfff)==0x280, high_ttbr_roundtrip=fw==(0xa8280 if raw.startswith(b"HES168-") else 0x98280 if raw.startswith(b"HES167-") else 0x88280),
                    high_status=None if fw==0xffffffff else fw>>12)
    if raw.startswith(b"HES164-"):
        fw=int(words[7],16)
        passed=words[0] in ("000000B9","000000A1") and words[1:4]==["00080007","00000003","00001800"] and words[5:7]==["00000000","00000000"]
        return dict(revision=164,rows=rows,reset_code=reset>>16,seconds=reset&65535,
                    page_audit_ok=passed,ep0_replay_ok=passed,hardware_dma_tested=False,
                    ttbr_roundtrip=fw<2048 and fw & 0x300 in (0x100,0x200) and fw & 0xf0==0x80)
    if raw.startswith(b"HES159-"):
        fw=int(words[7],16)
        return dict(revision=159, rows=rows, reset_code=reset >> 16, seconds=reset & 65535,
                    ttbr_roundtrip=fw<2048 and fw & 0x300 in (0x100,0x200) and fw & 0xf0==0x80,
                    page_audit_ok=words[0] in ("000000A9","000000A1") and words[1:4]==["00080007","00000003","00001800"],
                    hardware_dma_tested=False)
    if raw.startswith(b"HES157-"):
        return dict(revision=157, rows=rows, reset_code=reset >> 16, seconds=reset & 65535,
                    page_audit_ok=words[:4]==["00000097","00080007","00000003","00001800"] and
                    words[5:9]==["00000000","00000000","00000005","00040400"],
                    hardware_dma_tested=False)
    if raw.startswith(b"HES156-"):
        return dict(revision=156, rows=rows, reset_code=reset >> 16, seconds=reset & 65535,
                    pre_config_ok=words[:2]==["00000087","00080007"] and words[8]=="00040400",
                    hardware_dma_tested=False)
    if raw.startswith(b"HES155-"):
        return dict(revision=155, rows=rows, reset_code=reset >> 16, seconds=reset & 65535,
                    stable_config=words[:2]==["00000077","00080007"] and words[8]=="00040400",
                    hardware_dma_tested=False)
    return dict(revision=154, rows=rows, reset_code=reset >> 16, seconds=reset & 65535,
                software_trial_ok=(words[:2] == ["00000067", "00080007"] and
                                   words[3:6] == ["00000000", "00000340", "00000005"] and
                                   words[6:9] == ["000100FF", "000000E0", "00000400"]))


def records(chunks):
    """Resynchronize on a prefix, retaining at most 95 bytes between reads."""
    buf = b""
    for chunk in chunks:
        buf += chunk
        while True:
            start = buf.find(PREFIX)
            if start < 0:
                buf = buf[-(len(PREFIX)-1):]
                break
            buf = buf[start:]
            if len(buf) < LENGTH:
                break
            try:
                record = decode(buf[:LENGTH])
            except ValueError:
                buf = buf[1:]
                continue
            yield record
            buf = buf[LENGTH:]


def decode_live_db(raw):
    from live243 import decode_live
    if not re.fullmatch(rb'HES2D[BCDE]-[0-9A-F]{80}-[0-9A-F]{8}',raw) or zlib.crc32(raw[:88])!=int(raw[88:],16):
        raise ValueError('invalid DB record')
    w=[int(raw[i:i+8],16) for i in range(7,87,8)]
    if w[9]>>23!=int(raw[4:6],16)<<1 or w[6]>>(30 if raw[4:6]==b'DE' else 29):
        raise ValueError('invalid DB tag')
    fields=[raw[4:6].decode('ascii')]
    for i,k in enumerate('PCSDEFAB4567K'):
        if w[6]&(1<<(16+i)):
            fields.append(f'{k}{(w[i//2]>>(16*(i%2)))&65535:04X}')
    trace_present=bool(w[6]&(1<<29))
    marks=(0 if trace_present else w[7])|((w[8]&63)<<32)
    fields.extend(f'{i+1:02X}' for i in range(38) if marks&(1<<i))
    for prefix,mask,count in [('IRQ',w[8]>>6,12),('DMA',w[9],15)]:
        flags=''.join(f'{i+1:X}' for i in range(count) if mask&(1<<i))
        if flags:fields.append(prefix+flags)
    sides=''.join(k+str((w[8]>>(18+2*i))&3) for i,k in enumerate('PESABCF')
                  if (w[8]>>(18+2*i))&3)
    if sides:fields.append('SIDE'+sides)
    fields.append('BARS'+''.join('?CG!'[(w[9]>>(15+2*i))&3] for i in range(4)))
    result={'fields':fields}
    if trace_present:
        t=w[7]
        cells=[(t>>(6*i))&63 for i in range(4)]
        result['ep0_trace']=dict(pre_read=bool(t&(1<<24)),write_returned=bool(t&(1<<25)),
            command_returned=bool(t&(1<<26)),error=bool(t&(1<<27)) if t&(1<<26) else None,
            reads=[dict(active=bool(c&16),status=c&15) if c&32 else None for c in cells],
            checkpoints_01_to_20_replaced=True)
    try:
        result['decoded']=decode_live([v for v in fields if len(v)!=2 or int(v,16)>=0x15])
    except ValueError as exc:
        result['field_error']=str(exc)
    return result


def dc_stripe(frame,position):
    """Project the DC marker lanes from the live QR, independently of its payload."""
    p=position
    a,b,c,d=p.top_left,p.top_right,p.bottom_right,p.bottom_left
    # Unit square to the four detected corners of the symbol (no quiet zone).
    dx,dy=b.x-c.x,b.y-c.y
    ex,ey=d.x-c.x,d.y-c.y
    sx,sy=a.x-b.x+c.x-d.x,a.y-b.y+c.y-d.y
    det=dx*ey-ex*dy
    if not det:
        return {'first_poll':'unknown'}
    g,h=(sx*ey-ex*sy)/det,(dx*sy-sx*dy)/det
    pixels=frame.convert('L')
    def score(left,top):
        peak=0
        for y in range(top-12,top+24):
            bright=0
            for x in range(left+12,left+68,2):
                u,v=(x-790)/370,(y-1350)/370
                den=1+g*u+h*v
                if den<0.1:
                    return None
                i=round((a.x+((1+g)*b.x-a.x)*u+((1+h)*d.x-a.x)*v)/den)
                j=round((a.y+((1+g)*b.y-a.y)*u+((1+h)*d.y-a.y)*v)/den)
                if not (0<=i<pixels.width and 0<=j<pixels.height):
                    return None
                bright+=pixels.getpixel((i,j))>=115
            peak=max(peak,bright)
        return peak
    first,second=score(1200,1550),score(1200,1602)
    aligned,shifted=score(1200,1654),score(1312,1654)
    result='unknown'
    if None not in (first,second,aligned,shifted) and min(first,second)>=22:
        if aligned>=22 and shifted<=4:
            result='idle'
        if shifted>=22 and aligned<=4:
            result='busy'
    return dict(first_poll=result,bright_samples_of_28=[first,second,aligned,shifted])


def photo(path):
    try:
        import zxingcpp
        from PIL import Image
    except ImportError as exc:
        raise SystemExit("Photo support requires 'uv run --with pillow --with zxing-cpp hes/scripts/read154.py --image FILE'") from exc
    with Image.open(path) as frame:
        symbols = zxingcpp.read_barcodes(frame, formats=zxingcpp.BarcodeFormat.QRCode)
    results,live = [],[]
    for symbol in symbols:
        try:
            if symbol.bytes.startswith((b'HES2DB-',b'HES2DC-',b'HES2DD-',b'HES2DE-')):
                live.append(decode_live_db(symbol.bytes))
                if symbol.bytes.startswith((b'HES2DC-',b'HES2DD-',b'HES2DE-')):
                    live_position=symbol.position
            else:
                results.append(decode(symbol.bytes))
        except ValueError:
            continue
    if len(results)>1 or len(live)>1 or not (results or live):
        raise ValueError(f'expected one snapshot or one pair, found {len(results)} snapshots and {len(live)} live codes')
    if not live:
        return results[0]
    if results and results[0].get('revision')!=243:
        raise ValueError('unexpected snapshot with DB')
    data=results[0] if results else {'snapshot_missing':True}
    if live[0]['fields'][0]=='DB':
        return dict(data,live_db=live[0])
    data['live_'+live[0]['fields'][0].lower()]=live[0]
    with Image.open(path) as frame:
        data['dc_stripe']=dc_stripe(frame,live_position)
    return data


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    source = ap.add_mutually_exclusive_group()
    source.add_argument("--image", type=Path)
    source.add_argument("--log", type=Path)
    args = ap.parse_args()
    try:
        if args.image:
            print(json.dumps(photo(args.image)))
            return
        reader = args.log.open("rb") if args.log else sys.stdin.buffer
        found = False
        try:
            for record in records(iter(lambda: reader.read1(4096), b"")):
                print(json.dumps(record), flush=True)
                found = True
        finally:
            if args.log:
                reader.close()
        if not found:
            raise ValueError("no valid HES154/155 record")
    except (ValueError, OSError) as exc:
        ap.error(str(exc))


if __name__ == "__main__":
    main()
