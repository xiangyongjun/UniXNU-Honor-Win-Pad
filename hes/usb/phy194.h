#pragma once
namespace hesusb {
// Kaanapali path in 181cf phy-qcom-m31-eusb2.c. Backend owns the
// board-specific tables and validates every masked write by readback.
// Successful calls retain references for the controller lifetime.
struct Phy194 {
    enum Stage { denied, supplies, repeater, clock, settle, assertReset,
                 hold, releaseReset, setup, frequency, overrides, resetTable, ready };
    template<class Board> static Stage init(Board &b){
        if(!b.exclusiveKaanapali())return denied;
        if(!b.suppliesOn())return supplies;
        if(!b.repeaterReady()){
            b.suppliesOff();
            return repeater;
        }
        if(!b.clockOn()){
            b.repeaterOff();
            b.suppliesOff();
            return clock;
        }
        auto run=[&](){
            if(!b.delayUs(1500,2000))return settle;
            if(!b.reset(true))return assertReset;
            if(!b.delayUs(100,150))return hold;
            if(!b.reset(false))return releaseReset;
            if(!b.verifySetup())return setup;
            if(!b.verifyFsel())return frequency;
            if(!b.verifyOverrides())return overrides;
            if(!b.verifyResetTable())return resetTable;
            return ready;
        };
        Stage stage=run();
        if(stage!=ready){
            b.quarantine();
            b.clockOff();
            b.repeaterOff();
            b.suppliesOff();
        }
        return stage;
    }
};
}
