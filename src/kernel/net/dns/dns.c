
#include "dns.h"

#include <net/udp/udp.h>
#include <net/config.h>

#include <string.h>
#include <memory.h>
#include <debug.h>

#define DNS_TYPE_A       1
#define DNS_CLASS_IN     1

static uint16_t dns_next_id = 1;

static uint16_t dns_query_id;
static int dns_pending = 0;

static char dns_hostname[256];

static DNS_ResolveCallback dns_callback = NULL;

static uint16_t DNS_Read16(const uint8_t* p) {
    return ((uint16_t)p[0] << 8) | p[1];
}

static uint32_t DNS_Read32(const uint8_t* p) {
    return ((uint32_t)p[0] << 24) |
           ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) |
           p[3];
}

static void DNS_Write16(uint8_t* p, uint16_t value) {
    p[0] = (uint8_t)(value >> 8);
    p[1] = (uint8_t)value;
}

// encode as DNS labels
static int DNS_EncodeName(const char* hostname, uint8_t* output, uint16_t* output_length) {
    if (!hostname || !output || !output_length)
        return 0;

    uint16_t pos = 0;
    uint16_t label_length = 0;

    const char* label = hostname;

    while (*hostname) {
        if (*hostname == '.') {
            if (label_length == 0 || label_length > 63)
                return 0;

            output[pos++] = (uint8_t)label_length;

            memcpy(output + pos, label, label_length);
            pos += label_length;

            label = hostname + 1;
            label_length = 0;
        } else {
            label_length++;

            if (label_length > 63)
                return 0;
        }

        hostname++;

        if (pos >= DNS_MAX_PACKET_SIZE - 64)
            return 0;
    }

    // Handle the final label
    if (label_length > 0) {
        output[pos++] = (uint8_t)label_length;

        memcpy(output + pos, label, label_length);
        pos += label_length;
    } else if (pos == 0) {
        return 0;
    }

    // Root label
    output[pos++] = 0;

    if (pos > 255)
        return 0;

    *output_length = pos;

    return 1;
}

// Skip a DNS name, including compressed names
// Updates offset to the byte after the original encoded name
static int DNS_SkipName(const uint8_t* packet, uint16_t length, uint16_t* offset) {
    uint16_t pos = *offset;
    int jumped = 0;

    for (int steps = 0; steps < 128; steps++) {
        if (pos >= length)
            return 0;

        uint8_t label_length = packet[pos];

        // Compression pointer
        if ((label_length & 0xC0) == 0xC0) {
            if (pos + 1 >= length)
                return 0;

            uint16_t pointer =
                ((label_length & 0x3F) << 8) |
                packet[pos + 1];

            if (pointer >= length)
                return 0;

            if (!jumped)
                *offset = pos + 2;

            jumped = 1;
            pos = pointer;
            continue;
        }

        // reserved label encoding
        if (label_length & 0xC0)
            return 0;

        pos++;

        if (label_length == 0) {
            if (!jumped)
                *offset = pos;

            return 1;
        }

        if (pos + label_length > length)
            return 0;

        pos += label_length;

        if (!jumped)
            *offset = pos;
    }

    return 0;
}

