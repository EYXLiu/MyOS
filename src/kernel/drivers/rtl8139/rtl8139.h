#pragma once

#include <stdint.h>
#include <kernel/event/event.h>

void RTL8139_Reset();
void RTL8139_Initialize();
void RTL8139_Poll();
void RTL8139_SendPacket(const uint8_t *data, uint16_t length);

void RTL8139_GetMAC(uint8_t mac_out[6]);
