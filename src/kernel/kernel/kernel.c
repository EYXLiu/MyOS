#include "kernel.h"

#include <drivers/rtl8139/rtl8139.h>
#include <drivers/keyboard/keyboard.h>
#include <shell/shell.h>
#include <arch/i686/io.h>

void Kernel_Run(void) {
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
        Shell_PingUpdate();
        Shell_Update();

        __asm__ volatile ("cli" ::: "memory");

        if (Event_IsEmpty()) {
            __asm__ volatile ("sti; hlt" ::: "memory");
        } else {
            __asm__ volatile ("sti" ::: "memory");
        }
    }
}