static void DNS_UDPReceive(const uint8_t* packet, uint16_t length, const uint8_t source_ip[4], uint16_t source_port) {
    if (!dns_pending)
        return;

    if (!packet || !source_ip || length < 12)
        return;

    if (source_port != DNS_PORT)
        return;

    NetworkConfig* config = NetworkConfig_Get();

    const uint8_t* dns_server = config->dns_server;

    // ignore responses from other servers
    if (memcmp(source_ip, dns_server, 4) != 0)
        return;

    uint16_t id = DNS_Read16(packet + 0);
    uint16_t flags = DNS_Read16(packet + 2);

    uint16_t question_count = DNS_Read16(packet + 4);
    uint16_t answer_count = DNS_Read16(packet + 6);

    if (id != dns_query_id)
        return;

    // QR must indicate a response
    if (!(flags & 0x8000))
        return;

    // only standard DNS responses
    if ((flags & 0x7800) != 0)
        return;

    // check response code
    if ((flags & 0x000F) != 0) {
        log_debug("DNS", "DNS server returned an error");

        dns_pending = 0;

        if (dns_callback)
            dns_callback(dns_hostname, NULL, 0);

        return;
    }

    if (question_count == 0)
        return;

    uint16_t offset = 12;

    for (uint16_t i = 0; i < question_count; i++) {
        if (!DNS_SkipName(packet, length, &offset))
            return;

        if (offset + 4 > length)
            return;

        offset += 4;
    }

    // search answer records for an IPv4 A record
    for (uint16_t i = 0; i < answer_count; i++) {
        if (!DNS_SkipName(packet, length, &offset))
            return;

        if (offset + 10 > length)
            return;

        uint16_t type = DNS_Read16(packet + offset);
        uint16_t class_type = DNS_Read16(packet + offset + 2);

        uint32_t ttl = DNS_Read32(packet + offset + 4);
        (void)ttl;

        uint16_t data_length = DNS_Read16(packet + offset + 8);

        offset += 10;

        if (offset + data_length > length)
            return;

        if (type == DNS_TYPE_A &&
            class_type == DNS_CLASS_IN &&
            data_length == 4) {

            uint8_t resolved_ip[4];

            memcpy(resolved_ip, packet + offset, 4);

            log_debug("DNS", "Address resolved!");

            dns_pending = 0;

            if (dns_callback)
                dns_callback(dns_hostname, resolved_ip, 1);

            return;
        }

        offset += data_length;
    }

    log_debug("DNS", "No IPv4 A record found");

    dns_pending = 0;

    if (dns_callback)
        dns_callback(dns_hostname, NULL, 0);
}

void DNS_Initialize() {
    dns_pending = 0;
    dns_next_id = 1;
    dns_callback = NULL;

    memset(dns_hostname, 0, sizeof(dns_hostname));

    if (!UDP_Bind(DNS_LOCAL_PORT, DNS_UDPReceive))
        log_debug("DNS", "Failed to bind UDP port");
}

void DNS_SetCallback(DNS_ResolveCallback callback) {
    dns_callback = callback;
}

int DNS_Query(const char* hostname) {
    if (!hostname || dns_pending)
        return 0;

    uint16_t hostname_length = strlen(hostname);

    if (hostname_length == 0 || hostname_length > 253)
        return 0;

    uint8_t packet[DNS_MAX_PACKET_SIZE];

    memset(packet, 0, sizeof(packet));

    // DNS header
    dns_query_id = dns_next_id++;

    if (dns_next_id == 0)
        dns_next_id = 1;

    DNS_Write16(packet + 0, dns_query_id);
    DNS_Write16(packet + 2, 0x0100); // Recursion desired
    DNS_Write16(packet + 4, 1);      // One question

    uint16_t name_length = 0;

    if (!DNS_EncodeName(hostname, packet + 12, &name_length)) {
        return 0;
    }

    uint16_t offset = 12 + name_length;

    // QTYPE = A
    DNS_Write16(packet + offset, DNS_TYPE_A);
    offset += 2;

    // QCLASS = IN
    DNS_Write16(packet + offset, DNS_CLASS_IN);
    offset += 2;

    if (offset > DNS_MAX_PACKET_SIZE)
        return 0;

    memcpy(dns_hostname, hostname, hostname_length + 1);

    dns_pending = 1;

    NetworkConfig* config = NetworkConfig_Get();
    const uint8_t* dns_server = config->dns_server;

    log_debug("DNS", "Sending DNS query");

    if (!UDP_Send(
        dns_server,
        DNS_LOCAL_PORT,
        DNS_PORT,
        packet,
        offset
    )) {
        dns_pending = 0;
        return 0;
    }

    return 1;
}
