/* File storage optimizer: a 96-block, four-platter disk simulator. */
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PLATTERS 4
#define COLUMNS 24
#define BLOCKS (PLATTERS * COLUMNS)
#define BLOCK_SIZE 256
#define MAX_FILES 8
#define MAX_DATA_BLOCKS 94
#define NAME_OFFSET 96
#define NAME_CAPACITY (BLOCK_SIZE - NAME_OFFSET)

/* Superblock: byte 0 is 1; byte 1 + n is the allocation state of block n.
 * Inode: byte 0 is the file ID; byte 1 is the number of data blocks;
 * bytes 2..95 contain their block numbers; bytes 96..255 hold the name. */
typedef struct {
    unsigned char disk[BLOCKS][BLOCK_SIZE];
    int inodes[MAX_FILES]; /* inode block for IDs 2..9, or -1 */
} FileSystem;

static void initialize(FileSystem *fs)
{
    int i;
    memset(fs, 0, sizeof(*fs));
    fs->disk[0][0] = 1;
    fs->disk[0][1] = 1;
    for (i = 0; i < MAX_FILES; ++i) fs->inodes[i] = -1;
}

static int find_file(const FileSystem *fs, const char *name)
{
    int i;
    for (i = 0; i < MAX_FILES; ++i)
        if (fs->inodes[i] >= 0 &&
            strcmp((const char *)&fs->disk[fs->inodes[i]][NAME_OFFSET], name) == 0)
            return i;
    return -1;
}

static int free_count(const FileSystem *fs)
{
    int i, count = 0;
    for (i = 1; i < BLOCKS; ++i) count += fs->disk[0][1 + i] == 0;
    return count;
}

static int column_free(const FileSystem *fs, int column)
{
    int p, count = 0;
    for (p = 0; p < PLATTERS; ++p) {
        int block = p * COLUMNS + column;
        if (!fs->disk[0][1 + block]) ++count;
    }
    return count;
}

/* Prefer a column that can fit as much of a new file as possible. */
static int starting_column(const FileSystem *fs, int count)
{
    int column, best = 0, best_free = -1;
    int wanted = count < PLATTERS ? count : PLATTERS;
    for (column = 0; column < COLUMNS; ++column) {
        int available = column_free(fs, column);
        if (available >= wanted) return column;
        if (available > best_free) { best = column; best_free = available; }
    }
    return best;
}

/* Scan down each column, then advance through columns, wrapping if needed. */
static int allocate_block(FileSystem *fs, int column, int id)
{
    int c, p;
    for (c = 0; c < COLUMNS; ++c) {
        int current = (column + c) % COLUMNS;
        for (p = 0; p < PLATTERS; ++p) {
            int block = p * COLUMNS + current;
            if (!fs->disk[0][1 + block]) {
                memset(fs->disk[block], 0, BLOCK_SIZE);
                fs->disk[block][0] = (unsigned char)id;
                fs->disk[0][1 + block] = 1;
                return block;
            }
        }
    }
    return -1;
}

static void free_block(FileSystem *fs, int block)
{
    memset(fs->disk[block], 0, BLOCK_SIZE);
    fs->disk[0][1 + block] = 0;
}

static const char *create_file(FileSystem *fs, const char *name, long count)
{
    int slot, inode, column, i;
    unsigned char *metadata;
    if (find_file(fs, name) >= 0) return "file already exists";
    if (strlen(name) >= NAME_CAPACITY) return "filename is too long";
    if (count < 1 || count > BLOCKS - 1) return "invalid file size";
    for (slot = 0; slot < MAX_FILES && fs->inodes[slot] >= 0; ++slot) {}
    if (slot == MAX_FILES) return "maximum number of files reached";
    if (count > free_count(fs)) return "not enough free blocks";
    column = starting_column(fs, (int)count);
    inode = allocate_block(fs, column, slot + 2);
    fs->inodes[slot] = inode;
    metadata = fs->disk[inode];
    memcpy(metadata + NAME_OFFSET, name, strlen(name) + 1);
    for (i = 0; i < count - 1; ++i) {
        int block = allocate_block(fs, column, slot + 2);
        metadata[2 + i] = (unsigned char)block;
        column = block % COLUMNS;
    }
    metadata[1] = (unsigned char)(count - 1);
    return NULL;
}

static const char *add_blocks(FileSystem *fs, const char *name, long count)
{
    int slot = find_file(fs, name), i, column;
    unsigned char *inode;
    if (slot < 0) return "file does not exist";
    if (count < 0) return "invalid block count";
    inode = fs->disk[fs->inodes[slot]];
    if (count > MAX_DATA_BLOCKS - inode[1]) return "file exceeds disk capacity";
    if (count > free_count(fs)) return "not enough free blocks";
    column = inode[1] ? inode[1 + inode[1]] % COLUMNS : fs->inodes[slot] % COLUMNS;
    for (i = 0; i < count; ++i) {
        int block = allocate_block(fs, column, slot + 2);
        inode[2 + inode[1]] = (unsigned char)block;
        ++inode[1];
        column = block % COLUMNS;
    }
    return NULL;
}

