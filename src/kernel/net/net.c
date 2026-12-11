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
#include <debug.h>

#define GATEWAY_ADDRESS 10, 0, 2, 2

// echo the message back to the sender
void UDP_EchoServer(const uint8_t *data, uint16_t length, const uint8_t source_ip[4], uint16_t source_port) {
    log_debug("UDP", "Received Packet");
    UDP_Send(source_ip, 5000, source_port, data, length);
    log_debug("UDP", "Echo sent!");
}

void TCP_TestReceiver(TCP_Connection* connection, const uint8_t* data, uint16_t length) {
    log_debug("TCP", "Received Data");
    printf("%s", data);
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

    DNS_Initialize();

    // UDP and TCP testing
    UDP_Bind(5000, UDP_EchoServer);
    TCP_SetReceiveCallback(TCP_TestReceiver);
}

void Network_Process() {
    RTL8139_Poll();
}