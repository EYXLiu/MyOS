
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define FS_MAGIC 0x0660D

#define FS_BLOCK_SIZE 512
#define FS_TOTAL_BLOCKS 32768

#define FS_BAT_BLOCKS 8
#define FS_INODE_BLOCKS 128

#define FS_SUPERBLOCK_LBA 0
#define FS_BAT_LBA 1
#define FS_INODE_LBA 9
#define FS_DATA_LBA 137

#define FS_DIRECT_BLOCKS 12
#define FS_BLOCK_NONE 0xFFFFFFFF
#define FS_INODE_NONE 0xFFFFFFFF

#define FS_NAME_MAX 32
#define FS_INODES_PER_BLOCK 8
#define FS_ENTRIES_PER_BLOCK 14
#define FS_MAX_FILE_SIZE (FS_DIRECT_BLOCKS * FS_BLOCK_SIZE)

#define FILE_TYPE_NONE 0
#define FILE_TYPE_FILE 1
#define FILE_TYPE_DIR 2

#define FS_MAX_INODES (FS_INODE_BLOCKS * FS_INODES_PER_BLOCK)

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
} __attribute__((packed)) Inode;

typedef struct {
    uint32_t inode;
    char name[FS_NAME_MAX];
} __attribute__((packed)) DirectoryEntry;

static uint8_t bat[FS_BAT_BLOCKS * FS_BLOCK_SIZE];
static Inode inodes[FS_MAX_INODES];

static uint32_t allocate_block(void) {
    for (uint32_t i = FS_DATA_LBA; i < FS_TOTAL_BLOCKS; i++) {
        if (!(bat[i / 8] & (1 << (i % 8)))) {
            bat[i / 8] |= (1 << (i % 8));
            return i;
        }
    }

    return FS_BLOCK_NONE;
}

static void write_block(FILE* f, uint32_t block, const void* data) {
    fseek(f, (long)block * FS_BLOCK_SIZE, SEEK_SET);
    fwrite(data, 1, FS_BLOCK_SIZE, f);
}

static void read_block(FILE* f, uint32_t block, void* data) {
    fseek(f, (long)block * FS_BLOCK_SIZE, SEEK_SET);
    fread(data, 1, FS_BLOCK_SIZE, f);
}

static void initialize_inode(Inode* inode, uint32_t type) {
    memset(inode, 0, sizeof(Inode));

    inode->type = type;
    inode->size = 0;
    inode->link_count = 1;

    for (uint32_t i = 0; i < FS_DIRECT_BLOCKS; i++)
        inode->direct[i] = FS_BLOCK_NONE;
}

static uint32_t allocate_inode(uint32_t type) {
    for (uint32_t i = 1; i < FS_MAX_INODES; i++) {
        if (inodes[i].type == FILE_TYPE_NONE) {
            initialize_inode(&inodes[i], type);
            return i;
        }
    }

    return FS_INODE_NONE;
}

static int add_directory_entry(
    FILE* f,
    uint32_t directory_inode,
    const char* name,
    uint32_t target_inode
) {
    if (directory_inode >= FS_MAX_INODES)
        return 0;

    Inode* dir = &inodes[directory_inode];

    if (dir->type != FILE_TYPE_DIR)
        return 0;

    if (!name || strlen(name) == 0 || strlen(name) >= FS_NAME_MAX)
        return 0;

    uint32_t index = dir->size;
    uint32_t block_index = index / FS_ENTRIES_PER_BLOCK;
    uint32_t entry_index = index % FS_ENTRIES_PER_BLOCK;

    if (block_index >= FS_DIRECT_BLOCKS)
        return 0;

    if (dir->direct[block_index] == FS_BLOCK_NONE) {
        uint32_t block = allocate_block();

        if (block == FS_BLOCK_NONE)
            return 0;

        dir->direct[block_index] = block;

        uint8_t empty[FS_BLOCK_SIZE] = {0};
        write_block(f, block, empty);
    }

    uint32_t block = dir->direct[block_index];

    uint8_t buffer[FS_BLOCK_SIZE];
    read_block(f, block, buffer);

    DirectoryEntry entry = {0};
    entry.inode = target_inode;
    strcpy(entry.name, name);

    memcpy(
        buffer + entry_index * sizeof(DirectoryEntry),
        &entry,
        sizeof(DirectoryEntry)
    );

    write_block(f, block, buffer);

    dir->size++;

    return 1;
}

