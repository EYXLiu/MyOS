#pragma once

#include <stdint.h>

#define DNS_PORT 53
#define DNS_LOCAL_PORT 53000
#define DNS_MAX_PACKET_SIZE 512

typedef void (*DNS_ResolveCallback)(const char* hostname, const uint8_t ip[4], int success);

void DNS_Initialize();
void DNS_SetCallback(DNS_ResolveCallback callback);

int DNS_Query(const char* hostname);
