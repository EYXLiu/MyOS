#pragma once

#include <stdint.h>

#define ICMP_ECHO_REPLY   0
#define ICMP_ECHO_REQUEST 8

void ICMP_Initialize();
void ICMP_Receive(const uint8_t *packet, uint32_t length, const uint8_t source_ip[4]);
int ICMP_SendEchoRequest(const uint8_t destination[4], uint16_t identifier, uint16_t sequence);

int ICMP_PingActive();
int ICMP_PingSucceeded();
void ICMP_PingReset();
