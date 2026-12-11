
#include "shell.h"
#include "shell_commands.h"

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <drivers/timer/pit.h>
#include <fs/fs.h>
#include <string.h>
#include <memory.h>
#include <net/ipv4/ipv4.h>

#include <net/arp/arp.h>
#include <net/icmp/icmp.h>
#include <net/tcp/tcp.h>
#include <net/dns/dns.h>
#include <net/http/http.h>

#define SHELL_MAX_ARGS 16
#define SHELL_MAX_COMMAND 256

typedef enum {
    SHELL_OPERATION_NONE,
    SHELL_OPERATION_PING,
    SHELL_OPERATION_DNS,
    SHELL_OPERATION_HTTP
} ShellOperation;

static int g_shell_running = 0;
static int g_shell_sent = 0;

static ShellOperation g_shell_operation = SHELL_OPERATION_NONE;

static uint8_t g_shell_ping_destination[4];
static uint32_t g_shell_ping_start = 0;

static char g_shell_dns_hostname[128];

typedef struct {
    const char* name;
    const char* usage;
} ShellCommand;

static const ShellCommand g_Commands[] = {
    { "help",   "help" },
    { "froggo", "froggo" },
    { "clear",  "clear" },
    { "ls",     "ls" },
    { "pwd",    "pwd" },
    { "cd",     "cd [directory]" },
    { "mkdir",  "mkdir [directory]" },
    { "mkfile", "mkfile [file]" },
    { "rmdir",  "rmdir [directory]" },
    { "rmfile", "rmfile [file]" },
    { "echo",   "echo [text...]" },
    { "cat",    "cat [file...]" },
    { "time",   "time" },
    { "ping",   "ping <ip>"},
    { "dns", "dns <hostname>" },
    { "http", "http <hostname> [path]" }
};

#define COMMAND_COUNT (sizeof(g_Commands) / sizeof(g_Commands[0]))

static char g_CommandBuffer[SHELL_MAX_COMMAND];

void Shell_NetworkUpdate() {
    if (!g_shell_running)
        return;

    switch (g_shell_operation) {
        case SHELL_OPERATION_PING:

            if (g_shell_sent) {
                if (ICMP_PingSucceeded()) {
                    printf("Reply from %u.%u.%u.%u: sequence=1\n",
                           g_shell_ping_destination[0],
                           g_shell_ping_destination[1],
                           g_shell_ping_destination[2],
                           g_shell_ping_destination[3]);

                    g_shell_running = 0;
                    g_shell_operation = SHELL_OPERATION_NONE;
                    return;
                }

                if ((PIT_GetTicks() - g_shell_ping_start) >= 200) {
                    printf("Request timed out.\n");

                    ICMP_PingReset();

                    g_shell_running = 0;
                    g_shell_operation = SHELL_OPERATION_NONE;
                }
            }
            break;

        case SHELL_OPERATION_DNS:
            // DNS is handled through its callback
            break;

        case SHELL_OPERATION_HTTP:
            if (g_shell_sent && !HTTP_IsBusy()) {
                g_shell_running = 0;
                g_shell_sent = 0;
                g_shell_operation = SHELL_OPERATION_NONE;
            }

            break;

        default:
            break;
    }
}

int Shell_IsBusy(void) {
    return g_shell_running;
}

static void Shell_PrintError(const char* command) {
    printf("%s: operation failed\n", command);
}

void Shell_Help() {
    printf("Welcome to my os!! Here are the commands currently avaliable:\n");
    for (int i = 0; i < COMMAND_COUNT; i++)
        printf("%s\n usage: %s\n", g_Commands[i].name, g_Commands[i].usage);
}

void Shell_Froggo(void) {
    printf("doggo\n");
}

void Shell_Clear(void) {
    Clear();
}

void Shell_LS(void) {
    char listing[2048];

    FS_ListDirectory(FS_GetCurrentDirectory(), listing, sizeof(listing));

    printf("%s", listing);

    if (listing[0] != '\0')
        printf("\n");
}

void Shell_PWD(void) {
    char path[1024];

    if (!FS_GetCurrentPath(path, sizeof(path))) {
        printf("pwd: failed to get current path\n");
        return;
    }

    printf("%s\n", path);
}

void Shell_CD(const char* path) {
    if (!FS_ChangeDirectory(path))
        printf("cd: directory not found: %s\n", path);
}

void Shell_Mkdir(const char* name) {
    uint32_t cwd = FS_GetCurrentDirectory();
    uint32_t result = FS_CreateDirectory(cwd, name);

    if (result == FS_INODE_NONE)
        printf("mkdir failed\n");
}

