#include "kernel.h"

#include <drivers/keyboard/keyboard.h>
#include <shell/shell.h>
#include <net/net.h>
#include <net/http/http.h>
#include <arch/i686/io.h>

void Kernel_Run(void) {
    KernelEvent event;

    for (;;) {
        while (Event_Pop(&event)) {
            switch (event.type) {

                case EVENT_NETWORK_RX:
                    Network_Process();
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
        HTTP_Process();
        Shell_NetworkUpdate();
        Shell_Update();

        __asm__ volatile ("cli" ::: "memory");

        if (Event_IsEmpty()) {
            __asm__ volatile ("sti; hlt" ::: "memory");
        } else {
            __asm__ volatile ("sti" ::: "memory");
        }
    }
}