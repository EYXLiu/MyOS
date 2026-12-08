#include "fs.h"
#include <memory.h>
#include <string.h>

static uint32_t g_CurrentDirectory = FS_ROOT;

uint32_t FS_DirLookup(uint32_t parent_num, const char* name) {
    Inode parent;

    if (!name || !FS_ReadInode(parent_num, &parent))
        return FS_INODE_NONE;

    if (parent.type != FILE_TYPE_DIR)
        return FS_INODE_NONE;

    for (uint32_t i = 0; i < parent.size; i++) {
        uint32_t block_index = i / FS_ENTRIES_PER_BLOCK;
        uint32_t entry_index = i % FS_ENTRIES_PER_BLOCK;

        if (block_index >= FS_DIRECT_BLOCKS)
            return FS_INODE_NONE;

        uint32_t block = parent.direct[block_index];

        if (block == FS_BLOCK_NONE)
            return FS_INODE_NONE;

        uint8_t buffer[FS_BLOCK_SIZE];
        FS_ReadBlock(block, buffer);

        DirectoryEntry entry;

        memcpy(&entry, buffer + entry_index * sizeof(DirectoryEntry), sizeof(DirectoryEntry));

        if (strncmp(entry.name, name, FS_NAME_MAX) == 0)
            return entry.inode;
    }

    return FS_INODE_NONE;
}

bool FS_DirAddEntry(uint32_t parent_num, const char* name, uint32_t inode_num) {
    if (!name || strlen(name) == 0 || strlen(name) >= FS_NAME_MAX)
        return false;

    if (strchr(name, '/') != NULL)
        return false;

    Inode parent;

    if (!FS_ReadInode(parent_num, &parent))
        return false;

    if (parent.type != FILE_TYPE_DIR)
        return false;

    if (FS_DirLookup(parent_num, name) != FS_INODE_NONE)
        return false;

    uint32_t block_index = parent.size / FS_ENTRIES_PER_BLOCK;
    uint32_t entry_index = parent.size % FS_ENTRIES_PER_BLOCK;

    if (block_index >= FS_DIRECT_BLOCKS)
        return false;

    if (parent.direct[block_index] == FS_BLOCK_NONE) {
        uint32_t block = FS_AllocateBlock();

        if (block == FS_BLOCK_NONE)
            return false;

        parent.direct[block_index] = block;

        if (!FS_WriteInode(parent_num, &parent)) {
            FS_FreeBlock(block);
            return false;
        }
    }

    uint32_t block = parent.direct[block_index];

    uint8_t buffer[FS_BLOCK_SIZE];
    FS_ReadBlock(block, buffer);

    DirectoryEntry entry = {0};

    entry.inode = inode_num;
    memcpy(entry.name, name, strlen(name) + 1);

    memcpy(buffer + entry_index * sizeof(DirectoryEntry), &entry, sizeof(DirectoryEntry));

    FS_WriteBlock(block, buffer);

    parent.size++;

    return FS_WriteInode(parent_num, &parent);
}

uint32_t FS_CreateFile(uint32_t parent_num, const char* name) {
    if (!name || strlen(name) == 0 || strlen(name) >= FS_NAME_MAX)
        return FS_INODE_NONE;

    Inode parent;

    if (!FS_ReadInode(parent_num, &parent))
        return FS_INODE_NONE;

    if (parent.type != FILE_TYPE_DIR)
        return FS_INODE_NONE;

    if (FS_DirLookup(parent_num, name) != FS_INODE_NONE)
        return FS_INODE_NONE;

    uint32_t inode_num = FS_AllocateInode(FILE_TYPE_FILE);

    if (inode_num == FS_INODE_NONE)
        return FS_INODE_NONE;

    if (!FS_DirAddEntry(parent_num, name, inode_num)) {
        FS_FreeInode(inode_num);
        return FS_INODE_NONE;
    }

    return inode_num;
}

