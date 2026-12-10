#pragma once

#include <stdint.h>

#define UDP_PROTOCOL 17
#define UDP_HEADER_SIZE 8
#define UDP_MAX_PORTS 16

typedef void (*UDP_ReceiveCallback) (
    const uint8_t *data,
    uint16_t length,
    const uint8_t source_ip[4],
    uint16_t source_port
);

void UDP_Initialize(void);

int UDP_Bind(uint16_t port, UDP_ReceiveCallback callback);
int UDP_Send(const uint8_t destination_ip[4], uint16_t source_port, uint16_t destination_port, const uint8_t *data, uint16_t length);
void UDP_Receive(const uint8_t *packet, uint32_t length, const uint8_t source_ip[4], const uint8_t destination_ip[4]);
