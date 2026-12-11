#include "tcp.h"

#include <net/ipv4/ipv4.h>
#include <net/config.h>
#include <memory.h>
#include <debug.h>

static TCP_Connection connections[TCP_MAX_CONNECTIONS];

void TCP_SetConnectionCallback(TCP_Connection* connection, TCP_ReceiveCallback callback) {
    if (!connection)
        return;
        
    connection->receive_callback = callback;
}

uint16_t TCP_Checksum(const uint8_t source_ip[4], const uint8_t destination_ip[4], const void* tcp_packet, uint16_t tcp_length) {
    const uint8_t* data = (const uint8_t*)tcp_packet;

    uint32_t sum = 0;

    // Source IP
    sum += (source_ip[0] << 8) | source_ip[1];
    sum += (source_ip[2] << 8) | source_ip[3];

    // Destination IP
    sum += (destination_ip[0] << 8) | destination_ip[1];
    sum += (destination_ip[2] << 8) | destination_ip[3];

    // Protocol + TCP length
    sum += TCP_PROTOCOL;
    sum += tcp_length;

    // TCP packet
    for (uint16_t i = 0; i < tcp_length; i += 2) {
        uint16_t word = (uint16_t)data[i] << 8;

        if (i + 1 < tcp_length)
            word |= data[i + 1];

        sum += word;
    }

    while (sum >> 16)
        sum = (sum & 0xFFFF) + (sum >> 16);

    return (uint16_t)~sum;
}

TCP_Connection* TCP_FindConnection(const uint8_t remote_ip[4], uint16_t local_port, uint16_t remote_port) {
    for (int i = 0; i < TCP_MAX_CONNECTIONS; i++) {
        TCP_Connection* connection = &connections[i];

        if (connection->state != TCP_CLOSED &&
            connection->state != TCP_LISTEN &&
            connection->local_port == local_port &&
            connection->remote_port == remote_port &&
            memcmp(connection->remote_ip, remote_ip, 4) == 0) {
            return connection;
        }
    }

    return NULL;
}

static void TCP_HandleSYN(const uint8_t* source_ip, const uint8_t* destination_ip, uint16_t source_port, uint16_t destination_port, uint32_t sequence_number) {
    TCP_Connection* listener = TCP_FindListener(destination_ip, destination_port);

    if (!listener)
        return;

    // Find an available connection slot
    TCP_Connection* connection = NULL;

    for (int i = 0; i < TCP_MAX_CONNECTIONS; i++) {
        if (connections[i].state == TCP_CLOSED) {
            connection = &connections[i];
            break;
        }
    }

    if (!connection)
        return;

    memset(connection, 0, sizeof(TCP_Connection));

    memcpy(connection->local_ip, destination_ip, 4);
    memcpy(connection->remote_ip, source_ip, 4);

    connection->local_port = destination_port;
    connection->remote_port = source_port;
    connection->receive_callback = listener->receive_callback;

    // Server's initial sequence number
    connection->sequence_number = 2000;

    // Acknowledge client's SYN
    connection->acknowledgment_number = sequence_number + 1;

    connection->state = TCP_SYN_RECEIVED;

    // SYN + ACK
    if (!TCP_Send(
        connection->remote_ip,
        connection->local_port,
        connection->remote_port,
        connection->sequence_number,
        connection->acknowledgment_number,
        TCP_FLAG_SYN | TCP_FLAG_ACK,
        NULL,
        0
    )) {
        connection->state = TCP_CLOSED;
        return;
    }

    connection->sequence_number++;

    log_debug("TCP", "SYN-ACK sent, waiting for ACK");
}

TCP_Connection* TCP_FindListener(const uint8_t destination_ip[4], uint16_t destination_port) {
    for (int i = 0; i < TCP_MAX_CONNECTIONS; i++) {
        TCP_Connection* c = &connections[i];

        if (c->state != TCP_LISTEN)
            continue;

        if (c->local_port != destination_port)
            continue;

        // 0.0.0.0 means listen on every local interface
        if (memcmp(c->local_ip, destination_ip, 4) != 0 &&
            memcmp(c->local_ip, "\0\0\0\0", 4) != 0)
            continue;

        return c;
    }

    return NULL;
}

