#include <stdint.h>



#define BLOCKSIZE 256
#define BLOCKCOUNT 96
#define SECTORS 8
#define TRACKS 3
#define PLATTERS 4

#define PLATTEROFFSET (SECTORS * TRACKS) //offset to simplify vertical traversal
#define BYTEOFFSET 1 //offset to account for byte 0 being block type
#define SBOFFSET 95
#define FILENUMOFFSET 2 //file numbers start at 2. this helps with iteration
#define NAMEOFFSET 97
#define NAMESIZE 159 //use remaining 159 bytes in inode for filename, starting at byte 97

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

//ERROR CODES
#define ERROR -1
#define ERROR_INVALID_ARG -2
#define ERROR_HDD_FULL -3
#define ERROR_FILE_SYSTEM_DELETION_ATTEMPT -4
#define ERROR_MAX_FILES_REACHED -5
#define ERROR_FILE_ALREADY_EXISTS -6


int init_superblock(void);
int8_t get_file_num(char *filename);
int create_inode(uint8_t filenum, uint8_t numblocks);
int8_t next_free_block(void);
int8_t free_a_block(uint8_t blocknum);
int8_t use_a_block(uint8_t blocknum);