#pragma once

#include <stdint.h>
#include <kernel/event/event.h>

void RTL8139_Reset();
void RTL8139_Initialize();
void RTL8139_Poll();

void RTL8139_SendARPRequest();