void TCP_Initialize() {
    memset(connections, 0, sizeof(connections));

    for (int i = 0; i < TCP_MAX_CONNECTIONS; i++)
        connections[i].state = TCP_CLOSED;
}

int TCP_Send(const uint8_t destination_ip[4], uint16_t source_port, uint16_t destination_port, uint32_t sequence_number, uint32_t acknowledgment_number, uint8_t flags, const uint8_t* data, uint16_t data_length) {
    if (!destination_ip)
        return 0;

    if (data_length > 1460)
        return 0;

    if (data_length > 0 && !data)
        return 0;

    uint8_t packet[1480];

    TCP_Header* header = (TCP_Header*)packet;

    memset(packet, 0, sizeof(TCP_Header) + data_length);

    header->source_port = (source_port >> 8) | (source_port << 8);
    header->destination_port = (destination_port >> 8) | (destination_port << 8);

    header->sequence_number = __builtin_bswap32(sequence_number);

    header->acknowledgment_number = __builtin_bswap32(acknowledgment_number);

    header->data_offset = 5 << 4;
    header->flags = flags;

    header->window_size = __builtin_bswap16(4096);
    header->urgent_pointer = 0;

    if (data_length > 0)
        memcpy(packet + sizeof(TCP_Header), data, data_length);

    NetworkConfig* config = NetworkConfig_Get();

    uint8_t* source_ip = config->ip_address;

    uint16_t tcp_length = sizeof(TCP_Header) + data_length;

    header->checksum = 0;

    header->checksum = __builtin_bswap16(TCP_Checksum(source_ip, destination_ip, packet, tcp_length));

    return IPv4_Send(destination_ip, TCP_PROTOCOL, packet, tcp_length);
}


