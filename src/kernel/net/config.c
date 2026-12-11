#include "config.h"
#include <string.h>
#include <memory.h>

static NetworkConfig config;

void NetworkConfig_Initialize() {
    memset(&config, 0, sizeof(config));

    config.ip_address[0] = 10;
    config.ip_address[1] = 0;
    config.ip_address[2] = 2;
    config.ip_address[3] = 15;

    config.subnet_mask[0] = 255;
    config.subnet_mask[1] = 255;
    config.subnet_mask[2] = 255;
    config.subnet_mask[3] = 0;

    config.gateway[0] = 10;
    config.gateway[1] = 0;
    config.gateway[2] = 2;
    config.gateway[3] = 2;

    config.dns_server[0] = 10;
    config.dns_server[1] = 0;
    config.dns_server[2] = 2;
    config.dns_server[3] = 3;
}

NetworkConfig* NetworkConfig_Get() {
    return &config;
}