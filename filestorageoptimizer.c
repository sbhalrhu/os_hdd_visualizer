
#include "filestorageoptimizer.h"
#include <string.h>
#include <stdint.h>





static unsigned char hdd[BLOCKCOUNT][BLOCKSIZE];
/*BLOCK STRUCTURES:
 *
 * INODE BLOCK:
 *  B0: File number (FILE1 -> FILE8)
 *  B1-96: indices of data blocks for FILEx
 *  B97-255: 0
 * 
 * Superblock:
 *  B0: SUPERBLOCK (for superblock)
 *  B1-96: Free blocks
 *      Each byte is reserved for one block indexed 0-95 (total 96).
 *      The byte value being >0 indicates it is free.
 *      The byte value being <=0 indicates it is NOT free.
 *  B97-104: inode block indices
 *      Each byte holds the index to an inode block.
 *      The byte within the superblock is found by adding an offset SBOFFSET to FILEx.
 *      If not populated (byte == 0), the inode does not exist.
 *          Therefore, the file corresponding to FILEx does not exist.
 *              Therefore, the number corresponding to FILEx can be assigned to a new file.
 *  B105-255: 0
 * 
 */

int init_superblock (void) {

    /* See comments below HDD declaration for superblock structure.
    *  Block 0 is always the superblock. 
    *  Set everything to 0.
    *  Superblock indicator needs to be set.
    *  Blocks 1-95 (bytes 2-96) need to be set as free.
    */
    
    unsigned char superblock[256];
    memset(superblock, 0, sizeof(superblock));
    superblock[0] = SUPERBLOCK;
    for (int freeblock = 1; freeblock < 96; freeblock++) {
        superblock[BYTEOFFSET + freeblock] = 1;
    }
    //copy superblock to block 0
    memcpy(hdd[0], superblock, sizeof(superblock));

    return 0;
}

/*filenum must be from 2-9.*/
int create_inode(char filenum, uint8_t numblocks) {

    //check if inode already exists for filenum
    unsigned char inode_index = -1;
    if (filenum <= 9 && filenum >= 2)
    {
        inode_index = hdd[0][SBOFFSET + filenum];
    }
    else {
        return ERROR_INVALID_ARG;
    }

    //if no inode exists for this file, index = -1
    if (inode_index == -1) 
    {
        unsigned char inode[256];
        memset(inode, 0, sizeof(inode));
        inode[0] = filenum;

/*
find next free block
gnonsfdng
gsnkjklbndfg
gjieirbhdgije
fjsbghsf
*/

    }

}

uint8_t next_free_block(void) {

    uint8_t next_free = -1;
    for (uint8_t block = 1; block < 96; block++) {
        if (hdd[block][0] == FREEBLOCK) {
            next_free = block;
            return next_free;
        }
    }
    if (next_free == -1) {
        return ERROR_HDD_FULL;
    }

}


