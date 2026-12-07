#include "rtl8139.h"
#include <arch/i686/pci.h>
#include <arch/i686/io.h>
#include <debug.h>
#include <mem/block_allocator.h>
#include <memory.h>
#include <arch/i686/irq.h>
#include <arch/i686/pmm.h>
#include <arch/i686/page.h>

#define RTL8139_MAC 0x00
#define RTL8139_MAR 0x08
#define RTL8139_REG_RXBUF 0x30
#define RTL8139_RX_RD_PTR 0x38
#define RTL8139_RX_CMD 0x37
#define RTL8139_TX_STATUS0 0x10
#define RTL8139_TX_ADDR0 0x20
#define RTL8139_CMD 0x37
#define RTL8139_IMR 0x3C
#define RTL8139_ISR 0x3E
#define RTL8139_RCR 0x44
#define RTL8139_TCR 0x40
#define RTL8139_CONFIG1 0x52

#define ROK 0x01
#define TOK 0x04

#define RTL8139_RX_SIZE (8192 + 16 + 16)
#define RTL8139_RX_PAGES 3
#define RTL8139_RX_BUFFER_SIZE 8192

#define RTL8139_RX_VIRT 0xD0000000

#define RTL8139_TX_BUFFER_SIZE 1536
#define RTL8139_TX_SLOTS 4

#define RTL8139_TX_VIRT 0xD0003000

#define RTL8139_TSD_TOK  0x00008000
#define RTL8139_TSD_TUN  0x00004000
#define RTL8139_TSD_ERR  0x7F000000

#define RTL8139_INT_ROK 0x0001  // Receive OK
#define RTL8139_INT_TOK 0x0004  // Transmit OK

static int tx_inflight = 0;

PCIDevice g_Rtl8139;
uint8_t* rx_buffer;
uint32_t rx_buffer_phys;
uint8_t* tx_buffer;
uint32_t tx_buffer_phys;
static uint32_t rx_offset = 0;
uint8_t mac[6];

void RTL8139_IRQHandler(Registers* regs)
{
    uint16_t status =
        i686_inw(g_Rtl8139.base + RTL8139_ISR);

    if (status == 0)
        return;

    // Acknowledge interrupt sources
    i686_outw(g_Rtl8139.base + RTL8139_ISR, status);

    if (status & RTL8139_INT_ROK) {
        log_debug("RTL8139", "Packet received!");
        RTL8139_Poll();
    }

    if (status & RTL8139_INT_TOK) {
        log_debug("RTL8139", "Packet transmitted!");
    }
}

void RTL8139_PowerOn() {
    i686_outb(g_Rtl8139.base + RTL8139_CONFIG1, 0x0);
}

void RTL8139_InitRX() {
    i686_outl(g_Rtl8139.base + RTL8139_REG_RXBUF, rx_buffer_phys);

    // Tell the NIC that the receive ring is initially empty
    i686_outw(g_Rtl8139.base + RTL8139_RX_RD_PTR, 0xFFF0);

    rx_offset = 0;
}

void RTL8139_InitTX(void)
{
    i686_outl(g_Rtl8139.base + RTL8139_TX_ADDR0, tx_buffer_phys);
}

void RTL8139_SetImrIsr() {
    i686_outw(g_Rtl8139.base + RTL8139_IMR, 0);
    i686_outw(g_Rtl8139.base + RTL8139_ISR, 0xFFFF);
}

void RTL8139_ConfigRCR() {
    uint32_t rcr = 0x8E;
    i686_outl(g_Rtl8139.base + RTL8139_RCR, rcr);
}

void RTL8139_InitRXTX() {
    i686_outb(g_Rtl8139.base + RTL8139_RX_CMD, 0x0C);
}

void RTL8139_ReadMac() {
    for (int i = 0; i < 6; i++) {
        mac[i] = i686_inb(g_Rtl8139.base + RTL8139_MAC + i);
    }
}

void RTL8139_AllocateRXBuffer() {
    rx_buffer_phys = i686_PMM_AllocPages(RTL8139_RX_PAGES);

    if (rx_buffer_phys == 0xFFFFFFFF) {
        log_err("RTL8139", "RX allocation failed");
        rx_buffer = NULL;
        return;
    }

    for (int i = 0; i < RTL8139_RX_PAGES; i++) {
        i686_Page_Map(
            RTL8139_RX_VIRT + i * PAGE_SIZE,
            rx_buffer_phys + i * PAGE_SIZE,
            PAGE_PRESENT | PAGE_RW
        );
    }

    rx_buffer = (uint8_t*)RTL8139_RX_VIRT;

    memset(rx_buffer, 0, RTL8139_RX_SIZE);

    rx_offset = 0;

    log_debug("RTL8139",
        "RX buffer allocated: phys=0x%x virt=0x%x",
        rx_buffer_phys,
        (uintptr_t)rx_buffer
    );
}

