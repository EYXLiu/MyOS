#include "event.h"

static KernelEvent g_Queue[EVENT_QUEUE_SIZE];

static volatile uint32_t g_Head = 0;
static volatile uint32_t g_Tail = 0;

void Event_Initialize() {
    g_Head = 0;
    g_Tail = 0;
}

bool Event_Push(KernelEvent event) {
    uint32_t next = (g_Tail + 1) % EVENT_QUEUE_SIZE;

    if (next == g_Head)
        return false;

    g_Queue[g_Tail] = event;

    g_Tail = next;

    return true;
}

bool Event_Pop(KernelEvent* event) {
    if (event == 0 || g_Head == g_Tail)
        return false;

    *event = g_Queue[g_Head];

    g_Head = (g_Head + 1) % EVENT_QUEUE_SIZE;

    return true;
}

bool Event_IsEmpty() {
    return g_Head == g_Tail;
}