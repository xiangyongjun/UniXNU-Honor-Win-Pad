#pragma once
#include <stdint.h>
#include "QcomGlink.h"
extern "C" bool hes_battery_attach(QcomGlink *,unsigned,unsigned);
extern "C" void hes_battery_poll(uint64_t);
// Caller owns verified HES SMEM (0x81d00000) and IPCC (0x1106000) mappings.
// Single serialized owner. Do not start a second GLINK endpoint.
extern "C" bool hes_soccp_start(volatile uint8_t *,uint32_t,volatile uint32_t *,uint32_t,unsigned,unsigned);
extern "C" bool hes_soccp_poll(uint64_t);
extern "C" void hes_ucsi_monitor_enable();
