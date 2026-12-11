
#include <stdio.h>
#include <arch/i686/io.h>

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <hal/vfs.h>

#define PRINTF_STATE_NORMAL 0
#define PRINTF_STATE_LENGTH 1
#define PRINTF_STATE_LENGTH_SHORT 2
#define PRINTF_STATE_LENGTH_LONG 3
#define PRINTF_STATE_SPEC 4

#define PRINTF_LENGTH_DEFAULT 0
#define PRINTF_LENGTH_SHORT_SHORT 1
#define PRINTF_LENGTH_SHORT 2
#define PRINTF_LENGTH_LONG 3
#define PRINTF_LENGTH_LONG_LONG 4

const char g_HexChars[] = "0123456789abcdef";

typedef void (*printf_callback_t)(char c, void* context);

typedef struct {
    char* buffer;
    size_t size;
    size_t length;
} snprintf_context_t;

typedef struct {
    fd_t file;
} printf_file_context_t;

void fputc(char c, fd_t file) {
    VFS_Write(file, &c, sizeof(c));
}

void fputs(const char* str, fd_t file) {
    while (*str) {
        fputc(*str++, file);
    }
}

void putc(char c) {
    fputc(c, VFS_FD_STDOUT);
}

void puts(const char* str) {
    fputs(str, VFS_FD_STDOUT);
}

void debugc(char c) {
    fputc(c, VFS_FD_DEBUG);
}

void debugs(const char* str) {
    fputs(str, VFS_FD_DEBUG);
}

static void printf_file_callback(char c, void* context) {
    printf_file_context_t* ctx = context;
    fputc(c, ctx->file);
}

static void snprintf_callback(char c, void* context) {
    snprintf_context_t* ctx = context;

    if (ctx->length < ctx->size - (ctx->size > 0)) {
        ctx->buffer[ctx->length] = c;
    }

    ctx->length++;
}

static void format_unsigned(printf_callback_t callback, void* context, unsigned long long number, int radix) {
    char buffer[65];
    int pos = 0;

    do {
        unsigned long long rem = number % radix;
        number /= radix;

        buffer[pos++] = g_HexChars[rem];
    } while (number > 0);

    while (--pos >= 0) {
        callback(buffer[pos], context);
    }
}

static void format_signed(printf_callback_t callback, void* context, long long number, int radix) {
    if (number < 0) {
        callback('-', context);

        format_unsigned(
            callback,
            context,
            0ULL - (unsigned long long)number,
            radix
        );
    } else {
        format_unsigned(
            callback,
            context,
            (unsigned long long)number,
            radix
        );
    }
}

