#pragma once
#include "HesBoard.h"
struct geni_spi;
namespace hes {
constexpr unsigned maxFrame=8192;
struct ThpSession {
    geni_spi *spi;
    uint32_t frameAddress;
    unsigned frameBytes;
    bool (*decode)(void *,const uint8_t *,unsigned,HesFinger *,unsigned *);
    void *context;
    uint8_t tx[maxFrame+8],rx[maxFrame+8];
    enum Failure { None, Setup, Transfer, Decode, InvalidPoints, Publish };
    Failure failure=None;
    int transferStatus=0;
    // Return a larger required receive size only for a verified header.
    unsigned (*requiredBytes)(const uint8_t *,unsigned)=nullptr;
    unsigned retryBytes=0;
    // The board owns transport selection. This always represents one
    // complete CS0 transaction, including address and dummy bytes.
    int (*exchange)(const uint8_t *,uint8_t *,unsigned)=nullptr;
};
inline bool readHeader(uint8_t *tx,unsigned bytes,uint32_t address) {
    if(!tx || !bytes || bytes>maxFrame || !address || bytes-1>UINT32_MAX-address) return false;
    tx[0]=0xf1;
    for(unsigned i=0;i<4;i++) tx[i+1]=uint8_t(address>>(24-i*8));
    __builtin_memset(tx+5,0xff,bytes+3);
    return true;
}
}
// Thread context, serialized by the IRQ owner. Allocate ThpSession off-stack.
extern "C" bool hes_thp_read(hes::ThpSession *);
extern "C" bool hes_thp_irq(hes::ThpSession *);
