#include "fs.h"
#include <memory.h>

static FS_OpenFile g_OpenFiles[FS_MAX_OPEN_FILES];

int32_t FS_Open(const char* path) {
    if (!path)
        return FS_FD_NONE;

    uint32_t inode_num = FS_ResolvePath(path);

    if (inode_num == FS_INODE_NONE)
        return FS_FD_NONE;

    Inode inode;

    if (!FS_ReadInode(inode_num, &inode))
        return FS_FD_NONE;

    if (inode.type != FILE_TYPE_FILE)
        return FS_FD_NONE;

    for (uint32_t i = 0; i < FS_MAX_OPEN_FILES; i++) {
        if (!g_OpenFiles[i].used) {
            g_OpenFiles[i].inode = inode_num;
            g_OpenFiles[i].position = 0;
            g_OpenFiles[i].used = true;

            return (int32_t)i;
        }
    }

    return FS_FD_NONE;
}

bool FS_Close(int32_t fd) {
    if (fd < 0 || fd >= FS_MAX_OPEN_FILES)
        return false;

    if (!g_OpenFiles[fd].used)
        return false;

    g_OpenFiles[fd].used = false;
    g_OpenFiles[fd].inode = FS_INODE_NONE;
    g_OpenFiles[fd].position = 0;

    return true;
}

int32_t FS_Read(int32_t fd, void* buffer, uint32_t size) {
    if (fd < 0 || fd >= FS_MAX_OPEN_FILES)
        return -1;

    FS_OpenFile* file = &g_OpenFiles[fd];

    if (!file->used)
        return -1;

    uint32_t bytes_read = 0;

    if (!FS_ReadFileAt(
        file->inode,
        file->position,
        buffer,
        size,
        &bytes_read
    )) {
        return -1;
    }

    file->position += bytes_read;

    return (int32_t)bytes_read;
}

bool FS_Seek(int32_t fd, uint32_t position) {
    if (fd < 0 || fd >= FS_MAX_OPEN_FILES)
        return false;

    FS_OpenFile* file = &g_OpenFiles[fd];

    if (!file->used)
        return false;

    Inode inode;

    if (!FS_ReadInode(file->inode, &inode))
        return false;

    if (inode.type != FILE_TYPE_FILE)
        return false;

    if (position > inode.size)
        return false;

    file->position = position;

    return true;
}

int32_t FS_Write(int32_t fd, const void* data, uint32_t size) {
    if (fd < 0 || fd >= FS_MAX_OPEN_FILES)
        return -1;

    FS_OpenFile* file = &g_OpenFiles[fd];

    if (!file->used)
        return -1;

    if (size > 0 && !data)
        return -1;

    Inode inode;

    if (!FS_ReadInode(file->inode, &inode))
        return -1;

    if (inode.type != FILE_TYPE_FILE)
        return -1;

    if (size == 0)
        return 0;

    if (file->position > FS_DIRECT_BLOCKS * FS_BLOCK_SIZE)
        return -1;

    if (size > FS_DIRECT_BLOCKS * FS_BLOCK_SIZE - file->position)
        return -1;

    uint32_t remaining = size;
    uint32_t written = 0;

    uint8_t block_buffer[FS_BLOCK_SIZE];

    while (remaining > 0) {
        uint32_t block_index = file->position / FS_BLOCK_SIZE;
        uint32_t block_offset = file->position % FS_BLOCK_SIZE;

        uint32_t block = inode.direct[block_index];

        if (block == FS_BLOCK_NONE) {
            block = FS_AllocateBlock();

            if (block == FS_BLOCK_NONE)
                break;

            inode.direct[block_index] = block;
        }

        FS_ReadBlock(block, block_buffer);

        uint32_t amount = FS_BLOCK_SIZE - block_offset;

        if (amount > remaining)
            amount = remaining;

        memcpy(
            block_buffer + block_offset,
            (const uint8_t*)data + written,
            amount
        );

        FS_WriteBlock(block, block_buffer);

        file->position += amount;
        written += amount;
        remaining -= amount;
    }

    if (file->position > inode.size)
        inode.size = file->position;

    if (!FS_WriteInode(file->inode, &inode))
        return -1;

    return (int32_t)written;
}
