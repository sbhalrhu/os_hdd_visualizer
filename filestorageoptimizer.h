#ifndef BACKUP_CODE_H
#define BACKUP_CODE_H

#include <stdint.h>

#define BLOCKSIZE 256
#define BLOCKCOUNT 96
#define SECTORS 8
#define TRACKS 3
#define PLATTERS 4

#define PLATTEROFFSET (SECTORS * TRACKS)
#define BYTEOFFSET 1
#define SBOFFSET 95
#define FILENUMOFFSET 2
#define NAMEOFFSET 97
#define NAMESIZE (BLOCKSIZE - NAMEOFFSET)
#define MAX_DATA_BLOCKS (BLOCKCOUNT - 2)

#define MAXFILES 8
#define FREEBLOCK 0
#define SUPERBLOCK 1
#define FILE1 2
#define FILE2 3
#define FILE3 4
#define FILE4 5
#define FILE5 6
#define FILE6 7
#define FILE7 8
#define FILE8 9

#define ERROR -1
#define ERROR_INVALID_ARG -2
#define ERROR_HDD_FULL -3
#define ERROR_FILE_SYSTEM_DELETION_ATTEMPT -4
#define ERROR_MAX_FILES_REACHED -5
#define ERROR_FILE_ALREADY_EXISTS -6
#define ERROR_FILE_NOT_FOUND -7
#define ERROR_NOT_ENOUGH_BLOCKS -8
#define ERROR_CLOSED_INCORRECTLY -9

/*
 * The disk is initialized independently for each input_X.txt.
 * Superblock: byte 0 = 1; bytes 1..96 = free flags for blocks 0..95
 * (1 means free); bytes 97..104 = inode block indices for file IDs 2..9.
 * Inode: byte 0 = file ID; bytes 1..96 = data block indices, zero-filled
 * after the last index; bytes 97..255 = null-terminated filename.
 * Block 0 is reserved, so zero safely marks an unused inode/index entry.
 *
 * Public operations return a negative ERROR_* value on failure. create_file
 * returns the new file ID; create_inode returns an inode block index;
 * get_file_num returns a file ID; other successful operations return 0.
 */
int init_superblock(void);
int get_file_num(const char *filename);
/* Low-level helper: create_file must store the filename after this succeeds. */
int create_inode(uint8_t filenum, uint8_t numblocks);
int next_free_block(void);
int free_a_block(int blocknum);
int use_a_block(int blocknum);
int create_file(const char *filename, int numblocks);
int add_blocks(const char *filename, int numblocks);
int remove_blocks(const char *filename, int numblocks);
int delete_file(const char *filename);

#endif