void Shell_Mkfile(const char* name) {
    uint32_t cwd = FS_GetCurrentDirectory();
    uint32_t result = FS_CreateFile(cwd, name);

    if (result == FS_INODE_NONE)
        printf("mkfile failed\n");
}

void Shell_Rmdir(const char* name) {
    uint32_t inode = FS_ResolvePath(name);

    if (inode == FS_INODE_NONE) {
        printf("rmdir: directory not found: %s\n", name);
        return;
    }

    if (!FS_DeleteDirectory(FS_GetCurrentDirectory(), name))
        Shell_PrintError("rmdir");
}

void Shell_Rmfile(const char* name) {
    if (!FS_DeleteFile(FS_GetCurrentDirectory(), name))
        Shell_PrintError("rmfile");
}

void Shell_Echo(int argc, char** argv) {
    for (int i = 0; i < argc; i++) {
        if (i > 0)
            printf(" ");

        printf("%s", argv[i]);
    }

    printf("\n");
}

void Shell_Cat(int argc, char** argv) {
    if (argc == 0) {
        printf("usage: cat [file...]\n");
        return;
    }

    char buffer[128];

    for (int i = 0; i < argc; i++) {
        int fd = FS_Open(argv[i]);

        if (fd < 0) {
            printf("cat: cannot open %s\n", argv[i]);
            continue;
        }

        int bytes;

        while ((bytes = FS_Read(fd, buffer, sizeof(buffer) - 1)) > 0) {
            buffer[bytes] = '\0';
            printf("%s", buffer);
        }

        FS_Close(fd);
    }
}

void Shell_Time() {
    printf("Ticks: %u\n", PIT_GetTicks());
}

void Shell_Ping(const char* address) {
    unsigned int a, b, c, d;
    char extra;

    if (sscanf(address, "%u.%u.%u.%u%c", &a, &b, &c, &d, &extra) != 4 || a > 255 || b > 255 || c > 255 || d > 255) {
        printf("ping: invalid IP address: %s\n", address);
        return;
    }

    if (g_shell_running) {
        printf("shell: another operation is running\n");
        return;
    }

    g_shell_ping_destination[0] = a;
    g_shell_ping_destination[1] = b;
    g_shell_ping_destination[2] = c;
    g_shell_ping_destination[3] = d;

    printf("PING %u.%u.%u.%u\n", a, b, c, d);

    ICMP_PingReset();

    g_shell_running = 1;
    g_shell_sent = 0;
    g_shell_operation = SHELL_OPERATION_PING;


    if (ICMP_SendEchoRequest(g_shell_ping_destination, 1, 1)) {
        g_shell_sent = 1;
        g_shell_ping_start = PIT_GetTicks();
    } else {
        printf("Failed to send ping.\n");
        ICMP_PingReset();
        g_shell_running = 0;
        g_shell_operation = SHELL_OPERATION_NONE;
    }
}

static void Shell_DNSCallback(const char* hostname, const uint8_t ip[4], int success) {
    if (g_shell_operation != SHELL_OPERATION_DNS)
        return;

    if (success) {
        printf("%s -> %u.%u.%u.%u\n", hostname, ip[0], ip[1], ip[2], ip[3]);
    } else {
        printf("dns: failed to resolve %s\n", hostname);
    }

    g_shell_running = 0;
    g_shell_sent = 0;
    g_shell_operation = SHELL_OPERATION_NONE;
}

void Shell_DNS(const char* hostname) {
    if (g_shell_running) {
        printf("dns: another operation is running\n");
        return;
    }

    if (strlen(hostname) >= sizeof(g_shell_dns_hostname)) {
        printf("dns: hostname too long\n");
        return;
    }

    strncpy(g_shell_dns_hostname, hostname, sizeof(g_shell_dns_hostname) - 1);
    g_shell_dns_hostname[sizeof(g_shell_dns_hostname) - 1] = '\0';

    g_shell_running = 1;
    g_shell_sent = 0;
    g_shell_operation = SHELL_OPERATION_DNS;

    DNS_SetCallback(Shell_DNSCallback);

    g_shell_sent = 1;

    if (!DNS_Query(hostname)) {
        printf("dns: failed to start query\n");

        g_shell_running = 0;
        g_shell_sent = 0;
        g_shell_operation = SHELL_OPERATION_NONE;
    }
}

void Shell_HTTP(const char* hostname, const char* path) {
    if (g_shell_running) {
        printf("http: another operation is running\n");
        return;
    }

    if (!hostname || !*hostname) {
        printf("usage: http <hostname> [path]\n");
        return;
    }

    if (!path)
        path = "/";

    g_shell_running = 1;
    g_shell_sent = 0;
    g_shell_operation = SHELL_OPERATION_HTTP;

    if (!HTTP_Get(hostname, path)) {
        printf("http: failed to start request\n");

        g_shell_running = 0;
        g_shell_operation = SHELL_OPERATION_NONE;
        return;
    }

    g_shell_sent = 1;
}

