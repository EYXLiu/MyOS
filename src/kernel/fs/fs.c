#include "fs.h"
#include <memory.h>
#include <stdio.h>
#include <arch/i686/ide.h>
#include <string.h>
#include <stdbool.h>
#include <debug.h>

static Superblock g_Superblock;
static uint8_t g_Bat[FS_BAT_TOTAL];

void FS_ReadBlock(uint32_t block, void* buffer) {
    i686_IDE_Read(block, (uint8_t*)buffer);
}

void FS_WriteBlock(uint32_t block, const void* buffer) {
    i686_IDE_Write(block, (const uint8_t*)buffer);
}

void FS_BatSet(uint32_t block) {
    if (block >= g_Superblock.total_blocks)
        return;

    g_Bat[block / 8] |= (1 << (block % 8));
}

void FS_BatClear(uint32_t block) {
    if (block >= g_Superblock.total_blocks)
        return;

    g_Bat[block / 8] &= ~(1 << (block % 8));
}

bool FS_BatIsSet(uint32_t block) {
    if (block >= g_Superblock.total_blocks)
        return false;

    return g_Bat[block / 8] & (1 << (block % 8));
}

uint32_t FS_BatFindFreeBlock() {
    for (uint32_t i = 0; i < g_Superblock.total_blocks; i++) {
        if (!FS_BatIsSet(i))
            return i;
    }

    return FS_BLOCK_NONE;
}

void FS_BatSave(uint32_t block) {
    uint32_t sector = block / (FS_BLOCK_SIZE * 8);
    uint32_t lba = g_Superblock.bat_start_block + sector;
    uint8_t* bat_sector = g_Bat + (sector * FS_BLOCK_SIZE);

    FS_WriteBlock(lba, bat_sector);
}


bool FS_ReadInode(uint32_t inode_num, Inode* inode) {
    inode_num += FS_ROOT;

    if (inode_num >= g_Superblock.inode_block_count * FS_INODES_PER_BLOCK)
        return false;

    uint32_t block = g_Superblock.inode_start_block + (inode_num / FS_INODES_PER_BLOCK);

    uint32_t offset = (inode_num % FS_INODES_PER_BLOCK) * sizeof(Inode);

    uint8_t buffer[FS_BLOCK_SIZE];

    FS_ReadBlock(block, buffer);
    memcpy(inode, buffer + offset, sizeof(Inode));

    return true;
}

bool FS_WriteInode(uint32_t inode_num, const Inode* inode) {
    inode_num += FS_ROOT;

    if (inode_num >= g_Superblock.inode_block_count * FS_INODES_PER_BLOCK)
        return false;

    uint32_t block = g_Superblock.inode_start_block + (inode_num / FS_INODES_PER_BLOCK);

    uint32_t offset = (inode_num % FS_INODES_PER_BLOCK) * sizeof(Inode);

    uint8_t buffer[FS_BLOCK_SIZE];

    FS_ReadBlock(block, buffer);
    memcpy(buffer + offset, inode, sizeof(Inode));
    FS_WriteBlock(block, buffer);

    return true;
}


uint32_t FS_AllocateInode(uint32_t type) {
    if (type != FILE_TYPE_FILE && type != FILE_TYPE_DIR)
        return FS_INODE_NONE;

    uint32_t total_inodes =
        g_Superblock.inode_block_count * FS_INODES_PER_BLOCK;

    for (uint32_t i = 1; i < total_inodes; i++) {
        Inode inode;

        if (!FS_ReadInode(i, &inode))
            return FS_INODE_NONE;

        if (inode.type == FILE_TYPE_NONE) {
            inode.type = type;
            inode.size = 0;
            inode.link_count = 1;

            for (uint32_t j = 0; j < FS_DIRECT_BLOCKS; j++)
                inode.direct[j] = FS_BLOCK_NONE;

            if (!FS_WriteInode(i, &inode))
                return FS_INODE_NONE;

            return i;
        }
    }

    return FS_INODE_NONE;
}

