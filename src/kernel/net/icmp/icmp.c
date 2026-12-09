
#include "icmp.h"

#include <net/ipv4/ipv4.h>
#include <string.h>
#include <debug.h>
#include <memory.h>

#define ICMP_HEADER_SIZE 8
#define ICMP_MAX_SIZE 1500

static uint16_t ReadBE16(const uint8_t *p) {
    return ((uint16_t)p[0] << 8) | p[1];
}

static void WriteBE16(uint8_t *p, uint16_t value) {
    p[0] = (value >> 8) & 0xFF;
    p[1] = value & 0xFF;
}

void ICMP_Initialize(void) {
    log_debug("ICMP", "Initialized");
}

void ICMP_Receive(const uint8_t *packet, uint32_t length, const uint8_t source_ip[4]) {
    if (!packet || !source_ip || length < ICMP_HEADER_SIZE)
        return;

    // Validate ICMP checksum
    if (IPv4_Checksum(packet, length) != 0) {
        log_err("ICMP", "Invalid checksum");
        return;
    }

    uint8_t type = packet[0];
    uint8_t code = packet[1];

    if (code != 0)
        return;

    uint16_t identifier = ReadBE16(packet + 4);
    uint16_t sequence = ReadBE16(packet + 6);

    if (type == ICMP_ECHO_REQUEST) {
        log_debug("ICMP", "Echo request received");

        uint8_t reply[ICMP_MAX_SIZE];

        if (length > sizeof(reply))
            return;

        memcpy(reply, packet, length);

        // Change Echo Request to Echo Reply
        reply[0] = ICMP_ECHO_REPLY;

        // Recalculate checksum
        reply[2] = 0;
        reply[3] = 0;

        uint16_t checksum = IPv4_Checksum(reply, length);
        WriteBE16(reply + 2, checksum);

        IPv4_Send(source_ip, IPV4_PROTOCOL_ICMP,
                  reply, (uint16_t)length);

    } else if (type == ICMP_ECHO_REPLY) {
        log_debug("ICMP", "Echo reply! ID=%u Sequence=%u", identifier, sequence);
    }
}

int ICMP_SendEchoRequest(const uint8_t destination[4], uint16_t identifier, uint16_t sequence) {
    uint8_t packet[ICMP_HEADER_SIZE + 4];

    memset(packet, 0, sizeof(packet));

    packet[0] = ICMP_ECHO_REQUEST;
    packet[1] = 0;

    WriteBE16(packet + 4, identifier);
    WriteBE16(packet + 6, sequence);

    // Small test payload: "PING"
    packet[8] = 'P';
    packet[9] = 'I';
    packet[10] = 'N';
    packet[11] = 'G';

    uint16_t checksum = IPv4_Checksum(packet, sizeof(packet));
    WriteBE16(packet + 2, checksum);

    return IPv4_Send(destination, IPV4_PROTOCOL_ICMP, packet, sizeof(packet));
}
