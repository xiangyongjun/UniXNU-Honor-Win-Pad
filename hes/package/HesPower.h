#pragma once
#include <stdint.h>
namespace hes {
// Qualcomm BATTMGR wire layout from Iceland. Only GET opcodes are constructible.
enum Field { Status,Present,Capacity,Voltage,Temperature,Cycles,Design,Full,
             Online,UsbVoltage,UsbCurrent,UsbAdapter,Fields };
struct FieldKey { uint32_t op,prop; };
constexpr FieldKey fields[Fields]={{48,0},{48,2},{48,4},{48,7},{48,12},{48,15},{48,16},{48,17},
                                  {50,0},{50,1},{50,3},{50,7}};
struct Sample {
    int32_t raw[Fields];
    unsigned valid;
    bool has(Field f) const {return valid & (1u<<f);}
};
struct Units {
    unsigned capacityDivisor; // 1 for percent or 100 for centipercent
    unsigned temperatureMultiplier; // to hundredths C
};
struct Power {
    unsigned pct,mv,usbMv,usbMa,designMah,fullMah,cycles,adapter;
    int tempCenti;
    bool online,charging,full,pd,pps;
};
inline bool decode(const Sample &s,Units units,Power &p) {
    if((units.capacityDivisor!=1 && units.capacityDivisor!=100) ||
       (units.temperatureMultiplier!=1 && units.temperatureMultiplier!=10)) return false;
    for(unsigned i=0;i<Fields;i++) if(!s.has(Field(i))) return false;
    auto v=s.raw;
    if(v[Present]!=1 || v[Online]<0 || v[Online]>1 || v[Status]<1 || v[Status]>4 ||
       v[Capacity]<0 || unsigned(v[Capacity])>100*units.capacityDivisor ||
       v[Voltage]<2000000 || v[Voltage]>6000000 || v[Cycles]<0 ||
       v[Design]<=0 || v[Full]<=0 || v[UsbVoltage]<0 || v[UsbCurrent]<0 ||
       v[UsbAdapter]<0) return false;
    int64_t temp=int64_t(v[Temperature])*units.temperatureMultiplier;
    if(temp < -5000 || temp>12000) return false;
    p={};
    p.pct=(unsigned(v[Capacity])+units.capacityDivisor/2)/units.capacityDivisor;
    p.mv=v[Voltage]/1000; p.tempCenti=int(temp); p.cycles=v[Cycles];
    p.fullMah=v[Full]/1000; p.designMah=v[Design]/1000;
    p.online=v[Online]; p.charging=p.online && v[Status]==1;
    p.full=p.online && v[Status]==4;
    if(p.online) {
        p.usbMv=v[UsbVoltage]/1000;
        p.usbMa=v[UsbCurrent]/1000;
        p.adapter=v[UsbAdapter]<=8 ? unsigned(v[UsbAdapter]) : 0;
        p.pps=p.adapter==8;
        p.pd=p.adapter==6 || p.adapter==7 || p.pps;
    }
    return true;
}
struct Poll {
    Sample data{};
    unsigned index=0;
    bool pending=false;
    uint64_t sent=0;
    bool request(uint32_t (&out)[6],uint64_t now) {
        if(pending || index>=Fields) return false;
        auto k=fields[index];
        out[0]=32778; out[1]=1; out[2]=k.op; out[3]=0; out[4]=k.prop; out[5]=0;
        sent=now; pending=true;
        return true;
    }
    bool receive(const uint8_t *bytes,unsigned size) {
        if(!pending || index>=Fields || !bytes || size!=24) return false;
        uint32_t msg[6]; __builtin_memcpy(msg,bytes,sizeof msg);
        if(msg[0]!=32778 || msg[1]!=1 || msg[2]!=fields[index].op || msg[3]!=fields[index].prop) return false;
        if(!msg[5]) {data.raw[index]=int32_t(msg[4]); data.valid|=1u<<index;}
        pending=false; ++index;
        return true;
    }
    void timeout(uint64_t now) {
        if(pending && now-sent>=400) {pending=false; ++index;}
    }
};
}
