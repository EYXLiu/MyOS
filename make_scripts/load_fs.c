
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

    for (uint32_t i = 0; i < FS_DIRECT_BLOCKS; i++) {
        inode->direct[i] = FS_BLOCK_NONE;
    }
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

static int add_directory_entry(FILE* f, uint32_t directory_inode, const char* name, uint32_t target_inode) {
    if (directory_inode >= FS_MAX_INODES)
        return 0;

    if (target_inode >= FS_MAX_INODES)
        return 0;

    Inode* dir = &inodes[directory_inode];

    if (dir->type != FILE_TYPE_DIR)
        return 0;

    size_t name_len = strlen(name);

    if (name_len == 0 || name_len >= FS_NAME_MAX)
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
    memcpy(entry.name, name, name_len);

    memcpy(
        buffer + entry_index * sizeof(DirectoryEntry),
        &entry,
        sizeof(DirectoryEntry)
    );

    write_block(f, block, buffer);

    dir->size++;

    return 1;
}

static uint32_t create_directory(FILE* f, uint32_t parent_inode, const char* name) {
    uint32_t inode_num = allocate_inode(FILE_TYPE_DIR);

    if (inode_num == FS_INODE_NONE) {
        printf("No free inodes for directory: %s\n", name);
        return FS_INODE_NONE;
    }

    if (!add_directory_entry(f, inode_num, ".", inode_num)) {
        printf("Failed to create . entry\n");
        return FS_INODE_NONE;
    }

    if (!add_directory_entry(f, inode_num, "..", parent_inode)) {
        printf("Failed to create .. entry\n");
        return FS_INODE_NONE;
    }

    if (!add_directory_entry(f, parent_inode, name, inode_num)) {
        printf("Failed to add directory: %s\n", name);
        return FS_INODE_NONE;
    }

    return inode_num;
}

static int create_linux_directories(FILE* f) {

    uint32_t bin   = create_directory(f, 0, "bin");
    uint32_t dev   = create_directory(f, 0, "dev");
    uint32_t etc   = create_directory(f, 0, "etc");
    uint32_t home  = create_directory(f, 0, "home");
    uint32_t lib   = create_directory(f, 0, "lib");
    uint32_t tmp   = create_directory(f, 0, "tmp");
    uint32_t usr   = create_directory(f, 0, "usr");

    uint32_t dirs[] = {
        bin, dev, etc, home, lib, tmp, usr
    };

    for (size_t i = 0; i < sizeof(dirs) / sizeof(dirs[0]); i++) {
        if (dirs[i] == FS_INODE_NONE)
            return 0;
    }
    
    uint32_t froggo = create_directory(f, home, "froggo");

    if (froggo == FS_INODE_NONE)
        return 0;

    if (create_directory(f, froggo, "Desktop") == FS_INODE_NONE)
        return 0;

    if (create_directory(f, froggo, "Documents") == FS_INODE_NONE)
        return 0;

    if (create_directory(f, froggo, "Downloads") == FS_INODE_NONE)
        return 0;
    
    uint32_t usr_bin = create_directory(f, usr, "bin");
    uint32_t usr_lib = create_directory(f, usr, "lib");

    if (usr_bin == FS_INODE_NONE ||
        usr_lib == FS_INODE_NONE)
        return 0;

    return 1;
}

int main() {
    FILE* f = fopen("build/hdd.img", "wb+");
    if (!f) {
        printf("Failed to create f\n");
        return 1;
    }

    memset(inodes, 0, sizeof(inodes));

    memset(bat, 0, sizeof(bat));

    for (uint32_t i = 0; i < FS_DATA_LBA; i++) {
        bat[i / 8] |= (1 << (i % 8));
    }

    uint8_t zero[FS_BLOCK_SIZE] = {0};

    for (uint32_t i = 0; i < FS_TOTAL_BLOCKS; i++) {
        write_block(f, i, zero);
    }

    initialize_inode(&inodes[0], FILE_TYPE_DIR);

    if (!add_directory_entry(f, 0, ".", 0) ||
        !add_directory_entry(f, 0, "..", 0)) {

        printf("Failed to initialize root directory\n");
        fclose(f);
        return 1;
    }

    if (!create_linux_directories(f)) {
        printf("Failed to create Linux directory structure\n");
        fclose(f);
        return 1;
    }

    for (uint32_t i = 0; i < FS_INODE_BLOCKS; i++) {

        uint8_t buffer[FS_BLOCK_SIZE];

        memcpy(
            buffer,
            &inodes[i * FS_INODES_PER_BLOCK],
            FS_BLOCK_SIZE
        );

        write_block(f, FS_INODE_LBA + i, buffer);
    }

    for (uint32_t i = 0; i < FS_BAT_BLOCKS; i++) {
        write_block(
            f,
            FS_BAT_LBA + i,
            bat + i * FS_BLOCK_SIZE
        );
    }

    Superblock sb = {0};

    sb.magic = FS_MAGIC;
    sb.total_blocks = FS_TOTAL_BLOCKS;
    sb.bat_start_block = FS_BAT_LBA;
    sb.bat_block_count = FS_BAT_BLOCKS;
    sb.inode_start_block = FS_INODE_LBA;
    sb.inode_block_count = FS_INODE_BLOCKS;
    sb.root_inode = 0;

    uint8_t superblock_buffer[FS_BLOCK_SIZE] = {0};

    memcpy(
        superblock_buffer,
        &sb,
        sizeof(sb)
    );

    write_block(f, FS_SUPERBLOCK_LBA, superblock_buffer);

    uint32_t used = 0;

    for (uint32_t i = 0; i < FS_TOTAL_BLOCKS; i++) {
        if (bat[i / 8] & (1 << (i % 8))) {
            used++;
        }
    }

    printf("\n");
    printf("Filesystem created successfully!\n");
    printf("-------------------------------\n");
    printf("Total blocks: %u\n", FS_TOTAL_BLOCKS);
    printf("Used blocks:  %u\n", used);
    printf("Free blocks:  %u\n", FS_TOTAL_BLOCKS - used);
    printf("Used space:   %u bytes\n", used * FS_BLOCK_SIZE);
    printf("f size:   %u bytes\n",
           FS_TOTAL_BLOCKS * FS_BLOCK_SIZE);

    fclose(f);

    return 0;
}
