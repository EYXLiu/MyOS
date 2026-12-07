#pragma once

#include <stdint.h>

void RTL8139_Reset();
void RTL8139_Initialize();
void RTL8139_Poll();

void RTL8139_SendARPRequest();