void RTL8139_AllocateTXBuffer()
{
    tx_buffer_phys = i686_PMM_AllocPages(1);

    if (tx_buffer_phys == 0xFFFFFFFF)
    {
        log_err("RTL8139", "TX allocation failed");
        tx_buffer = NULL;
        return;
    }

    i686_Page_Map(
        RTL8139_TX_VIRT,
        tx_buffer_phys,
        PAGE_PRESENT | PAGE_RW
    );

    tx_buffer = (uint8_t *)RTL8139_TX_VIRT;

    memset(tx_buffer, 0, PAGE_SIZE);

    log_debug("RTL8139", "TX buffer allocated: phys=0x%x virt=0x%x", tx_buffer_phys, (uintptr_t)tx_buffer);
}

void RTL8139_EnableInterrupts() {
    // Clear pending interrupts
    i686_outw(g_Rtl8139.base + RTL8139_ISR, 0xFFFF);

    // Enable Receive OK and Transmit OK
    i686_outw(
        g_Rtl8139.base + RTL8139_IMR,
        RTL8139_INT_ROK | RTL8139_INT_TOK
    );
}

void RTL8139_Initialize() {
    g_Rtl8139 = i686_PCI_Initialize(0x10EC);

    if (g_Rtl8139.vendor_id == 0xFFFF) {
        log_err("RTL8139", "unable to find rtl8139");
        return;
    }

    if (g_Rtl8139.bar_type != 1) {
        log_err("RTL8139", "expected I/O BAR");
        return;
    }

    log_debug("RTL8139", "I/O base: 0x%x", g_Rtl8139.base);

    RTL8139_PowerOn();
    RTL8139_Reset();

    RTL8139_AllocateRXBuffer();
    if (!rx_buffer)
        return;

    RTL8139_AllocateTXBuffer();
    if (!tx_buffer)
        return;

    RTL8139_ReadMac();
    
    RTL8139_InitRX();
    RTL8139_ConfigRCR();
    RTL8139_SetImrIsr();

    RTL8139_InitTX();
    RTL8139_InitRXTX();

    uint32_t irq_info = i686_PCI_Read(
        g_Rtl8139.bus,
        g_Rtl8139.device,
        g_Rtl8139.func,
        0x3C
    );

    uint8_t irq_line = irq_info & 0xFF;

    if (irq_line < 16) {
        log_debug("RTL8139", "Using IRQ %u", irq_line);
        i686_IRQ_RegisterHandler(irq_line, RTL8139_IRQHandler);
        RTL8139_EnableInterrupts();
    } else {
        log_err("RTL8139", "Invalid IRQ line: %u", irq_line);
        return;
    }

    log_debug("RTL8139",
        "MAC: %x:%x:%x:%x:%x:%x",
        mac[0], mac[1], mac[2],
        mac[3], mac[4], mac[5]
    );
}

void RTL8139_Reset() {
    i686_outb(g_Rtl8139.base + RTL8139_CMD, 0x10);

    uint32_t timeout = 1000000;
    while ((i686_inb(g_Rtl8139.base + RTL8139_CMD) & 0x10) &&
           timeout--);

    if (timeout == 0)
        log_err("RTL8139", "Reset timed out");
}

static uint8_t RTL8139_ReadRXByte(uint32_t offset)
{
    return rx_buffer[offset % RTL8139_RX_BUFFER_SIZE];
}

static uint16_t RTL8139_ReadRXWord(uint32_t offset)
{
    uint16_t lo = RTL8139_ReadRXByte(offset);
    uint16_t hi = RTL8139_ReadRXByte(offset + 1);

    return lo | (hi << 8);
}

