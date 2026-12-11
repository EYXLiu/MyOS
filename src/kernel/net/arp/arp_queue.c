#include "arp_queue.h"

#include <net/ethernet/ethernet.h>
#include <string.h>
#include <memory.h>

typedef struct {
    uint8_t valid;
    uint8_t destination_ip[4];
    uint16_t length;
    uint8_t packet[ARP_PENDING_PACKET_MAX_SIZE];
} ARPPendingPacket;

static ARPPendingPacket pending_packets[ARP_PENDING_PACKET_COUNT];

void ARP_QueueInitialize() {
    memset(pending_packets, 0, sizeof(pending_packets));
}

int ARP_QueueIPv4Packet(const uint8_t destination_ip[4], const uint8_t* packet, uint16_t length) {
    if (!destination_ip || !packet || length == 0 ||
        length > ARP_PENDING_PACKET_MAX_SIZE)
        return 0;

    for (int i = 0; i < ARP_PENDING_PACKET_COUNT; i++) {
        if (!pending_packets[i].valid) {
            memcpy(pending_packets[i].destination_ip,
                   destination_ip, 4);

            memcpy(pending_packets[i].packet, packet, length);

            pending_packets[i].length = length;
            pending_packets[i].valid = 1;

            return 1;
        }
    }

    return 0;
}

void ARP_FlushPending(const uint8_t destination_ip[4], const uint8_t destination_mac[6]) {
    if (!destination_ip || !destination_mac)
        return;

    for (int i = 0; i < ARP_PENDING_PACKET_COUNT; i++) {
        ARPPendingPacket* entry = &pending_packets[i];

        if (!entry->valid)
            continue;

        if (memcmp(entry->destination_ip, destination_ip, 4) != 0)
            continue;

        Ethernet_Send(
            destination_mac,
            0x0800,
            entry->packet,
            entry->length
        );

        entry->valid = 0;
    }
}