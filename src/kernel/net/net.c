#include "net.h"

#include <net/arp/arp.h>
#include <net/ethernet/ethernet.h>
#include <net/icmp/icmp.h>
#include <net/ipv4/ipv4.h>
#include <drivers/rtl8139/rtl8139.h>

#define GATEWAY_ADDRESS 10, 0, 2, 2

void Network_Initialize() {
    ARP_Initialize();
    IPv4_Initialize();
    Ethernet_Initialize();
    ICMP_Initialize();

    // resolve gateway address first so next request goes through
    uint8_t gateway_ip[4] = {GATEWAY_ADDRESS};
    ARP_SendRequest(gateway_ip);
}