void TCP_Receive(const uint8_t* packet, uint32_t length, const uint8_t source_ip[4], const uint8_t destination_ip[4]) {
    if (!packet || !source_ip || !destination_ip)
        return;

    if (length < sizeof(TCP_Header) || length > 65535)
        return;

    const TCP_Header* header = (const TCP_Header*)packet;

    uint8_t header_length = (header->data_offset >> 4) * 4;

    if (header_length < sizeof(TCP_Header) || header_length > length)
        return;

    // TCP checksum
    if (TCP_Checksum(source_ip, destination_ip, packet, (uint16_t)length) != 0) {
        log_debug("TCP", "Invalid TCP checksum");
        return;
    }

    uint16_t source_port = __builtin_bswap16(header->source_port);
    uint16_t destination_port = __builtin_bswap16(header->destination_port);

    uint32_t sequence_number = __builtin_bswap32(header->sequence_number);
    uint32_t acknowledgment_number = __builtin_bswap32(header->acknowledgment_number);

    uint8_t flags = header->flags;

    uint16_t payload_length = length - header_length;

    // incoming SYN (server-side handshake)
    if ((flags & (TCP_FLAG_SYN | TCP_FLAG_ACK | TCP_FLAG_RST)) == TCP_FLAG_SYN) {

        TCP_Connection* existing = TCP_FindConnection(
            source_ip,
            destination_port,
            source_port
        );

        if (existing && existing->state == TCP_SYN_RECEIVED) {

            TCP_Send(
                existing->remote_ip,
                existing->local_port,
                existing->remote_port,
                existing->sequence_number - 1,
                existing->acknowledgment_number,
                TCP_FLAG_SYN | TCP_FLAG_ACK,
                NULL,
                0
            );

            return;
        }

        TCP_HandleSYN(
            source_ip,
            destination_ip,
            source_port,
            destination_port,
            sequence_number
        );

        return;
    }

    // handle SYN-ACK (client-side handshake)

    if ((flags & (TCP_FLAG_SYN | TCP_FLAG_ACK)) ==
        (TCP_FLAG_SYN | TCP_FLAG_ACK)) {

        for (int i = 0; i < TCP_MAX_CONNECTIONS; i++) {

            TCP_Connection* connection = &connections[i];

            if (connection->state != TCP_SYN_SENT)
                continue;

            if (connection->local_port != destination_port ||
                connection->remote_port != source_port)
                continue;

            if (memcmp(connection->remote_ip, source_ip, 4) != 0 ||
                memcmp(connection->local_ip, destination_ip, 4) != 0)
                continue;

            if (acknowledgment_number != connection->sequence_number)
                continue;

            connection->acknowledgment_number = sequence_number + 1;

            if (!TCP_Send(
                connection->remote_ip,
                connection->local_port,
                connection->remote_port,
                connection->sequence_number,
                connection->acknowledgment_number,
                TCP_FLAG_ACK,
                NULL,
                0
            )) {
                return;
            }

            connection->state = TCP_ESTABLISHED;

            log_debug("TCP", "Outgoing connection established!");

            return;
        }

        return;
    }

    // handle final ACK (server-side handshake)
    if (flags & TCP_FLAG_ACK) {

        for (int i = 0; i < TCP_MAX_CONNECTIONS; i++) {

            TCP_Connection* connection = &connections[i];

            if (connection->state != TCP_SYN_RECEIVED)
                continue;

            if (connection->local_port != destination_port ||
                connection->remote_port != source_port)
                continue;

            if (memcmp(connection->remote_ip, source_ip, 4) != 0 ||
                memcmp(connection->local_ip, destination_ip, 4) != 0)
                continue;

            if (acknowledgment_number != connection->sequence_number)
                continue;

            if (sequence_number != connection->acknowledgment_number)
                continue;

            connection->state = TCP_ESTABLISHED;

            log_debug("TCP", "Incoming connection established!");

            // notify socket here (for future Socket API)
            // do not return, may contain data

            break;
        }
    }

    TCP_Connection* connection = TCP_FindConnection(
        source_ip,
        destination_port,
        source_port
    );

    if (!connection)
        return;

    if (connection->state != TCP_ESTABLISHED &&
        connection->state != TCP_FIN_WAIT_1 &&
        connection->state != TCP_FIN_WAIT_2 &&
        connection->state != TCP_CLOSE_WAIT &&
        connection->state != TCP_CLOSING &&
        connection->state != TCP_LAST_ACK)
        return;

    // RST
    if (flags & TCP_FLAG_RST) {

        connection->state = TCP_CLOSED;

        log_debug("TCP", "Connection reset");

        return;
    }

    if (sequence_number != connection->acknowledgment_number)
        return;

    // ACK
    if (flags & TCP_FLAG_ACK) {

        if (acknowledgment_number == connection->sequence_number) {

            switch (connection->state) {

                case TCP_FIN_WAIT_1:
                    connection->state = TCP_FIN_WAIT_2;
                    log_debug("TCP", "FIN acknowledged");
                    break;

                case TCP_CLOSING:
                    connection->state = TCP_TIME_WAIT;
                    log_debug("TCP", "Entering TIME_WAIT");
                    break;

                case TCP_LAST_ACK:
                    connection->state = TCP_CLOSED;
                    log_debug("TCP", "Connection closed");
                    return;

                default:
                    break;
            }
        }
    }

    // incoming data or FIN
    if (payload_length > 0 || (flags & TCP_FLAG_FIN)) {

        uint32_t next_ack =
            sequence_number + payload_length;

        if (flags & TCP_FLAG_FIN)
            next_ack++;

        // Acknowledge received data/FIN.
        if (!TCP_Send(
            connection->remote_ip,
            connection->local_port,
            connection->remote_port,
            connection->sequence_number,
            next_ack,
            TCP_FLAG_ACK,
            NULL,
            0
        )) {
            return;
        }

        connection->acknowledgment_number = next_ack;

        if (payload_length > 0 && connection->receive_callback) {
            connection->receive_callback(
                connection,
                packet + header_length,
                payload_length
            );
        }

        // remote FIN
        if (flags & TCP_FLAG_FIN) {

            log_debug("TCP", "Received FIN");

            switch (connection->state) {

                case TCP_ESTABLISHED:
                    connection->state = TCP_CLOSE_WAIT;
                    break;

                case TCP_FIN_WAIT_1:
                    connection->state = TCP_CLOSING;
                    break;

                case TCP_FIN_WAIT_2:
                    connection->state = TCP_TIME_WAIT;
                    break;

                default:
                    break;
            }
        }
    }
}