static int Shell_ParseArguments(char* input, char** argv, int max_args) {
    int argc = 0;
    char* p = input;

    while (*p && argc < max_args) {
        while (*p == ' ' || *p == '\t')
            p++;

        if (!*p)
            break;

        argv[argc++] = p;

        while (*p && *p != ' ' && *p != '\t')
            p++;

        if (*p)
            *p++ = '\0';
    }

    return argc;
}

void Shell_Execute(const char* command) {
    if (!command || !*command)
        return;

    size_t len = strlen(command);

    if (len >= sizeof(g_CommandBuffer)) {
        printf("shell: command too long\n");
        return;
    }

    memcpy(g_CommandBuffer, command, len + 1);

    char* argv[SHELL_MAX_ARGS];
    int argc = Shell_ParseArguments(g_CommandBuffer, argv, SHELL_MAX_ARGS);

    if (argc == 0)
        return;

    char* name = argv[0];
    int arg_count = argc - 1;
    char** args = &argv[1];

    if (strncmp(name, "help", 4) == 0) {
        Shell_Help();
    } else if (strncmp(name, "froggo", 6) == 0) {
        Shell_Froggo();
    } else if (strncmp(name, "clear", 5) == 0) {
        Shell_Clear();
    } else if (strncmp(name, "ls", 2) == 0) {
        Shell_LS();
    } else if (strncmp(name, "pwd", 3) == 0) {
        Shell_PWD();
    } else if (strncmp(name, "cd", 2) == 0) {
        if (arg_count < 1)
            printf("usage: cd [directory]\n");
        else
            Shell_CD(args[0]);
    } else if (strncmp(name, "mkdir", 5) == 0) {
        if (arg_count < 1)
            printf("usage: mkdir [directory]\n");
        else
            Shell_Mkdir(args[0]);
    } else if (strncmp(name, "mkfile", 6) == 0) {
        if (arg_count < 1)
            printf("usage: mkfile [file]\n");
        else
            Shell_Mkfile(args[0]);
    } else if (strncmp(name, "rmdir", 5) == 0) {
        if (arg_count < 1)
            printf("usage: rmdir [directory]\n");
        else
            Shell_Rmdir(args[0]);
    } else if (strncmp(name, "rmfile", 6) == 0) {
        if (arg_count < 1)
            printf("usage: rmfile [file]\n");
        else
            Shell_Rmfile(args[0]);
    } else if (strncmp(name, "echo", 4) == 0) {
        Shell_Echo(arg_count, args);
    } else if (strncmp(name, "cat", 3) == 0) {
        Shell_Cat(arg_count, args);
    } else if (strncmp(name, "time", 4) == 0) {
        Shell_Time();
    } else if (strncmp(name, "ping", 4) == 0) {
        if (arg_count < 1)
            printf("usage: ping <ip>\n");
        else
            Shell_Ping(args[0]);
    } else if (strncmp(name, "dns", 3) == 0) {
        if (arg_count < 1)
            printf("usage: dns <hostname>\n");
        else
            Shell_DNS(args[0]);
    } else if (strncmp(name, "http", 4) == 0) {
    if (arg_count < 1)
        printf("usage: http <hostname> [path]\n");
    else
        Shell_HTTP(args[0], arg_count >= 2 ? args[1] : "/");
    } else if (strncmp(name, "test", 4) == 0) {
        Shell_Test(name + 4);
    } else {
        printf("Unknown command: %s\n", name);
        printf("Type 'help' for commands.\n");
    }
}

void Shell_Test(const char* test_id) {
    if (strncmp(test_id, "1", 1) == 0) {
        uint8_t destination[4] = {10, 0, 2, 2};

        TCP_Connect(destination, 8080, 40000);

    } else if (strncmp(test_id, "2", 1) == 0) {
        uint8_t server_ip[4] = {10, 0, 2, 2};

        TCP_Connection* connection =
            TCP_FindConnection(server_ip, 40000, 8080);

        if (connection) {
            const char message[] = "os";

            TCP_SendData(connection, (const uint8_t*)message,
                         sizeof(message) - 1);
        }

    } else if (strncmp(test_id, "3", 1) == 0) { 
        uint8_t server_ip[4] = {10, 0, 2, 2};
        TCP_Connection* connection =
            TCP_FindConnection(server_ip, 40000, 8080);

        if (connection) {
            TCP_Close(connection);
        }
    } else if (strncmp(test_id, "4", 1) == 0) { 
        Shell_HTTP("httpbin.org", "/base64/SGk=");
    } else {
        printf("Unknown test: %s\n", test_id);
    }
}
