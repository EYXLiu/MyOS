#include "http.h"

#include <stdint.h>
#include <stdio.h>
#include <memory.h>
#include <debug.h>
#include <string.h>

#include <net/dns/dns.h>
#include <net/tcp/tcp.h>

#define HTTP_PORT 80
#define HTTP_LOCAL_PORT 49152

#define HTTP_HOST_MAX 128
#define HTTP_PATH_MAX 256
#define HTTP_REQUEST_MAX 512

typedef enum {
    HTTP_IDLE,
    HTTP_RESOLVING,
    HTTP_CONNECTING,
    HTTP_RECEIVING,
    HTTP_FINISHED,
    HTTP_ERROR
} HTTP_State;

static HTTP_State http_state = HTTP_IDLE;

static char http_host[HTTP_HOST_MAX];
static char http_path[HTTP_PATH_MAX];

static TCP_Connection* http_connection = NULL;

static int HTTP_CopyString(char* destination, uint32_t capacity, const char* source) {
    if (!destination || !source || capacity == 0)
        return 0;

    uint32_t i = 0;

    while (source[i] && i < capacity - 1) {
        destination[i] = source[i];
        i++;
    }

    destination[i] = '\0';

    return source[i] == '\0';
}

static void HTTP_DNSCallback(const char* hostname, const uint8_t ip[4], int success) {
    if (!success) {
        printf("[HTTP] DNS resolution failed\n");
        http_state = HTTP_ERROR;
        return;
    }

    if (!TCP_Connect(ip, HTTP_PORT, HTTP_LOCAL_PORT)) {
        printf("[HTTP] TCP connection failed\n");
        http_state = HTTP_ERROR;
        return;
    }

    http_connection = TCP_FindConnection(ip, HTTP_LOCAL_PORT, HTTP_PORT);

    if (!http_connection) {
        printf("[HTTP] Could not find TCP connection\n");
        http_state = HTTP_ERROR;
        return;
    }

    http_state = HTTP_CONNECTING;
}

static void HTTP_TCPReceive(TCP_Connection* connection, const uint8_t* data, uint16_t length) {
    if (connection != http_connection || !data || length == 0)
        return;

    char buffer[1461];

    if (length > 1460)
        return;

    memcpy(buffer, data, length);
    buffer[length] = '\0';

    printf("%s", buffer);
}

void HTTP_Initialize() {
    http_state = HTTP_IDLE;
    http_connection = NULL;

    DNS_SetCallback(HTTP_DNSCallback);
    TCP_SetReceiveCallback(HTTP_TCPReceive);
}

int HTTP_Get(const char* hostname, const char* path) {
    if (!hostname || !path)
        return 0;

    log_debug("HTTP", "GET %s%s", hostname, path);

    if (http_state != HTTP_IDLE &&
        http_state != HTTP_FINISHED &&
        http_state != HTTP_ERROR)
        return 0;

    if (!HTTP_CopyString(http_host, sizeof(http_host), hostname))
        return 0;

    if (!HTTP_CopyString(http_path, sizeof(http_path), path))
        return 0;

    if (http_path[0] != '/') {
        printf("[HTTP] Path must begin with /\n");
        return 0;
    }

    http_connection = NULL;
    http_state = HTTP_RESOLVING;

    log_debug("HTTP", "Resolving %s...", http_host);

    DNS_SetCallback(HTTP_DNSCallback);

    if (!DNS_Query(http_host)) {
        printf("[HTTP] DNS query failed to start\n");
        http_state = HTTP_ERROR;
        return 0;
    }

    return 1;
}

void HTTP_Process() {
    if (!http_connection)
        return;

    if (http_state == HTTP_CONNECTING &&
        http_connection->state == TCP_ESTABLISHED) {

        char request[HTTP_REQUEST_MAX];

        int length = snprintf(
            request,
            sizeof(request),
            "GET %s HTTP/1.1\r\n"
            "Host: %s\r\n"
            "Connection: close\r\n"
            "User-Agent: MyOS/1.0\r\n"
            "\r\n",
            http_path,
            http_host
        );

        if (length <= 0 || length >= sizeof(request)) {
            printf("[HTTP] Request too large\n");
            http_state = HTTP_ERROR;
            return;
        }

        if (!TCP_SendData(http_connection, (const uint8_t*)request, (uint16_t)length)) {
            printf("[HTTP] Failed to send request\n");
            http_state = HTTP_ERROR;
            return;
        }

        http_state = HTTP_RECEIVING;
    }

    if (http_connection->state == TCP_CLOSE_WAIT) {
        TCP_Close(http_connection);
        http_state = HTTP_FINISHED;
    }

    if (http_connection->state == TCP_CLOSED) {
        http_state = HTTP_FINISHED;
    }
}

int HTTP_IsBusy(void) {
    return http_state == HTTP_RESOLVING ||
           http_state == HTTP_CONNECTING ||
           http_state == HTTP_RECEIVING;
}
