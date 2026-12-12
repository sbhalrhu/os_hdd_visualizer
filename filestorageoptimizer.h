#define BLOCKSIZE 256
#define BLOCKCOUNT 96
#define SECTORS 8
#define TRACKS 3
#define PLATTERS 4

#define PLATTEROFFSET (SECTORS * TRACKS) //offset to simplify vertical traversal
#define BYTEOFFSET 1 //offset to account for byte 0 being block type
#define SBOFFSET 95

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
