#include "keyboard.h"
#include <shell/shell.h>
#include <kstring/string.h>
#include <kernel/event/event.h>
#include <arch/i686/irq.h>
#include <arch/i686/io.h>
#include <stdbool.h>

static bool g_ShiftPressed = false;
static bool g_CtrlPressed = false;

void keyboard_handler(Registers* regs) {
    (void)regs;

    uint8_t scancode = i686_inb(0x60);

    Event_Push((KernelEvent) {
        .type = EVENT_KEYBOARD,
        .data = scancode
    });
}

void Keyboard_Initialize() {
    i686_IRQ_RegisterHandler(1, keyboard_handler);
}


void Keyboard_Process(uint8_t scancode) {
    // Shift pressed
    if (scancode == 0x2A || scancode == 0x36) {
        g_ShiftPressed = true;
        return;
    }

    // Shift released
    if (scancode == 0xAA || scancode == 0xB6) {
        g_ShiftPressed = false;
        return;
    }

    // Ignore key-release scancodes
    if (scancode & 0x80)
        return;

    // Prevent out-of-bounds array access
    if (scancode >= KEYBOARD_LAYOUT_SIZE)
        return;

    char c = g_ShiftPressed
        ? kbd_US_shift[scancode]
        : kbd_US[scancode];

    if (c)
        Shell_KeyboardInput(c);
}