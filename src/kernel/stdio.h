
#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#include <hal/vfs.h>

void fputc(char c, fd_t file);
void fputs(const char* str, fd_t file);

void vfprintf(fd_t file, const char* fmt, va_list args);
void fprintf(fd_t file, const char* fmt, ...);

void fprint_buffer(fd_t file, const char* msg, const void* buffer, uint32_t count);

int snprintf(char* buffer, size_t size, const char* fmt, ...);
int vsnprintf(char* buffer, size_t size, const char* fmt, va_list args);

void putc(char c);
void puts(const char* str);
void printf(const char* fmt, ...);

void debugc(char c);
void debugs(const char* str);
void debugf(const char* fmt, ...);

void debug_buffer(const char* msg, const void* buffer, uint32_t count);

void Clear(void);
