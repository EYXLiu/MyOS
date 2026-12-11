#include "net.h"

#include <net/arp/arp.h>
#include <net/ethernet/ethernet.h>
#include <net/icmp/icmp.h>
#include <net/ipv4/ipv4.h>
#include <drivers/rtl8139/rtl8139.h>
#include <net/udp/udp.h>
#include <net/tcp/tcp.h>
#include <net/dns/dns.h>
#include <net/config.h>
#include <net/http/http.h>
#include <debug.h>

#define GATEWAY_ADDRESS 10, 0, 2, 2

void Network_Initialize() {
    // config
    NetworkConfig_Initialize();

    // link layer
    Ethernet_Initialize();
    ARP_Initialize();

    // network layer
    IPv4_Initialize();

    // transport protocols
    ICMP_Initialize();
    UDP_Initialize();
    TCP_Initialize();

    DNS_Initialize();
    HTTP_Initialize();
}

void Network_Process() {
    RTL8139_Poll();
}