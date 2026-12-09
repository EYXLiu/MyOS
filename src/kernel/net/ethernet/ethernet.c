#include "ethernet.h"

#include <stdio.h>
#include <string.h>

#include <net/arp/arp.h>
#include <net/ipv4/ipv4.h>
#include <drivers/rtl8139/rtl8139.h>
#include <debug.h>
#include <memory.h>

static uint16_t ReadBE16(const uint8_t* ptr) {
    return ((uint16_t)ptr[0] << 8) | ptr[1];
}

void Ethernet_Initialize() {
    log_debug("ETH", "Initialized Ethernet");
}

void Ethernet_Receive(const uint8_t* frame, uint32_t length) {
    if (!frame || length < 14)
        return;

    uint16_t ethertype = ((uint16_t)frame[12] << 8) | frame[13];

    const uint8_t* payload = frame + 14;
    uint32_t payload_length = length - 14;

    switch (ethertype) {
        case ETHERTYPE_ARP:
            ARP_Receive(payload, payload_length);
            break;

        case ETHERTYPE_IPV4:
            IPv4_Receive(payload, payload_length);
            break;

        default:
            break;
    }
}

void Ethernet_Send(const uint8_t destination[6], uint16_t ethertype, const uint8_t* payload, uint32_t payload_length) {
    if (!destination || !payload || payload_length > 1500)
        return;

    uint8_t frame[1514] = {0};

    RTL8139_GetMAC(frame + 6);

    memcpy(frame, destination, 6);

    frame[12] = (uint8_t)(ethertype >> 8);
    frame[13] = (uint8_t)ethertype;

    memcpy(frame + 14, payload, payload_length);

    uint32_t frame_length = 14 + payload_length;

    if (frame_length < 60)
        frame_length = 60;

    RTL8139_SendPacket(frame, (uint16_t)frame_length);
}