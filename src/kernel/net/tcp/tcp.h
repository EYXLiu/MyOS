#pragma once

#include <stdint.h>

#define TCP_PROTOCOL 6
#define TCP_HEADER_SIZE 20
#define TCP_MAX_CONNECTIONS 16

#define TCP_FLAG_FIN 0x01
#define TCP_FLAG_SYN 0x02
#define TCP_FLAG_RST 0x04
#define TCP_FLAG_PSH 0x08
#define TCP_FLAG_ACK 0x10
#define TCP_FLAG_URG 0x20

typedef enum {
    TCP_CLOSED,
    TCP_LISTEN,
    TCP_SYN_SENT,
    TCP_SYN_RECEIVED,
    TCP_ESTABLISHED,
    TCP_FIN_WAIT_1,
    TCP_FIN_WAIT_2,
    TCP_CLOSE_WAIT,
    TCP_CLOSING,
    TCP_LAST_ACK,
    TCP_TIME_WAIT
} TCP_State;

typedef struct TCP_Connection TCP_Connection;
typedef void (*TCP_ReceiveCallback)(TCP_Connection* connection, const uint8_t* data, uint16_t length);

struct TCP_Connection {
    uint8_t local_ip[4];
    uint8_t remote_ip[4];

    uint16_t local_port;
    uint16_t remote_port;

    uint32_t sequence_number;
    uint32_t acknowledgment_number;

    TCP_State state;
    TCP_ReceiveCallback receive_callback;
};

typedef struct __attribute__((packed)) {
    uint16_t source_port;
    uint16_t destination_port;

    uint32_t sequence_number;
    uint32_t acknowledgment_number;

    uint8_t data_offset;
    uint8_t flags;

    uint16_t window_size;
    uint16_t checksum;
    uint16_t urgent_pointer;
} TCP_Header;

void TCP_Initialize();
int TCP_Send(const uint8_t destination_ip[4], uint16_t source_port, uint16_t destination_port, uint32_t sequence_number, uint32_t acknowledgment_number, uint8_t flags, const uint8_t* data, uint16_t data_length);
void TCP_Receive(const uint8_t* packet, uint32_t length, const uint8_t source_ip[4], const uint8_t destination_ip[4]);
int TCP_Connect(const uint8_t destination_ip[4], uint16_t destination_port, uint16_t local_port);
int TCP_Close(TCP_Connection* connection);

TCP_Connection* TCP_FindConnection(const uint8_t remote_ip[4], uint16_t local_port, uint16_t remote_port);
TCP_Connection* TCP_FindListener(const uint8_t destination_ip[4], uint16_t destination_port);
int TCP_SendData(TCP_Connection* connection, const uint8_t* data, uint16_t length);

TCP_Connection* TCP_Listen(uint16_t port);
void TCP_SetConnectionCallback(TCP_Connection* connection, TCP_ReceiveCallback callback);