static int save_file(FILE* image, const char* path) {
    FILE* source = fopen(path, "rb");

    if (!source) {
        printf("Failed to open %s\n", path);
        return 0;
    }

    fseek(source, 0, SEEK_END);
    long file_size = ftell(source);
    fseek(source, 0, SEEK_SET);

    if (file_size < 0 || file_size > FS_MAX_FILE_SIZE) {
        printf("File too large: %s (maximum %u bytes)\n",
               path, FS_MAX_FILE_SIZE);
        fclose(source);
        return 0;
    }

    const char* name = strrchr(path, '/');
    name = name ? name + 1 : path;

    if (strlen(name) == 0 || strlen(name) >= FS_NAME_MAX ||
        strcmp(name, ".") == 0 || strcmp(name, "..") == 0) {
        printf("Invalid filename: %s\n", path);
        fclose(source);
        return 0;
    }

    Inode* root = &inodes[0];

    for (uint32_t i = 0; i < root->size; i++) {
        uint32_t block_index = i / FS_ENTRIES_PER_BLOCK;
        uint32_t entry_index = i % FS_ENTRIES_PER_BLOCK;

        uint8_t buffer[FS_BLOCK_SIZE];
        read_block(image, root->direct[block_index], buffer);

        DirectoryEntry entry;
        memcpy(
            &entry,
            buffer + entry_index * sizeof(DirectoryEntry),
            sizeof(DirectoryEntry)
        );

        if (strcmp(entry.name, name) == 0) {
            printf("Duplicate filename: %s\n", name);
            fclose(source);
            return 0;
        }
    }

    uint32_t inode_num = allocate_inode(FILE_TYPE_FILE);

    if (inode_num == FS_INODE_NONE) {
        printf("No free inodes!\n");
        fclose(source);
        return 0;
    }

    Inode* inode = &inodes[inode_num];
    inode->size = (uint32_t)file_size;

    uint32_t remaining = (uint32_t)file_size;

    for (uint32_t i = 0; remaining > 0; i++) {
        uint32_t block = allocate_block();

        if (block == FS_BLOCK_NONE) {
            printf("No free blocks for %s!\n", path);
            fclose(source);
            return 0;
        }

        uint8_t buffer[FS_BLOCK_SIZE] = {0};

        uint32_t amount = remaining > FS_BLOCK_SIZE
            ? FS_BLOCK_SIZE
            : remaining;

        if (fread(buffer, 1, amount, source) != amount) {
            printf("Failed to read %s\n", path);
            fclose(source);
            return 0;
        }

        inode->direct[i] = block;
        write_block(image, block, buffer);

        remaining -= amount;
    }

    fclose(source);

    if (!add_directory_entry(image, 0, name, inode_num)) {
        printf("Failed to add directory entry for %s\n", name);
        return 0;
    }

    printf("Added: %s (inode %u, %ld bytes)\n",
           name, inode_num, file_size);

    return 1;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printf("Usage: mkfs image.img file1 [file2 ...]\n");
        return 1;
    }

    FILE* image = fopen(argv[1], "wb+");

    if (!image) {
        printf("Failed to create image\n");
        return 1;
    }

    // Initialize all inodes as unused
    memset(inodes, 0, sizeof(inodes));

    // Initialize BAT and reserve filesystem metadata blocks
    memset(bat, 0, sizeof(bat));

    for (uint32_t i = 0; i < FS_DATA_LBA; i++)
        bat[i / 8] |= (1 << (i % 8));

    // Write a zero-filled disk image
    uint8_t zero[FS_BLOCK_SIZE] = {0};

    for (uint32_t i = 0; i < FS_TOTAL_BLOCKS; i++)
        write_block(image, i, zero);

    // Create root inode
    initialize_inode(&inodes[0], FILE_TYPE_DIR);

    // Root directory contains "." and ".."
    if (!add_directory_entry(image, 0, ".", 0) ||
        !add_directory_entry(image, 0, "..", 0)) {
        printf("Failed to initialize root directory\n");
        fclose(image);
        return 1;
    }

    // Import files
    for (int i = 2; i < argc; i++) {
        if (!save_file(image, argv[i])) {
            printf("Failed to import %s\n", argv[i]);
            fclose(image);
            return 1;
        }
    }

    // Write inode table
    for (uint32_t i = 0; i < FS_INODE_BLOCKS; i++) {
        uint8_t buffer[FS_BLOCK_SIZE];

        memcpy(
            buffer,
            &inodes[i * FS_INODES_PER_BLOCK],
            FS_BLOCK_SIZE
        );

        write_block(image, FS_INODE_LBA + i, buffer);
    }

    // Write BAT
    for (uint32_t i = 0; i < FS_BAT_BLOCKS; i++)
        write_block(image, FS_BAT_LBA + i, bat + i * FS_BLOCK_SIZE);

    // Write superblock
    Superblock sb = {0};

    sb.magic = FS_MAGIC;
    sb.total_blocks = FS_TOTAL_BLOCKS;
    sb.bat_start_block = FS_BAT_LBA;
    sb.bat_block_count = FS_BAT_BLOCKS;
    sb.inode_start_block = FS_INODE_LBA;
    sb.inode_block_count = FS_INODE_BLOCKS;
    sb.root_inode = 0;

    uint8_t superblock_buffer[FS_BLOCK_SIZE] = {0};
    memcpy(superblock_buffer, &sb, sizeof(sb));

    write_block(image, FS_SUPERBLOCK_LBA, superblock_buffer);

    uint32_t used = 0;

    for (uint32_t i = 0; i < FS_TOTAL_BLOCKS; i++) {
        if (bat[i / 8] & (1 << (i % 8)))
            used++;
    }

    printf("\nFilesystem created successfully!\n");
    printf("Used blocks: %u\n", used);
    printf("Free blocks: %u\n", FS_TOTAL_BLOCKS - used);
    printf("Used space: %u bytes\n", used * FS_BLOCK_SIZE);

    fclose(image);
    return 0;
}
