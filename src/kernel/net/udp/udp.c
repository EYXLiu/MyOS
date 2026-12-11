
#include "udp.h"

#include <net/ipv4/ipv4.h>
#include <net/config.h>

#include <string.h>
#include <memory.h>

#define UDP_MAX_PACKET_SIZE 1480

typedef struct {
    uint16_t port;
    UDP_ReceiveCallback callback;
} UDP_PortEntry;

static UDP_PortEntry g_UdpPorts[UDP_MAX_PORTS];

static uint16_t UDP_Read16(const uint8_t *p) {
    return ((uint16_t)p[0] << 8) | p[1];
}

static void UDP_Write16(uint8_t *p, uint16_t value) {
    p[0] = (uint8_t)(value >> 8);
    p[1] = (uint8_t)value;
}

// Add bytes to a one's-complement checksum sum
static uint32_t UDP_AddBytes(uint32_t sum, const uint8_t *data, uint32_t length) {
    while (length >= 2) {
        sum += ((uint16_t)data[0] << 8) | data[1];
        data += 2;
        length -= 2;
    }

    if (length)
        sum += (uint16_t)data[0] << 8;

    return sum;
}

static uint16_t UDP_Checksum(const uint8_t source_ip[4], const uint8_t destination_ip[4], const uint8_t *packet, uint16_t length) {
    uint32_t sum = 0;

    sum = UDP_AddBytes(sum, source_ip, 4);
    sum = UDP_AddBytes(sum, destination_ip, 4);

    // Zero byte followed by protocol number 17
    sum += UDP_PROTOCOL;

    // UDP length
    sum += length;

    // UDP header and payload
    sum = UDP_AddBytes(sum, packet, length);

    while (sum >> 16)
        sum = (sum & 0xFFFF) + (sum >> 16);

    return (uint16_t)~sum;
}

void UDP_Initialize() {
    memset(g_UdpPorts, 0, sizeof(g_UdpPorts));
}

int UDP_Bind(uint16_t port, UDP_ReceiveCallback callback) {
    if (port == 0 || callback == 0)
        return 0;

    for (int i = 0; i < UDP_MAX_PORTS; i++) {
        if (g_UdpPorts[i].port == port) {
            g_UdpPorts[i].callback = callback;
            return 1;
        }
    }

    for (int i = 0; i < UDP_MAX_PORTS; i++) {
        if (g_UdpPorts[i].port == 0) {
            g_UdpPorts[i].port = port;
            g_UdpPorts[i].callback = callback;
            return 1;
        }
    }

    return 0;
}

int UDP_Send(const uint8_t destination_ip[4], uint16_t source_port, uint16_t destination_port, const uint8_t *data, uint16_t length) {
    if (!destination_ip || (!data && length != 0))
        return 0;

    // IPv4's normal maximum packet size is 1500 bytes
    // 20-byte IPv4 header + 8-byte UDP header + data
    if (length > UDP_MAX_PACKET_SIZE - UDP_HEADER_SIZE)
        return 0;

    uint8_t packet[UDP_MAX_PACKET_SIZE];

    uint16_t udp_length = UDP_HEADER_SIZE + length;

    // UDP header
    UDP_Write16(packet + 0, source_port);
    UDP_Write16(packet + 2, destination_port);
    UDP_Write16(packet + 4, udp_length);
    UDP_Write16(packet + 6, 0);

    if (length)
        memcpy(packet + UDP_HEADER_SIZE, data, length);

    NetworkConfig* config = NetworkConfig_Get();
    uint8_t* source_ip = config->ip_address;

    uint16_t checksum = UDP_Checksum(source_ip, destination_ip, packet, udp_length);

    if (checksum == 0)
        checksum = 0xFFFF;

    UDP_Write16(packet + 6, checksum);

    return IPv4_Send(destination_ip, UDP_PROTOCOL, packet, udp_length);
}

void UDP_Receive(const uint8_t *packet, uint32_t length, const uint8_t source_ip[4], const uint8_t destination_ip[4]) {
    if (!packet || !source_ip || !destination_ip)
        return;

    if (length < UDP_HEADER_SIZE)
        return;

    uint16_t source_port = UDP_Read16(packet + 0);
    uint16_t destination_port = UDP_Read16(packet + 2);
    uint16_t udp_length = UDP_Read16(packet + 4);
    uint16_t checksum = UDP_Read16(packet + 6);

    if (udp_length < UDP_HEADER_SIZE || udp_length > length)
        return;

    if (checksum != 0) {
        if (UDP_Checksum(source_ip, destination_ip, packet, udp_length) != 0) {
            return;
        }
    }

    const uint8_t *payload = packet + UDP_HEADER_SIZE;
    uint16_t payload_length = udp_length - UDP_HEADER_SIZE;

    // application registered
    for (int i = 0; i < UDP_MAX_PORTS; i++) {
        if (g_UdpPorts[i].port == destination_port && g_UdpPorts[i].callback) {

            g_UdpPorts[i].callback(payload, payload_length, source_ip, source_port);

            return;
        }
    }
    // no application listening
}
