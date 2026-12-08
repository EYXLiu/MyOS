#include "shell.h"
#include <stdio.h>
#include <arch/i686/irq.h>
#include <string.h>
#include <kstring/string.h>
#include <stdbool.h>
#include <drivers/timer/pit.h>

static KString g_Ks;

void Shell_Initialize() {
    g_Ks = KS_Init();
    printf("FroggOS:%s> ", "test");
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

        KS_ClearString(&g_Ks);

        printf("FroggOS:%s> ", "test");
        return;
    }

    KS_AppendChar(&g_Ks, c);
    printf("%c", c);
}