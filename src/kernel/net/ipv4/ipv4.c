
#include "ipv4.h"

#include <net/ethernet/ethernet.h>
#include <net/arp/arp.h>
#include <net/arp/arp_queue.h>
#include <net/icmp/icmp.h>
#include <net/udp/udp.h>
#include <net/tcp/tcp.h>
#include <net/config.h>

#include <string.h>
#include <memory.h>
#include <debug.h>

static uint16_t next_identification = 1;

static uint16_t ReadBE16(const uint8_t* p) {
    return ((uint16_t)p[0] << 8) | p[1];
}

static void WriteBE16(uint8_t* p, uint16_t value) {
    p[0] = value >> 8;
    p[1] = value & 0xFF;
}

static int IsLocalIP(const uint8_t ip[4]) {
    NetworkConfig* config = NetworkConfig_Get();
    uint8_t* local_ip = config->ip_address;

    return memcmp(ip, local_ip, 4) == 0;
}

uint16_t IPv4_Checksum(const void* data, uint32_t length) {
    const uint8_t* bytes = data;
    uint32_t sum = 0;

    while (length > 1)
    {
        sum += ((uint16_t)bytes[0] << 8) | bytes[1];
        bytes += 2;
        length -= 2;
    }

    if (length)
        sum += (uint16_t)bytes[0] << 8;

    while (sum >> 16)
        sum = (sum & 0xFFFF) + (sum >> 16);

    return (uint16_t)~sum;
}

void IPv4_Initialize() {
    next_identification = 1;
}

void IPv4_Receive(const uint8_t* packet, uint32_t length) {
    if (!packet || length < IPV4_HEADER_MIN_SIZE)
        return;

    uint8_t version = packet[0] >> 4;
    uint8_t ihl = (packet[0] & 0x0F) * 4;

    if (version != IPV4_VERSION ||
        ihl < IPV4_HEADER_MIN_SIZE ||
        ihl > length)
        return;

    uint16_t total_length = ReadBE16(packet + 2);

    if (total_length < ihl || total_length > length)
        return;

    if (IPv4_Checksum(packet, ihl) != 0)
        return;

    if (!IsLocalIP(packet + 16))
        return;

    uint8_t protocol = packet[9];

    const uint8_t* payload = packet + ihl;
    uint16_t payload_length = total_length - ihl;

    switch (protocol) {
        case IPV4_PROTOCOL_ICMP:
            ICMP_Receive(payload, payload_length, packet + 12);
            break;

        case IPV4_PROTOCOL_UDP:
            UDP_Receive(payload, payload_length, packet + 12, packet + 16);
            break;

        case IPV4_PROTOCOL_TCP:
            TCP_Receive(payload, payload_length, packet + 12, packet + 16);
            break;

        default:
            break;
    }
}

int IPv4_Send(const uint8_t destination[4], uint8_t protocol, const uint8_t* payload, uint16_t payload_length) {
    if (!destination || (!payload && payload_length))
        return 0;

    if (payload_length > 1480)
        return 0;

    uint8_t packet[1500] = {0};

    packet[0] = 0x45; // IPv4, 20-byte header
    packet[1] = 0;

    WriteBE16(packet + 2, 20 + payload_length);
    WriteBE16(packet + 4, next_identification++);

    WriteBE16(packet + 6, 0x4000); // Don't Fragment

    packet[8] = 64; // TTL
    packet[9] = protocol;

    NetworkConfig* config = NetworkConfig_Get();
    uint8_t* local_ip = config->ip_address;
    
    memcpy(packet + 12, local_ip, 4);
    memcpy(packet + 16, destination, 4);

    WriteBE16(packet + 10, 0);
    WriteBE16(packet + 10, IPv4_Checksum(packet, 20));

    if (payload_length)
        memcpy(packet + 20, payload, payload_length);

    // Determine whether destination is on our subnet
    uint8_t next_hop[4];

    uint8_t* subnet_mask = config->subnet_mask;
    uint8_t* gateway_ip = config->gateway;

    for (int i = 0; i < 4; i++) {
        if ((destination[i] & subnet_mask[i]) !=
            (local_ip[i] & subnet_mask[i])) {
            memcpy(next_hop, gateway_ip, 4);
            goto resolve;
        }
    }

    memcpy(next_hop, destination, 4);

resolve:

    uint8_t destination_mac[6];

    if (!ARP_Lookup(next_hop, destination_mac)) {
        if (!ARP_QueueIPv4Packet(next_hop, packet, (uint16_t)(20 + payload_length))) {
            return 0;
        }

        ARP_SendRequest(next_hop);
        return 1;
    }

    Ethernet_Send(destination_mac, 0x0800, packet, 20 + payload_length);

    return 1;
}

int ParseIPv4(const char* str, uint8_t ip[4]) {
    unsigned int a, b, c, d;
    char extra;

    if (sscanf(str, "%u.%u.%u.%u%c", &a, &b, &c, &d, &extra) != 4)
        return 0;

    if (a > 255 || b > 255 ||
        c > 255 || d > 255)
        return 0;

    ip[0] = a;
    ip[1] = b;
    ip[2] = c;
    ip[3] = d;

    return 1;
}
