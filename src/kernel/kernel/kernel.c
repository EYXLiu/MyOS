#include "kernel.h"

#include <drivers/rtl8139/rtl8139.h>
#include <drivers/keyboard/keyboard.h>
#include <shell/shell.h>
#include <arch/i686/io.h>

void Kernel_Run(void)
{
    KernelEvent event;

    for (;;) {
        while (Event_Pop(&event)) {
            switch (event.type) {

                case EVENT_NETWORK_RX:
                    RTL8139_Poll();
                    break;

                case EVENT_KEYBOARD:
                    Keyboard_Process((uint8_t)event.data);
                    break;

                case EVENT_TIMER:
                    // process timer event
                    break;

                default:
                    break;
            }
        }

        __asm__ volatile ("hlt");
    }
}