#pragma once

#include <stdint.h>

typedef struct {
    uint8_t mac_address[6];

    uint8_t ip_address[4];
    uint8_t subnet_mask[4];
    uint8_t gateway[4];

    uint8_t dns_server[4];
} NetworkConfig;

void NetworkConfig_Initialize();
NetworkConfig* NetworkConfig_Get();