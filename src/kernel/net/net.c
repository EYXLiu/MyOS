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

void TCP_Test2(TCP_Connection* connection, const uint8_t* data, uint16_t length) {
    log_debug("TCP", "Received data!");
    TCP_SendData(connection, data, length);
}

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

    // application layer
    DNS_Initialize();
    HTTP_Initialize();

    // tcp test
    TCP_Connection* listener = TCP_Listen(1234);
    TCP_SetConnectionCallback(listener, TCP_Test2);

}

void Network_Process() {
    RTL8139_Poll();
}