
#include "shell.h"
#include "shell_commands.h"

#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#include <kstring/string.h>

#define SHELL_PROMPT "FroggOS> "
#define SHELL_INPUT_MAX 256

static KString g_Ks;
static bool g_prompt_pending = false;

void Shell_Initialize(void) {
    g_Ks = KS_Init();
    printf(SHELL_PROMPT);
}

void Shell_KeyboardInput(char c) {
    if (c == '\b') {
        if (g_Ks.len > 0) {
            KS_RemoveChar(&g_Ks);
            printf("\b");
        }
        return;
    }

    if (c == '\n' || c == '\r') {
        printf("\n");

        if (g_Ks.len > 0)
            Shell_Execute(g_Ks.string);

        KS_ClearString(&g_Ks);
        if (Shell_IsBusy()) {
            g_prompt_pending = true;
        } else {
            printf(SHELL_PROMPT);
        }
        return;
    }

    if (g_Ks.len >= SHELL_INPUT_MAX - 1)
        return;

    if (c < 32 || c > 126)
        return;

    KS_AppendChar(&g_Ks, c);
    printf("%c", c);
}

void Shell_Update() {
    if (g_prompt_pending && !Shell_IsBusy()) {
        g_prompt_pending = false;
        printf(SHELL_PROMPT);
    }
}