bool FS_FreeInode(uint32_t inode_num) {
    if (inode_num == 0)
        return false;

    Inode inode;

    if (!FS_ReadInode(inode_num, &inode))
        return false;

    if (inode.type == FILE_TYPE_NONE)
        return false;

    inode.type = FILE_TYPE_NONE;
    inode.size = 0;
    inode.link_count = 0;

    for (uint32_t i = 0; i < FS_DIRECT_BLOCKS; i++)
        inode.direct[i] = FS_BLOCK_NONE;

    return FS_WriteInode(inode_num, &inode);
}

uint32_t FS_AllocateBlock() {
    uint32_t block = FS_BatFindFreeBlock();

    if (block == FS_BLOCK_NONE)
        return FS_BLOCK_NONE;

    FS_BatSet(block);
    FS_BatSave(block);

    uint8_t buffer[FS_BLOCK_SIZE] = {0};
    FS_WriteBlock(block, buffer);

    return block;
}

bool FS_FreeBlock(uint32_t block) {
    if (block < FS_DATA_LBA)
        return false;

    if (block >= g_Superblock.total_blocks)
        return false;

    if (!FS_BatIsSet(block))
        return false;

    FS_BatClear(block);
    FS_BatSave(block);

    return true;
}

uint32_t FS_Initialize() {
    uint8_t buffer[FS_BLOCK_SIZE];

    g_Superblock.magic = FS_MAGIC;
    g_Superblock.total_blocks = FS_TOTAL_BLOCKS;

    g_Superblock.bat_start_block = FS_BAT_LBA;
    g_Superblock.bat_block_count = FS_BAT_BLOCKS;

    g_Superblock.inode_start_block = FS_INODE_LBA;
    g_Superblock.inode_block_count = FS_INODE_BLOCKS;

    g_Superblock.root_inode = FS_ROOT;

    memset(buffer, 0, sizeof(buffer));
    memcpy(buffer, &g_Superblock, sizeof(Superblock));

    FS_WriteBlock(FS_SUPERBLOCK_LBA, buffer);

    memset(g_Bat, 0, sizeof(g_Bat));

    for (uint32_t i = 0; i < FS_DATA_LBA; i++)
        FS_BatSet(i);

    for (uint32_t i = 0; i < FS_BAT_BLOCKS; i++) {
        FS_WriteBlock(FS_BAT_LBA + i, g_Bat + (i * FS_BLOCK_SIZE));
    }

    memset(buffer, 0, sizeof(buffer));

    for (uint32_t i = 0; i < FS_INODE_BLOCKS; i++) {
        FS_WriteBlock(FS_INODE_LBA + i, buffer);
    }

    Inode root = {
        .type = FILE_TYPE_DIR,
        .size = 0,
        .link_count = 1
    };

    for (uint32_t i = 0; i < FS_DIRECT_BLOCKS; i++)
        root.direct[i] = FS_BLOCK_NONE;

    FS_WriteInode(g_Superblock.root_inode, &root);

    FS_DirAddEntry(FS_ROOT, ".", FS_ROOT);
    FS_DirAddEntry(FS_ROOT, "..", FS_ROOT);

    return g_Superblock.root_inode;
}

uint32_t FS_Load() {
    uint8_t buffer[FS_BLOCK_SIZE];

    FS_ReadBlock(FS_SUPERBLOCK_LBA, buffer);
    memcpy(&g_Superblock, buffer, sizeof(Superblock));

    if (g_Superblock.magic != FS_MAGIC) {
        log_debug("FS", "invalid filesystem magic");
        return FS_BLOCK_NONE;
    }

    for (uint32_t i = 0; i < g_Superblock.bat_block_count; i++) {
        FS_ReadBlock(g_Superblock.bat_start_block + i, g_Bat + (i * FS_BLOCK_SIZE));
    }

    Inode root;

    if (!FS_ReadInode(g_Superblock.root_inode, &root)) {
        log_debug("FS", "could not read root inode");
        return FS_BLOCK_NONE;
    }

    if (root.type != FILE_TYPE_DIR) {
        log_debug("FS", "root inode is not a directory");
        return FS_BLOCK_NONE;
    }

    log_debug("FS", "filesystem loaded; total blocks: %u", g_Superblock.total_blocks);

    log_debug("FS", "Root inode: type=%u size=%u direct[0]=%u",
          root.type, root.size, root.direct[0]);

    return g_Superblock.root_inode;
}
