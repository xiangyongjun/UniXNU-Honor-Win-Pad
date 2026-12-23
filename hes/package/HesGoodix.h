#pragma once
#include "HesThp.h"
#include "HesTouchCalibration.h"
namespace hes {
// THESCI1500. Keep per-device state off the kernel stack.
struct Goodix {
    static constexpr unsigned cols=28, rows=44, cells=rows*cols;
    static constexpr unsigned address=0x1058c, initial=4500;
    static constexpr unsigned versionAddress=0x10014, alternateAddress=0x10474, alternateInitial=4096;
    ThpSession bus{};
    struct Reference {
        int32_t baseline[cells]{};
        unsigned warm=0,noise=0,limit=0;
    };
    // The two packet types can have different resting levels. Keep
    // calibration per type but track contacts across the shared surface.
    Reference reference[2]{};
    uint16_t queue[cells]{};
    uint16_t signal[cells]{};
    HesFinger prior[10]{};
    unsigned active=0, kind=0, matrixCount=0;
    // Provisional tuning, to be measured with the matching panel.
    unsigned threshold=500;
    bool transpose=true;
    Orientation orientation{};
    bool autoSensitivity=false;
    // Only a changing, checksummed header can trigger a missed-IRQ read.
    uint8_t lastHeader[16]{};
    enum Probe { SpiError, Invalid, Unchanged, Changed };
    enum Identity { NoTransfer, Standard, Alternate, AllZero, AllOnes, BadChecksum };
    // The first six values are also the short-read status on the USB trace.
    enum FrameStatus { ValidHeader, EmptyHeader, HighHeader, BadLength, BadNext,
                       BadSum, Truncated, BadBodySum, BadBlock, ShortMatrix, BadPoints };
    FrameStatus lastDecode=ValidHeader;
    Identity identify();
    template<class Sleep> Identity detect(Sleep sleep,unsigned &attempts){
        attempts=0;
        for(;;){
            ++attempts;
            auto id=identify();
            if(id==Standard || id==Alternate || id==NoTransfer || attempts==5)return id;
            sleep(350);
        }
    }
    FrameStatus headerStatus() const;
    Probe probe();
    void remember();
    bool configure(geni_spi *);
    bool parse(const uint8_t *,unsigned,HesFinger *,unsigned *);
    unsigned warm() const {return kind?reference[kind-10].warm:0;}
    void reset(){
        active=kind=matrixCount=0;
        bus.frameBytes=bus.frameAddress==alternateAddress?alternateInitial:initial;
        for(auto &r:reference)r.warm=r.noise=r.limit=0;
        __builtin_memset(lastHeader,0,sizeof(lastHeader));
    }
};
}
extern "C" bool hes_goodix_irq(hes::Goodix *);
class IOService;
// Provider must route falling edges from GPIO158. The index is the
// provider's interrupt index, never the raw GPIO number. The caller owns
// the configured SPI bus, heap state, provider and serialized workloop.
extern "C" bool hes_start_goodix(hes::Goodix *,geni_spi *,IOWorkLoop *,IOService *,int);
extern "C" void hes_stop_goodix();
