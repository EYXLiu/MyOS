#include "shell.h"
#include <stdio.h>
#include <arch/i686/irq.h>
#include <string.h>
#include "shell_commands.h"
#include <kstring/string.h>
#include "shell_parse.h"
#include <stdbool.h>
#include <drivers/timer/pit.h>

static KString g_Ks;

Directory* g_Dir;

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
    } else if (strncmp(command, "time", 5) == 0) {
        printf("current uptime: %u\n", PIT_GetTicks() / 100);
    } else {
        printf("zsh: command not found: %s\n", command);
    }
    Shell_Free(&pc);
}

void Shell_Initialize(Directory* dir) {
    g_Ks = KS_Init();
    g_Dir = dir;
}

void Shell_Run() {
    printf("FroggOS:%s> ", g_Dir->name);
}

void Shell_KeyboardInput(char c) {
    if (c == '\b') {
        if (g_Ks.len > 0) {
            KS_RemoveChar(&g_Ks);
            printf("%c", c);
        }
        return;
    }

    if (c == '\n' || c == '\r') {
        printf("\n");

        Shell_Print();
        KS_ClearString(&g_Ks);

        printf("FroggOS:%s> ", g_Dir->name);
        return;
    }

    KS_AppendChar(&g_Ks, c);
    printf("%c", c);
}