uint32_t FS_CreateDirectory(uint32_t parent_num, const char* name) {
    if (!name || strlen(name) == 0 || strlen(name) >= FS_NAME_MAX)
        return FS_INODE_NONE;

    Inode parent;

    if (!FS_ReadInode(parent_num, &parent))
        return FS_INODE_NONE;

    if (parent.type != FILE_TYPE_DIR)
        return FS_INODE_NONE;

    if (FS_DirLookup(parent_num, name) != FS_INODE_NONE)
        return FS_INODE_NONE;

    uint32_t inode_num = FS_AllocateInode(FILE_TYPE_DIR);

    if (inode_num == FS_INODE_NONE)
        return FS_INODE_NONE;

    if (!FS_DirAddEntry(inode_num, ".", inode_num)) {
        FS_FreeInode(inode_num);
        return FS_INODE_NONE;
    }

    if (!FS_DirAddEntry(inode_num, "..", parent_num)) {
        FS_FreeInode(inode_num);
        return FS_INODE_NONE;
    }

    if (!FS_DirAddEntry(parent_num, name, inode_num)) {
        FS_FreeInode(inode_num);
        return FS_INODE_NONE;
    }

    return inode_num;
}
uint32_t FS_ListDirectory(uint32_t inode_num, char* output, uint32_t output_size) {
    if (!output || output_size == 0)
        return 0;

    output[0] = '\0';

    Inode dir;

    if (!FS_ReadInode(inode_num, &dir))
        return 0;

    if (dir.type != FILE_TYPE_DIR)
        return 0;

    uint32_t used = 0;

    for (uint32_t i = 0; i < dir.size; i++) {
        uint32_t block_index = i / FS_ENTRIES_PER_BLOCK;
        uint32_t entry_index = i % FS_ENTRIES_PER_BLOCK;

        if (block_index >= FS_DIRECT_BLOCKS)
            break;

        uint32_t block = dir.direct[block_index];

        if (block == FS_BLOCK_NONE)
            break;

        uint8_t buffer[FS_BLOCK_SIZE];
        FS_ReadBlock(block, buffer);

        DirectoryEntry entry;

        memcpy(&entry,
               buffer + entry_index * sizeof(DirectoryEntry),
               sizeof(DirectoryEntry));

        if (strncmp(entry.name, ".", 1) == 0)
            continue;

        Inode child;

        if (!FS_ReadInode(entry.inode, &child))
            continue;

        uint32_t name_len = strlen(entry.name);

        if (used + name_len + 2 > output_size)
            break;

        memcpy(output + used, entry.name, name_len);
        used += name_len;

        output[used++] = ' ';
        output[used] = '\0';

        if (child.type == FILE_TYPE_DIR) {
            log_debug("FS", "[DIR] %s/", entry.name);
        } else if (child.type == FILE_TYPE_FILE) {
            log_debug("FS", "[FILE] %s", entry.name);
        }
    }

    return used;
}

bool FS_WriteFile(uint32_t inode_num, const void* data, uint32_t size) {
    if (size > FS_DIRECT_BLOCKS * FS_BLOCK_SIZE)
        return false;

    if (size > 0 && !data)
        return false;

    Inode inode;

    if (!FS_ReadInode(inode_num, &inode))
        return false;

    if (inode.type != FILE_TYPE_FILE)
        return false;

    uint32_t required_blocks =
        (size + FS_BLOCK_SIZE - 1) / FS_BLOCK_SIZE;

    uint8_t block_buffer[FS_BLOCK_SIZE];

    for (uint32_t i = 0; i < required_blocks; i++) {
        if (inode.direct[i] == FS_BLOCK_NONE) {
            inode.direct[i] = FS_AllocateBlock();

            if (inode.direct[i] == FS_BLOCK_NONE)
                return false;
        }

        memset(block_buffer, 0, sizeof(block_buffer));

        uint32_t offset = i * FS_BLOCK_SIZE;
        uint32_t remaining = size - offset;
        uint32_t amount = remaining < FS_BLOCK_SIZE ? remaining : FS_BLOCK_SIZE;

        memcpy(block_buffer, (const uint8_t*)data + offset, amount);

        FS_WriteBlock(inode.direct[i], block_buffer);
    }

    for (uint32_t i = required_blocks; i < FS_DIRECT_BLOCKS; i++) {
        if (inode.direct[i] != FS_BLOCK_NONE) {
            FS_FreeBlock(inode.direct[i]);
            inode.direct[i] = FS_BLOCK_NONE;
        }
    }

    inode.size = size;

    return FS_WriteInode(inode_num, &inode);
}

