#pragma once

#include <stdint.h>

void PIT_Initialize(uint32_t frequency);
uint32_t PIT_GetTicks();