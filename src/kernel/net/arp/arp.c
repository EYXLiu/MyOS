
#include "arp.h"

#include <drivers/rtl8139/rtl8139.h>
#include <net/ethernet/ethernet.h>
#include <net/config.h>
#include <net/arp/arp_queue.h>

#include <string.h>
#include <stdint.h>
#include <memory.h>
#include <debug.h>

#define ARP_PENDING_REQUEST_COUNT 8

typedef struct {
    uint8_t valid;
    uint8_t ip[4];
} ARPPendingRequest;

static ARPPendingRequest pending_requests[ARP_PENDING_REQUEST_COUNT];
static ARPEntry arp_cache[ARP_CACHE_SIZE];

static uint8_t ReadBE8(const uint8_t* p) {
    return p[0];
}

static uint16_t ReadBE16(const uint8_t* p) {
    return ((uint16_t)p[0] << 8) | p[1];
}

static void WriteBE16(uint8_t* p, uint16_t value) {
    p[0] = (uint8_t)(value >> 8);
    p[1] = (uint8_t)value;
}

static int IP_Equals(const uint8_t* a, const uint8_t* b) {
    return memcmp(a, b, 4) == 0;
}

static int ARP_IsRequestPending(const uint8_t ip[4]) {
    for (int i = 0; i < ARP_PENDING_REQUEST_COUNT; i++) {
        if (pending_requests[i].valid &&
            IP_Equals(pending_requests[i].ip, ip)) {
            return 1;
        }
    }

    return 0;
}

static void ARP_MarkRequestPending(const uint8_t ip[4]) {
    for (int i = 0; i < ARP_PENDING_REQUEST_COUNT; i++) {
        if (!pending_requests[i].valid) {
            memcpy(pending_requests[i].ip, ip, 4);
            pending_requests[i].valid = 1;
            return;
        }
    }
}

static void ARP_ClearRequestPending(const uint8_t ip[4]) {
    for (int i = 0; i < ARP_PENDING_REQUEST_COUNT; i++) {
        if (pending_requests[i].valid &&
            IP_Equals(pending_requests[i].ip, ip)) {
            pending_requests[i].valid = 0;
        }
    }
}

void ARP_Initialize(void) {
    memset(pending_requests, 0, sizeof(pending_requests));
    memset(arp_cache, 0, sizeof(arp_cache));
    ARP_QueueInitialize();
}

void ARP_AddEntry(const uint8_t ip[4], const uint8_t mac[6]) {
    int slot = -1;

    for (int i = 0; i < ARP_CACHE_SIZE; i++) {
        if (arp_cache[i].valid && IP_Equals(arp_cache[i].ip, ip)) {
            slot = i;
            break;
        }

        if (!arp_cache[i].valid && slot == -1)
            slot = i;
    }

    if (slot == -1)
        slot = 0; // Simple replacement policy for now

    memcpy(arp_cache[slot].ip, ip, 4);
    memcpy(arp_cache[slot].mac, mac, 6);
    arp_cache[slot].valid = 1;

    ARP_ClearRequestPending(ip);
    ARP_FlushPending(ip, mac);
}

int ARP_Lookup(const uint8_t ip[4], uint8_t mac_out[6]) {
    for (int i = 0; i < ARP_CACHE_SIZE; i++) {
        if (arp_cache[i].valid && IP_Equals(arp_cache[i].ip, ip)) {
            memcpy(mac_out, arp_cache[i].mac, 6);
            return 1;
        }
    }

    return 0;
}

void ARP_SendRequest(const uint8_t target_ip[4]) {
    if (ARP_IsRequestPending(target_ip))
        return;
    ARP_MarkRequestPending(target_ip);
    
    uint8_t packet[ARP_PACKET_SIZE] = {0};
    uint8_t ethernet_broadcast[6];

    memset(ethernet_broadcast, 0xFF, 6);

    // Hardware type: Ethernet
    WriteBE16(packet + 0, ARP_HTYPE_ETHERNET);

    // Protocol type: IPv4
    WriteBE16(packet + 2, ARP_PTYPE_IPV4);

    packet[4] = 6;
    packet[5] = 4;

    // Opcode: request
    WriteBE16(packet + 6, ARP_OPCODE_REQUEST);

    // Sender MAC
    RTL8139_GetMAC(packet + 8);


    NetworkConfig* config = NetworkConfig_Get();
    uint8_t* local_ip = config->ip_address;

    // Sender IP
    memcpy(packet + 14, local_ip, 4);

    // Target MAC remains zero
    // Target IP
    memcpy(packet + 24, target_ip, 4);

    Ethernet_Send(ethernet_broadcast, 0x0806, packet, sizeof(packet));
}

void ARP_Receive(const uint8_t* packet, uint32_t length) {
    if (!packet || length < ARP_PACKET_SIZE)
        return;

    uint16_t hardware_type = ReadBE16(packet + 0);
    uint16_t protocol_type = ReadBE16(packet + 2);
    uint16_t opcode = ReadBE16(packet + 6);

    uint8_t hardware_size = ReadBE8(packet + 4);
    uint8_t protocol_size = ReadBE8(packet + 5);

    if (hardware_type != ARP_HTYPE_ETHERNET ||
        protocol_type != ARP_PTYPE_IPV4 ||
        hardware_size != 6 ||
        protocol_size != 4) {
        return;
    }

    const uint8_t* sender_mac = packet + 8;
    const uint8_t* sender_ip = packet + 14;
    const uint8_t* target_ip = packet + 24;

    // Learn the sender's address
    ARP_AddEntry(sender_ip, sender_mac);

    if (opcode == ARP_OPCODE_REPLY) 
        return;

    if (opcode != ARP_OPCODE_REQUEST)
        return;

    NetworkConfig* config = NetworkConfig_Get();
    uint8_t* local_ip = config->ip_address;

    // Is the request asking for our IP?
    if (!IP_Equals(target_ip, local_ip))
        return;

    log_debug("ARP", "Received request for our IP");

    // Construct an ARP reply
    uint8_t reply[ARP_PACKET_SIZE] = {0};

    WriteBE16(reply + 0, ARP_HTYPE_ETHERNET);
    WriteBE16(reply + 2, ARP_PTYPE_IPV4);

    reply[4] = 6;
    reply[5] = 4;

    WriteBE16(reply + 6, ARP_OPCODE_REPLY);

    RTL8139_GetMAC(reply + 8);
    memcpy(reply + 14, local_ip, 4);

    memcpy(reply + 18, sender_mac, 6);
    memcpy(reply + 24, sender_ip, 4);

    Ethernet_Send(sender_mac, 0x0806, reply, sizeof(reply));
}
