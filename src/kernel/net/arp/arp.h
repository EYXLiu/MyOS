
#pragma once

#include <stdint.h>

#define ARP_HTYPE_ETHERNET 0x0001
#define ARP_PTYPE_IPV4     0x0800

#define ARP_OPCODE_REQUEST 0x0001
#define ARP_OPCODE_REPLY   0x0002

#define ARP_CACHE_SIZE 16

#define ARP_PACKET_SIZE 28

typedef struct __attribute__((packed)){
    uint16_t hardware_type;
    uint16_t protocol_type;

    uint8_t hardware_size;
    uint8_t protocol_size;

    uint16_t opcode;

    uint8_t sender_mac[6];
    uint8_t sender_ip[4];

    uint8_t target_mac[6];
    uint8_t target_ip[4];
} ARPPacket;

typedef struct{
    uint8_t ip[4];
    uint8_t mac[6];
    uint8_t valid;
} ARPEntry;

void ARP_Initialize(void);
void ARP_Receive(const uint8_t* packet, uint32_t length);
void ARP_SendRequest(const uint8_t target_ip[4]);
int ARP_Lookup(const uint8_t ip[4], uint8_t mac_out[6]);
void ARP_AddEntry(const uint8_t ip[4], const uint8_t mac[6]);
