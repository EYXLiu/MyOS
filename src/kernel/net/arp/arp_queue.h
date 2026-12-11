#pragma once

#include <stdint.h>

#define ARP_PENDING_PACKET_COUNT 8
#define ARP_PENDING_PACKET_MAX_SIZE 1500

void ARP_QueueInitialize();
int ARP_QueueIPv4Packet(const uint8_t destination_ip[4], const uint8_t* packet, uint16_t length);
void ARP_FlushPending(const uint8_t destination_ip[4], const uint8_t destination_mac[6]);