static const char *remove_blocks(FileSystem *fs, const char *name, long count)
{
    int slot = find_file(fs, name);
    unsigned char *inode;
    if (slot < 0) return "file does not exist";
    inode = fs->disk[fs->inodes[slot]];
    if (count < 0 || count > inode[1]) return "cannot remove more data blocks than the file contains";
    while (count-- > 0) {
        int index = 1 + inode[1];
        free_block(fs, inode[index]);
        inode[index] = 0;
        --inode[1];
    }
    return NULL;
}

static const char *delete_file(FileSystem *fs, const char *name)
{
    int slot = find_file(fs, name), inode_block;
    unsigned char *inode;
    if (slot < 0) return "file does not exist";
    inode_block = fs->inodes[slot];
    inode = fs->disk[inode_block];
    while (inode[1]) {
        free_block(fs, inode[1 + inode[1]]);
        --inode[1];
    }
    free_block(fs, inode_block);
    fs->inodes[slot] = -1;
    return NULL;
}

static int run_input(int number, int required)
{
    char input_name[32], output_name[32], line[1024];
    FILE *input, *output;
    FileSystem fs;
    unsigned long line_number = 0;
    int errors = 0;
    snprintf(input_name, sizeof input_name, "input_%d.txt", number);
    snprintf(output_name, sizeof output_name, "step_%d.bin", number);
    input = fopen(input_name, "r");
    if (!input) {
        if (required || errno != ENOENT) {
            fprintf(stderr, "%s: %s\n", input_name, strerror(errno));
            return -1;
        }
        return 0;
    }
    initialize(&fs);
    while (fgets(line, sizeof line, input)) {
        char command[32], name[NAME_CAPACITY], extra[2], *p = line;
        long count;
        int fields;
        const char *error = NULL;
        ++line_number;
        if (!strchr(line, '\n') && !feof(input)) {
            int ch;
            while ((ch = fgetc(input)) != '\n' && ch != EOF) {}
            fprintf(stderr, "%s:%lu: line too long\n", input_name, line_number);
            errors = 1;
            continue;
        }
        while (isspace((unsigned char)*p)) ++p;
        if (!*p) continue;
        /* The fourth conversion detects extra tokens. Numeric parsing uses
         * strtol below to reject overflow and malformed counts reliably. */
        {
            char value[64];
            fields = sscanf(p, "%31s %159s %63s %1s", command, name, value, extra);
            if (fields < 2 || fields == 4) error = "invalid command syntax";
            else if (strcmp(command, "DELETE") == 0) {
                if (fields != 2) error = "DELETE takes one argument";
                else error = delete_file(&fs, name);
            } else if (strcmp(command, "CREATE") == 0 || strcmp(command, "ADD") == 0 || strcmp(command, "REMOVE") == 0) {
                char *end;
                if (fields != 3) error = "command requires a block count";
                else {
                    errno = 0;
                    count = strtol(value, &end, 10);
                    if (errno || *end || end == value) error = "invalid block count";
                    else if (strcmp(command, "CREATE") == 0) error = create_file(&fs, name, count);
                    else if (strcmp(command, "ADD") == 0) error = add_blocks(&fs, name, count);
                    else error = remove_blocks(&fs, name, count);
                }
            } else error = "unknown command";
        }
        if (error) {
            fprintf(stderr, "%s:%lu: %s\n", input_name, line_number, error);
            errors = 1;
        }
    }
    if (ferror(input)) { fprintf(stderr, "%s: read error\n", input_name); errors = 1; }
    if (fclose(input) != 0) { fprintf(stderr, "%s: close error\n", input_name); errors = 1; }
    if (errors) return -1;
    output = fopen(output_name, "wb");
    if (!output) { fprintf(stderr, "%s: %s\n", output_name, strerror(errno)); return -1; }
    if (fwrite(fs.disk, 1, sizeof fs.disk, output) != sizeof fs.disk) {
        fprintf(stderr, "%s: write error\n", output_name);
        fclose(output);
        return -1;
    }
    if (fclose(output) != 0) { fprintf(stderr, "%s: close error\n", output_name); return -1; }
    printf("%s -> %s\n", input_name, output_name);
    return 1;
}

int main(int argc, char **argv)
{
    int i, result, found = 0, failed = 0;
    if (argc == 2) {
        /* Accept only the assignment's exact input filenames. */
        if (strlen(argv[1]) != 11 || strncmp(argv[1], "input_", 6) != 0 ||
            argv[1][6] < '0' || argv[1][6] > '9' || strcmp(argv[1] + 7, ".txt") != 0) {
            fprintf(stderr, "Usage: %s [input_0.txt ... input_9.txt (one file)]\n", argv[0]);
            return 1;
        }
        return run_input(argv[1][6] - '0', 1) < 0 ? 1 : 0;
    }
    if (argc != 1) { fprintf(stderr, "Usage: %s [input_X.txt]\n", argv[0]); return 1; }
    for (i = 0; i < 10; ++i) {
        result = run_input(i, 0);
        if (result > 0) found = 1;
        if (result < 0) failed = 1;
    }
    if (!found && !failed) { fprintf(stderr, "No input_0.txt through input_9.txt files found.\n"); return 1; }
    return failed ? 1 : 0;
}
