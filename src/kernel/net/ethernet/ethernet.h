#pragma once

#include <stdint.h>

#define ETHERTYPE_IPV4 0x0800
#define ETHERTYPE_ARP  0x0806

#define ETH_ADDR_LEN 6
#define ETH_HEADER_SIZE 14

typedef struct __attribute__((packed)) {
    uint8_t destination[6];
    uint8_t source[6];
    uint16_t ethertype;
} EthernetHeader;

void Ethernet_Initialize();
void Ethernet_Receive(const uint8_t* frame, uint32_t length);
void Ethernet_Send(const uint8_t destination[6], uint16_t ethertype, const uint8_t* payload, uint32_t payload_length);