void RTL8139_Poll()
{
    for (int i = 0; i < 32; i++)
    {
        // Check whether the receive buffer is empty
        if (i686_inb(g_Rtl8139.base + RTL8139_CMD) & 0x01)
            break;

        uint16_t status = RTL8139_ReadRXWord(rx_offset);
        uint16_t length = RTL8139_ReadRXWord(rx_offset + 2);

        if (length < 4 || length > 1536) {
            log_err("RTL8139", "Invalid RX packet length: %u", length);
            break;
        }

        if (status & ROK) {
            uint16_t frame_length = length - 4;

            if (frame_length >= 14) {
                uint16_t ethertype =
                    (RTL8139_ReadRXByte(rx_offset + 16) << 8) |
                     RTL8139_ReadRXByte(rx_offset + 17);

                log_debug("RTL8139",
                    "Received Ethernet frame: length=%u ethertype=0x%x",
                    frame_length,
                    ethertype
                );

                // ARP packet
                if (ethertype == 0x0806 && frame_length >= 42) {
                    uint32_t arp = rx_offset + 18;

                    uint16_t opcode =
                        (RTL8139_ReadRXByte(arp + 6) << 8) |
                         RTL8139_ReadRXByte(arp + 7);

                    uint8_t sender_ip[4];

                    for (int j = 0; j < 4; j++)
                        sender_ip[j] =
                            RTL8139_ReadRXByte(arp + 14 + j);

                    if (opcode == 2) {
                        log_debug(
                            "RTL8139",
                            "ARP reply from %u.%u.%u.%u",
                            sender_ip[0],
                            sender_ip[1],
                            sender_ip[2],
                            sender_ip[3]
                        );
                    }
                    else if (opcode == 1) {
                        log_debug("RTL8139", "Received ARP request");
                    }
                }
            }
        } else {
            log_err("RTL8139", "RX error: status=0x%x", status);
        }

        // Advance to the next packet
        rx_offset = (rx_offset + 4 + length + 3) & ~3;
        rx_offset %= RTL8139_RX_BUFFER_SIZE;

        // Tell the NIC we've consumed this packet
        i686_outw(
            g_Rtl8139.base + RTL8139_RX_RD_PTR,
            (uint16_t)(rx_offset - 16)
        );
    }
}

void RTL8139_SendPacket(const uint8_t *data, uint16_t length)
{
    if (!data || !tx_buffer || length == 0 || length > 1536)
        return;

    // Wait for the previous transmission to finish
    if (tx_inflight)
    {
        uint32_t status = 0;
        uint32_t timeout = 1000000;

        while (timeout--)
        {
            status = i686_inl(
                g_Rtl8139.base + RTL8139_TX_STATUS0
            );

            if (status & (RTL8139_TSD_TOK |
                          RTL8139_TSD_TUN |
                          RTL8139_TSD_ERR))
                break;
        }

        if (timeout == 0)
        {
            log_err("RTL8139", "TX timeout");
            return;
        }

        if (!(status & RTL8139_TSD_TOK))
        {
            log_err("RTL8139", "TX failed: status=0x%x", status);
            tx_inflight = 0;
            return;
        }

        tx_inflight = 0;
    }

    memcpy(tx_buffer, data, length);

    uint16_t tx_length = length < 60 ? 60 : length;

    if (tx_length > length)
        memset(tx_buffer + length, 0, tx_length - length);

    // Start transmission using descriptor 0
    i686_outl(
        g_Rtl8139.base + RTL8139_TX_STATUS0,
        tx_length
    );

    tx_inflight = 1;
}

static void WriteBE16(uint8_t *p, uint16_t value)
{
    p[0] = (value >> 8) & 0xFF;
    p[1] = value & 0xFF;
}

void RTL8139_SendARPRequest() {
    uint8_t packet[60] = {0};

    // Ethernet header
    for (int i = 0; i < 6; i++)
        packet[i] = 0xFF; // Broadcast destination

    memcpy(&packet[6], mac, 6);

    WriteBE16(&packet[12], 0x0806); // EtherType: ARP

    // ARP header
    WriteBE16(&packet[14], 1);      // Hardware type: Ethernet
    WriteBE16(&packet[16], 0x0800); // Protocol type: IPv4

    packet[18] = 6; // Hardware address length
    packet[19] = 4; // Protocol address length

    WriteBE16(&packet[20], 1); // Operation: request

    // Sender MAC
    memcpy(&packet[22], mac, 6);

    // Sender IP: 10.0.2.15
    packet[28] = 10;
    packet[29] = 0;
    packet[30] = 2;
    packet[31] = 15;

    // Target MAC is already zero

    // Target IP: 10.0.2.2
    packet[38] = 10;
    packet[39] = 0;
    packet[40] = 2;
    packet[41] = 2;

    RTL8139_SendPacket(packet, sizeof(packet));

    log_debug("RTL8139", "Sent ARP request");
}
