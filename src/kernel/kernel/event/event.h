# pragma once

#include <stdint.h>
#include <stdbool.h>

typedef enum {
    EVENT_NONE = 0,

    EVENT_KEYBOARD,
    EVENT_NETWORK_RX,
    EVENT_NETWORK_TX,
    EVENT_TIMER,

} EventType;

typedef struct {
    EventType type;
    uint32_t data;
} KernelEvent;

#define EVENT_QUEUE_SIZE 128

void Event_Initialize();

bool Event_Push(KernelEvent event);

bool Event_Pop(KernelEvent* event);

bool Event_IsEmpty();