bool FS_ReadFile(uint32_t inode_num, void* buffer, uint32_t buffer_size, uint32_t* bytes_read) {
    if (!buffer || !bytes_read)
        return false;

    *bytes_read = 0;

    Inode inode;

    if (!FS_ReadInode(inode_num, &inode))
        return false;

    if (inode.type != FILE_TYPE_FILE)
        return false;

    uint32_t amount_to_read =
        inode.size < buffer_size ? inode.size : buffer_size;

    uint8_t block_buffer[FS_BLOCK_SIZE];

    while (*bytes_read < amount_to_read) {
        uint32_t block_index = *bytes_read / FS_BLOCK_SIZE;
        uint32_t block_offset = *bytes_read % FS_BLOCK_SIZE;

        if (block_index >= FS_DIRECT_BLOCKS)
            return false;

        uint32_t block = inode.direct[block_index];

        if (block == FS_BLOCK_NONE)
            return false;

        FS_ReadBlock(block, block_buffer);

        uint32_t amount = FS_BLOCK_SIZE - block_offset;

        if (amount > amount_to_read - *bytes_read)
            amount = amount_to_read - *bytes_read;

        memcpy((uint8_t*)buffer + *bytes_read, block_buffer + block_offset, amount);

        *bytes_read += amount;
    }

    return true;
}

bool FS_ReadFileAt(uint32_t inode_num, uint32_t offset, void* buffer, uint32_t size, uint32_t* bytes_read) {
    if (!bytes_read) return false;
    *bytes_read = 0;

    if (size > 0 && !buffer) return false;

    Inode inode;
    if (!FS_ReadInode(inode_num, &inode))
        return false;

    if (inode.type != FILE_TYPE_FILE)
        return false;

    if (offset > inode.size)
        return false;

    if (size == 0 || offset == inode.size)
        return true;

    uint32_t remaining = inode.size - offset;

    if (remaining > size)
        remaining = size;

    uint8_t block_buffer[FS_BLOCK_SIZE];

    while (remaining > 0) {
        uint32_t block_index = offset / FS_BLOCK_SIZE;
        uint32_t block_offset = offset % FS_BLOCK_SIZE;

        if (block_index >= FS_DIRECT_BLOCKS)
            return false;

        uint32_t block = inode.direct[block_index];

        if (block == FS_BLOCK_NONE)
            return false;

        FS_ReadBlock(block, block_buffer);

        uint32_t amount = FS_BLOCK_SIZE - block_offset;

        if (amount > remaining)
            amount = remaining;

        memcpy((uint8_t*)buffer + *bytes_read, block_buffer + block_offset, amount);

        offset += amount;
        remaining -= amount;
        *bytes_read += amount;
    }

    return true;
}

bool FS_AppendFile(uint32_t inode_num, const void* data, uint32_t size) {
    if (size == 0)
        return true;

    if (!data)
        return false;

    Inode inode;

    if (!FS_ReadInode(inode_num, &inode))
        return false;

    if (inode.type != FILE_TYPE_FILE)
        return false;

    uint32_t old_size = inode.size;

    if (size > FS_DIRECT_BLOCKS * FS_BLOCK_SIZE - old_size)
        return false;

    uint32_t new_size = old_size + size;

    uint8_t file_buffer[FS_DIRECT_BLOCKS * FS_BLOCK_SIZE];

    uint32_t bytes_read;

    if (!FS_ReadFile(inode_num, file_buffer, old_size, &bytes_read))
        return false;

    if (bytes_read != old_size)
        return false;

    memcpy(file_buffer + old_size, data, size);

    return FS_WriteFile(inode_num, file_buffer, new_size);
}

