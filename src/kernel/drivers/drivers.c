#include "drivers.h"
#include <drivers/gpu/gpu.h>
#include <drivers/rtl8139/rtl8139.h>
#include <drivers/keyboard/keyboard.h>
#include <drivers/timer/pit.h>

void Drivers_Initialize() {
    GPU_Initialize();
    RTL8139_Initialize();
    Keyboard_Initialize();
    PIT_Initialize(100);
}
