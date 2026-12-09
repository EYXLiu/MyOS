
#pragma once

#include <stdint.h>

#define IPV4_VERSION 4
#define IPV4_HEADER_MIN_SIZE 20

#define IPV4_PROTOCOL_ICMP 1
#define IPV4_PROTOCOL_TCP  6
#define IPV4_PROTOCOL_UDP  17

#define IPV4_LOCAL_ADDRESS 10, 0, 2, 15

typedef struct __attribute__((packed)) {
    uint8_t version_ihl;
    uint8_t tos;

    uint16_t total_length;
    uint16_t identification;

    uint16_t flags_fragment;

    uint8_t ttl;
    uint8_t protocol;

    uint16_t checksum;

    uint8_t source_ip[4];
    uint8_t destination_ip[4];
} IPv4Header;

void IPv4_Initialize();
void IPv4_Receive(const uint8_t* packet, uint32_t length);
int IPv4_Send(const uint8_t destination[4], uint8_t protocol, const uint8_t* payload, uint16_t payload_length);
uint16_t IPv4_Checksum(const void* data, uint32_t length);

int ParseIPv4(const char* str, uint8_t ip[4]);