int TCP_Connect(const uint8_t destination_ip[4], uint16_t destination_port, uint16_t local_port) {
    if (!destination_ip)
        return 0;

    TCP_Connection* connection = NULL;

    for (int i = 0; i < TCP_MAX_CONNECTIONS; i++) {
        if (connections[i].state == TCP_CLOSED) {
            connection = &connections[i];
            break;
        }
    }

    if (!connection)
        return 0;

    memset(connection, 0, sizeof(TCP_Connection));

    NetworkConfig* config = NetworkConfig_Get();
    uint8_t* local_ip = config->ip_address;

    memcpy(connection->local_ip, local_ip, 4);
    memcpy(connection->remote_ip, destination_ip, 4);

    connection->local_port = local_port;
    connection->remote_port = destination_port;

    connection->sequence_number = 1000;
    connection->acknowledgment_number = 0;

    connection->state = TCP_SYN_SENT;

    int result = TCP_Send(destination_ip, local_port, destination_port, connection->sequence_number, 0, TCP_FLAG_SYN, NULL, 0);

    if (!result) {
        connection->state = TCP_CLOSED;
        return 0;
    }

    connection->sequence_number++;

    log_debug("TCP", "SYN sent, waiting for SYN-ACK");

    return 1;
}

int TCP_Close(TCP_Connection* connection) {
    if (!connection)
        return 0;

    if (connection->state != TCP_ESTABLISHED && connection->state != TCP_CLOSE_WAIT)
        return 0;

    uint8_t flags = TCP_FLAG_FIN | TCP_FLAG_ACK;

    if (!TCP_Send(
        connection->remote_ip,
        connection->local_port,
        connection->remote_port,
        connection->sequence_number,
        connection->acknowledgment_number,
        flags,
        NULL,
        0
    )) {
        return 0;
    }

    connection->sequence_number++;

    if (connection->state == TCP_ESTABLISHED)
        connection->state = TCP_FIN_WAIT_1;
    else
        connection->state = TCP_LAST_ACK;

    log_debug("TCP", "FIN sent");

    return 1;
}

int TCP_SendData(TCP_Connection* connection, const uint8_t* data, uint16_t length){
    if (!connection || !data || length == 0)
        return 0;

    if (connection->state != TCP_ESTABLISHED)
        return 0;

    if (length > 1460)
        return 0;

    int result = TCP_Send(
        connection->remote_ip,
        connection->local_port,
        connection->remote_port,
        connection->sequence_number,
        connection->acknowledgment_number,
        TCP_FLAG_ACK | TCP_FLAG_PSH,
        data,
        length
    );

    if (!result)
        return 0;

    connection->sequence_number += length;

    return 1;
}

TCP_Connection* TCP_Listen(uint16_t port) {
    for (int i = 0; i < TCP_MAX_CONNECTIONS; i++) {
        TCP_Connection* connection = &connections[i];

        if (connection->state != TCP_CLOSED)
            continue;

        memset(connection, 0, sizeof(TCP_Connection));

        NetworkConfig* config = NetworkConfig_Get();

        memcpy(connection->local_ip, config->ip_address, 4);

        connection->local_port = port;
        connection->state = TCP_LISTEN;

        log_debug("TCP", "Listening for incoming connections");

        return connection;
    }

    return NULL;
}
