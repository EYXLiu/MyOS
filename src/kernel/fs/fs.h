#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <debug.h>

#define FS_MAGIC 0x0660D

#define FS_BLOCK_SIZE 512
#define FS_TOTAL_BLOCKS 32768

#define FS_BAT_BLOCKS 8
#define FS_INODE_BLOCKS 128

#define FS_SUPERBLOCK_LBA 0
#define FS_BAT_LBA 1
#define FS_INODE_LBA 9
#define FS_DATA_LBA 137

#define FILE_TYPE_NONE 0
#define FILE_TYPE_FILE 1
#define FILE_TYPE_DIR 2

#define FS_DIRECT_BLOCKS 12
#define FS_BLOCK_NONE 0xFFFFFFFF
#define FS_INODE_NONE 0xFFFFFFFF

#define FS_NAME_MAX 32

#define FS_ROOT 0

typedef struct {
    uint32_t magic;
    uint32_t total_blocks;
    uint32_t bat_start_block;
    uint32_t bat_block_count;
    uint32_t inode_start_block;
    uint32_t inode_block_count;
    uint32_t root_inode;
} __attribute__((packed)) Superblock;

typedef struct {
    uint32_t type;
    uint32_t size;
    uint32_t link_count;
    uint32_t direct[FS_DIRECT_BLOCKS];
} __attribute__((packed)) Inode; // 64 bytes

typedef struct {
    uint32_t inode;
    char name[FS_NAME_MAX];
} __attribute__((packed)) DirectoryEntry;

#define FS_BAT_TOTAL (FS_BAT_BLOCKS * FS_BLOCK_SIZE)
#define FS_INODES_PER_BLOCK (FS_BLOCK_SIZE / sizeof(Inode))
#define FS_ENTRIES_PER_BLOCK (FS_BLOCK_SIZE / sizeof(DirectoryEntry))
#define FS_TOTAL_INODES (FS_INODE_BLOCKS * FS_INODES_PER_BLOCK)

typedef struct {
    uint32_t inode;
    uint32_t type;
    uint32_t size;
    char name[FS_NAME_MAX];
} FS_DirEntryInfo;

#define FS_MAX_OPEN_FILES 32
#define FS_FD_NONE (-1)

typedef struct {
    uint32_t inode;
    uint32_t position;
    bool used;
} FS_OpenFile;

void FS_ReadBlock(uint32_t block, void* buffer);
void FS_WriteBlock(uint32_t block, const void* buffer);

void FS_BatSet(uint32_t block);
void FS_BatClear(uint32_t block);
bool FS_BatIsSet(uint32_t block);
uint32_t FS_BatFindFreeBlock();
void FS_BatSave(uint32_t block);

bool FS_ReadInode(uint32_t inode_num, Inode* inode);
bool FS_WriteInode(uint32_t inode_num, const Inode* inode);

uint32_t FS_AllocateInode(uint32_t type);
bool FS_FreeInode(uint32_t inode_num);

uint32_t FS_AllocateBlock();
bool FS_FreeBlock(uint32_t block);

uint32_t FS_Initialize();
uint32_t FS_Load();

uint32_t FS_DirLookup(uint32_t parent_num, const char* name);
bool FS_DirAddEntry(uint32_t parent_num, const char* name, uint32_t inode_num);

uint32_t FS_CreateFile(uint32_t parent_num, const char* name);
uint32_t FS_CreateDirectory(uint32_t parent_num, const char* name);

uint32_t FS_ListDirectory(uint32_t inode_num, char* output, uint32_t output_size);

bool FS_WriteFile(uint32_t inode_num, const void* data, uint32_t size);
bool FS_ReadFile(uint32_t inode_num, void* buffer, uint32_t buffer_size, uint32_t* bytes_read);
bool FS_ReadFileAt(uint32_t inode_num, uint32_t offset, void* buffer, uint32_t size, uint32_t* bytes_read);
bool FS_AppendFile(uint32_t inode_num, const void* data, uint32_t size);
bool FS_DeleteFile(uint32_t parent_num, const char* name);

bool FS_DirRemoveEntry(uint32_t parent_num, const char* name);

bool FS_ChangeDirectory(const char* path);
uint32_t FS_ResolvePath(const char* path);
uint32_t FS_GetCurrentDirectory();
bool FS_GetCurrentPath(char* buffer, uint32_t buffer_size);
bool FS_DeleteDirectory(uint32_t parent_num, const char* name);

int32_t FS_Open(const char* path);
bool FS_Close(int32_t fd);
int32_t FS_Read(int32_t fd, void* buffer, uint32_t size);
bool FS_Seek(int32_t fd, uint32_t position);
int32_t FS_Write(int32_t fd, const void* data, uint32_t size);
