#include "shell.h"
#include <stdio.h>
#include <arch/i686/io.h>
#include <arch/i686/irq.h>
#include <string.h>
#include "shell_commands.h"
#include <kstring/string.h>
#include "shell_parse.h"
#include <stdbool.h>
#include "keyboard.h"
#include <debug.h>

static KString g_Ks;
static bool g_ShiftPressed = false;
static bool g_CtrlPressed = false;

Directory* g_Dir;

void keyboard_handler(Registers* Reg) {
    uint8_t scancode = i686_inb(0x60);
    switch (scancode) {
    case 0x2A:
    case 0x36:
        g_ShiftPressed = true;
        break;
    case 0xAA:
    case 0xB6:
        g_ShiftPressed = false;
        break;
    case 0x1D:
        g_CtrlPressed = true;
    case 0x9D:
        g_CtrlPressed = false;
    default:
        if (!(scancode & 0x80)) {
            char c;
            if (g_ShiftPressed) { 
                c = kbd_US_shift[scancode];
            } else {
                c = kbd_US[scancode];
            }
            if (c) {
                if (c == '\b') {
                    if (g_Ks.len > 0) {
                        KS_RemoveChar(&g_Ks);
                        printf("%c", c);
                    }
                } else {
                    KS_AppendChar(&g_Ks, c);
                    printf("%c", c);
                }
            }
        }
        break;
    }
    i686_outb(0x20, 0x20);
}

void Shell_Print() {
    if (g_Ks.string[0] == 0) return;
    
    ParsedCommand pc = Shell_Parse(&g_Ks);
    char* command = pc.cmd;

    if (strncmp(command, "froggo", 7) == 0) {
        Shell_Froggo(&pc);
    } else if (strncmp(command, "help", 5) == 0) {
        Shell_Help();
    } else if (strncmp(command, "clear", 6) == 0) {
        Clear();
    } else if (strncmp(command, "ls", 2) == 0) {
        Shell_LS(g_Dir);
    } else if (strncmp(command, "echo", 5) == 0) {
        Shell_Echo(&pc, g_Dir);
    } else if (strncmp(command, "cat", 4) == 0) {
        Shell_Cat(&pc, g_Dir);
    }  else if (strncmp(command, "cd", 3) == 0) {
        Shell_CD(&pc, g_Dir);
    } else if (strncmp(command, "mkdir", 6) == 0) {
        Shell_Mkdir(&pc, g_Dir);
    } else if (strncmp(command, "mkfile", 7) == 0) {
        Shell_Mkfile(&pc, g_Dir);
    } else if (strncmp(command, "rmdir", 6) == 0) {
        Shell_Rmdir(&pc, g_Dir);
    } else if (strncmp(command, "rmfile", 7) == 0) {
        Shell_Rmfile(&pc, g_Dir);
    } else if (strncmp(command, "size", 5) == 0) {
        Shell_Sizefile(&pc, g_Dir);
    } else {
        printf("zsh: command not found: %s\n", command);
    }
    Shell_Free(&pc);
}

void Shell_Initialize(Directory* dir) {
    i686_IRQ_RegisterHandler(1, keyboard_handler);
    g_Ks = KS_Init();
    g_Dir = dir;
}

void Shell_Run() {
    printf("FroggOS:%s> ", g_Dir->name);
    for (;;) {
        // atomic check and halt
        __asm__ volatile (
            "cli\n"
            "cmpl $0, %0\n"
            "je 1f\n"
            "sti\n"
            "jmp 2f\n"
            "1:\n"
            "sti\n"
            "hlt\n"
            "2:\n"
            :
            : "m"(g_Ks.len)
            : "memory", "cc"
        );

        if (g_Ks.len > 0) {
            char c = g_Ks.string[g_Ks.len - 1];

            if (c == '\n' || c == '\r') {
                KS_RemoveChar(&g_Ks);
                Shell_Print();
                KS_ClearString(&g_Ks);
                printf("FroggOS:%s> ", g_Dir->name);
            }
        }
    }
}