bool FS_DeleteFile(uint32_t parent_num, const char* name) {
    uint32_t inode_num = FS_DirLookup(parent_num, name);

    if (inode_num == FS_INODE_NONE)
        return false;

    Inode inode;

    if (!FS_ReadInode(inode_num, &inode))
        return false;

    if (inode.type != FILE_TYPE_FILE)
        return false;

    if (!FS_DirRemoveEntry(parent_num, name))
        return false;

    for (uint32_t i = 0; i < FS_DIRECT_BLOCKS; i++) {
        if (inode.direct[i] != FS_BLOCK_NONE) {
            FS_FreeBlock(inode.direct[i]);
        }
    }

    return FS_FreeInode(inode_num);
}

bool FS_DirRemoveEntry(uint32_t parent_num, const char* name) {
    if (!name || strlen(name) == 0)
        return false;

    Inode parent;

    if (!FS_ReadInode(parent_num, &parent))
        return false;

    if (parent.type != FILE_TYPE_DIR)
        return false;

    uint32_t target_inode = FS_DirLookup(parent_num, name);

    if (target_inode == FS_INODE_NONE)
        return false;

    uint32_t last_index = parent.size - 1;

    for (uint32_t i = 0; i < parent.size; i++) {
        uint32_t block_index = i / FS_ENTRIES_PER_BLOCK;
        uint32_t entry_index = i % FS_ENTRIES_PER_BLOCK;

        uint32_t block = parent.direct[block_index];

        uint8_t buffer[FS_BLOCK_SIZE];
        FS_ReadBlock(block, buffer);

        DirectoryEntry entry;
        memcpy(&entry,
               buffer + entry_index * sizeof(DirectoryEntry),
               sizeof(DirectoryEntry));

        if (entry.inode != target_inode ||
            strncmp(entry.name, name, FS_NAME_MAX) != 0)
            continue;

        if (i != last_index) {
            uint32_t last_block_index =
                last_index / FS_ENTRIES_PER_BLOCK;

            uint32_t last_entry_index =
                last_index % FS_ENTRIES_PER_BLOCK;

            uint32_t last_block = parent.direct[last_block_index];

            uint8_t last_buffer[FS_BLOCK_SIZE];
            FS_ReadBlock(last_block, last_buffer);

            DirectoryEntry last_entry;

            memcpy(&last_entry,
                   last_buffer + last_entry_index * sizeof(DirectoryEntry),
                   sizeof(DirectoryEntry));

            memcpy(buffer + entry_index * sizeof(DirectoryEntry),
                   &last_entry, sizeof(DirectoryEntry));

            FS_WriteBlock(block, buffer);
        }

        parent.size--;

        return FS_WriteInode(parent_num, &parent);
    }

    return false;
}

bool FS_ChangeDirectory(const char* path) {
    uint32_t inode_num = FS_ResolvePath(path);

    if (inode_num == FS_INODE_NONE)
        return false;

    Inode inode;

    if (!FS_ReadInode(inode_num, &inode))
        return false;

    if (inode.type != FILE_TYPE_DIR)
        return false;

    g_CurrentDirectory = inode_num;
    return true;
}

uint32_t FS_ResolvePath(const char* path) {
    if (!path || path[0] == '\0')
        return FS_INODE_NONE;

    uint32_t current = (path[0] == '/') ? FS_ROOT : g_CurrentDirectory;

    uint32_t pos = 0;

    while (path[pos] != '\0') {
        while (path[pos] == '/')
            pos++;

        if (path[pos] == '\0')
            break;

        char component[FS_NAME_MAX];
        uint32_t len = 0;

        while (path[pos] != '\0' && path[pos] != '/') {
            if (len >= FS_NAME_MAX - 1)
                return FS_INODE_NONE;

            component[len++] = path[pos++];
        }

        component[len] = '\0';

        Inode dir;

        if (!FS_ReadInode(current, &dir))
            return FS_INODE_NONE;

        if (dir.type != FILE_TYPE_DIR)
            return FS_INODE_NONE;

        current = FS_DirLookup(current, component);

        if (current == FS_INODE_NONE)
            return FS_INODE_NONE;
    }

    return current;
}