static void vformat(printf_callback_t callback, void* context, const char* fmt, va_list args) {
    int state = PRINTF_STATE_NORMAL;
    int length = PRINTF_LENGTH_DEFAULT;
    int radix = 10;

    bool sign = false;
    bool number = false;

    while (*fmt) {
        switch (state) {

            case PRINTF_STATE_NORMAL:
                if (*fmt == '%') {
                    state = PRINTF_STATE_LENGTH;
                } else {
                    callback(*fmt, context);
                }
                break;

            case PRINTF_STATE_LENGTH:
                switch (*fmt) {
                    case 'h':
                        length = PRINTF_LENGTH_SHORT;
                        state = PRINTF_STATE_LENGTH_SHORT;
                        break;

                    case 'l':
                        length = PRINTF_LENGTH_LONG;
                        state = PRINTF_STATE_LENGTH_LONG;
                        break;

                    default:
                        goto PRINTF_STATE_SPEC_;
                }
                break;

            case PRINTF_STATE_LENGTH_SHORT:
                if (*fmt == 'h') {
                    length = PRINTF_LENGTH_SHORT_SHORT;
                    state = PRINTF_STATE_SPEC;
                } else {
                    goto PRINTF_STATE_SPEC_;
                }
                break;

            case PRINTF_STATE_LENGTH_LONG:
                if (*fmt == 'l') {
                    length = PRINTF_LENGTH_LONG_LONG;
                    state = PRINTF_STATE_SPEC;
                } else {
                    goto PRINTF_STATE_SPEC_;
                }
                break;

            case PRINTF_STATE_SPEC:
            PRINTF_STATE_SPEC_:

                switch (*fmt) {
                    case 'c':
                        callback((char)va_arg(args, int), context);
                        break;

                    case 's': {
                        const char* str = va_arg(args, const char*);

                        if (!str)
                            str = "(null)";

                        while (*str) {
                            callback(*str++, context);
                        }
                        break;
                    }

                    case '%':
                        callback('%', context);
                        break;

                    case 'd':
                    case 'i':
                        radix = 10;
                        sign = true;
                        number = true;
                        break;

                    case 'u':
                        radix = 10;
                        sign = false;
                        number = true;
                        break;

                    case 'X':
                    case 'x':
                    case 'p':
                        radix = 16;
                        sign = false;
                        number = true;
                        break;

                    case 'o':
                        radix = 8;
                        sign = false;
                        number = true;
                        break;

                    default:
                        callback('%', context);
                        callback(*fmt, context);
                        break;
                }

                if (number) {
                    if (sign) {
                        switch (length) {
                            case PRINTF_LENGTH_SHORT_SHORT:
                                format_signed(callback, context,
                                    (signed char)va_arg(args, int), radix);
                                break;

                            case PRINTF_LENGTH_SHORT:
                                format_signed(callback, context,
                                    (short)va_arg(args, int), radix);
                                break;

                            case PRINTF_LENGTH_DEFAULT:
                                format_signed(callback, context,
                                    va_arg(args, int), radix);
                                break;

                            case PRINTF_LENGTH_LONG:
                                format_signed(callback, context,
                                    va_arg(args, long), radix);
                                break;

                            case PRINTF_LENGTH_LONG_LONG:
                                format_signed(callback, context,
                                    va_arg(args, long long), radix);
                                break;
                        }
                    } else {
                        switch (length) {
                            case PRINTF_LENGTH_SHORT_SHORT:
                                format_unsigned(callback, context,
                                    (unsigned char)va_arg(args, unsigned int), radix);
                                break;

                            case PRINTF_LENGTH_SHORT:
                                format_unsigned(callback, context,
                                    (unsigned short)va_arg(args, unsigned int), radix);
                                break;

                            case PRINTF_LENGTH_DEFAULT:
                                format_unsigned(callback, context,
                                    va_arg(args, unsigned int), radix);
                                break;

                            case PRINTF_LENGTH_LONG:
                                format_unsigned(callback, context,
                                    va_arg(args, unsigned long), radix);
                                break;

                            case PRINTF_LENGTH_LONG_LONG:
                                format_unsigned(callback, context,
                                    va_arg(args, unsigned long long), radix);
                                break;
                        }
                    }
                }

                state = PRINTF_STATE_NORMAL;
                length = PRINTF_LENGTH_DEFAULT;
                radix = 10;
                sign = false;
                number = false;
                break;
        }

        fmt++;
    }
}

int vsnprintf(char* buffer, size_t size, const char* fmt, va_list args) {
    snprintf_context_t ctx = {
        .buffer = buffer,
        .size = size,
        .length = 0
    };

    vformat(snprintf_callback, &ctx, fmt, args);

    if (size > 0) {
        size_t end = ctx.length < size ? ctx.length : size - 1;
        buffer[end] = '\0';
    }

    return (int)ctx.length;
}

int snprintf(char* buffer, size_t size, const char* fmt, ...) {
    va_list args;

    va_start(args, fmt);
    int result = vsnprintf(buffer, size, fmt, args);
    va_end(args);

    return result;
}

void vfprintf(fd_t file, const char* fmt, va_list args) {
    printf_file_context_t ctx = {
        .file = file
    };

    vformat(printf_file_callback, &ctx, fmt, args);
}

void fprintf(fd_t file, const char* fmt, ...) {
    va_list args;

    va_start(args, fmt);
    vfprintf(file, fmt, args);
    va_end(args);
}

void printf(const char* fmt, ...) {
    va_list args;

    va_start(args, fmt);
    vfprintf(VFS_FD_STDOUT, fmt, args);
    va_end(args);
}

void debugf(const char* fmt, ...) {
    va_list args;

    va_start(args, fmt);
    vfprintf(VFS_FD_DEBUG, fmt, args);
    va_end(args);
}

void fprint_buffer(fd_t file, const char* msg, const void* buffer, uint32_t count) {
    const uint8_t* u8Buffer = (const uint8_t*)buffer;

    fputs(msg, file);

    for (uint32_t i = 0; i < count; i++) {
        fputc(g_HexChars[u8Buffer[i] >> 4], file);
        fputc(g_HexChars[u8Buffer[i] & 0xF], file);
    }

    fputs("\n", file);
}

void print_buffer(const char* msg, const void* buffer, uint32_t count) {
    fprint_buffer(VFS_FD_STDOUT, msg, buffer, count);
}

void debug_buffer(const char* msg, const void* buffer, uint32_t count) {
    fprint_buffer(VFS_FD_DEBUG, msg, buffer, count);
}

void Clear(void) {
    VFS_Clear();
}
