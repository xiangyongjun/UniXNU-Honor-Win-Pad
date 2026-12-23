#pragma once
#include <stdint.h>
namespace hesufs {
// live.dtb /soc/apps-smmu@15000000: skip one global IRQ. INTIDs include
// the SPI bias of 32. ID1 exposes only the first 81 context banks.
constexpr unsigned faultIntid(unsigned bank) {
    return bank < 22    ? 129 + bank
           : bank < 34  ? 213 + bank - 22
           : bank < 65  ? 347 + bank - 34
           : bank < 80  ? 427 + bank - 65
           : bank == 80 ? 450
                        : 0;
}
extern "C" int armcpu_spi_attach(uint32_t, bool, void (*)(void *), void *, uint32_t *, uint64_t *);
// ArmCpu retains handler and cookie for the life of the kernel. Owner and
// context bank must remain pinned even if registration readback fails.
template <class IO> class FaultLine {
    IO *io = nullptr;
    uint32_t first = 0;
    bool registered = false;
    static void interrupt(void *cookie) {
        auto &self = *static_cast<FaultLine *>(cookie);
        uint32_t status = self.io->faultStatus();
        if (!(status & 0xc00001feu))
            return;
        uint32_t empty = 0;
        __atomic_compare_exchange_n(&self.first, &empty, status, false, __ATOMIC_RELEASE,
                                    __ATOMIC_RELAXED);
        self.io->clearFault(status & 0xc00001feu);
        if (status & (1u << 30))
            self.io->terminateStall();
    }

  public:
    FaultLine() = default;
    FaultLine(const FaultLine &) = delete;
    uint32_t fault() const { return __atomic_load_n(&first, __ATOMIC_ACQUIRE); }
    bool healthy() const { return registered && !fault() && !(io->faultStatus() & ~0x600u); }
    bool bind(IO &bus, unsigned bank) {
        unsigned intid = faultIntid(bank);
        if (io || !intid || (bus.faultStatus() & ~0x600u))
            return false;
        io = &bus;
        uint32_t config = 0;
        if (armcpu_spi_attach(intid, false, interrupt, this, &config, nullptr) != 0 ||
            (config & 7) != 3)
            return false;
        registered = true;
        return healthy();
    }
};
} // namespace hesufs