uint32_t FS_GetCurrentDirectory() {
    return g_CurrentDirectory;
}

bool FS_GetCurrentPath(char* buffer, uint32_t buffer_size) {
    if (!buffer || buffer_size == 0)
        return false;

    char names[32][FS_NAME_MAX] = {0};
    uint32_t depth = 0;

    uint32_t current = FS_GetCurrentDirectory();

    while (current != FS_ROOT) {
        if (depth >= 32)
            return false;

        Inode current_inode;

        if (!FS_ReadInode(current, &current_inode))
            return false;

        if (current_inode.type != FILE_TYPE_DIR)
            return false;

        uint32_t parent = FS_DirLookup(current, "..");

        if (parent == FS_INODE_NONE || parent == current)
            return false;

        Inode parent_inode;

        if (!FS_ReadInode(parent, &parent_inode))
            return false;

        bool found = false;

        for (uint32_t i = 0; i < parent_inode.size; i++) {
            uint32_t block_index =
                i / (FS_BLOCK_SIZE / sizeof(DirectoryEntry));

            uint32_t entry_index =
                i % (FS_BLOCK_SIZE / sizeof(DirectoryEntry));

            if (block_index >= FS_DIRECT_BLOCKS)
                return false;

            uint32_t block = parent_inode.direct[block_index];

            if (block == FS_BLOCK_NONE)
                return false;

            uint8_t block_buffer[FS_BLOCK_SIZE];
            FS_ReadBlock(block, block_buffer);

            DirectoryEntry* entry = (DirectoryEntry*)(
                block_buffer + entry_index * sizeof(DirectoryEntry)
            );

            if (entry->inode == current &&
                strncmp(entry->name, ".", FS_NAME_MAX) != 0 &&
                strncmp(entry->name, "..", FS_NAME_MAX) != 0) {

                strncpy(names[depth], entry->name, FS_NAME_MAX);
                names[depth][FS_NAME_MAX - 1] = '\0';

                found = true;
                break;
            }
        }

        if (!found)
            return false;

        depth++;
        current = parent;
    }
    
    uint32_t pos = 0;

    if (buffer_size < 2)
        return false;

    buffer[pos++] = '/';

    for (int i = (int)depth - 1; i >= 0; i--) {
        uint32_t len = strlen(names[i]);

        if (pos + len + (i > 0 ? 1 : 0) >= buffer_size)
            return false;

        memcpy(buffer + pos, names[i], len);
        pos += len;

        if (i > 0)
            buffer[pos++] = '/';
    }

    buffer[pos] = '\0';

    return true;
}

bool FS_DeleteDirectory(uint32_t parent_num, const char* name) {
    uint32_t inode_num = FS_DirLookup(parent_num, name);

    if (inode_num == FS_INODE_NONE) {
        log_err("FS", "Directory not found: %s", name);
        return false;
    }

    if (inode_num == 0)
        return false;

    Inode inode;

    if (!FS_ReadInode(inode_num, &inode))
        return false;

    if (inode.type != FILE_TYPE_DIR)
        return false;

    if (inode.size > 2) {
        log_err("FS", "Directory is not empty: %s", name);
        return false;
    }

    if (!FS_DirRemoveEntry(parent_num, name))
        return false;

    for (uint32_t i = 0; i < FS_DIRECT_BLOCKS; i++) {
        if (inode.direct[i] != FS_BLOCK_NONE) {
            if (!FS_FreeBlock(inode.direct[i])) {
                log_err("FS", "Failed to free directory block");
                return false;
            }
        }
    }

    if (!FS_FreeInode(inode_num)) {
        log_err("FS", "Failed to free directory inode");
        return false;
    }

    return true;
}
