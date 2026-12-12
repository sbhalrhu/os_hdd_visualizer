
#include "filestorageoptimizer.h"
#include <string.h>
#include <stdint.h>





static unsigned char hdd[BLOCKCOUNT][BLOCKSIZE];
static unsigned char* filenum_to_filename[MAXFILES];
/*BLOCK STRUCTURES:
 *
 * INODE BLOCK:
 *  B0: File number (FILE1 -> FILE8)
 *  B1-96: indices of data blocks for FILEx
 *  B97-255: name of file.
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

int8_t get_file_num(char* filename) {
    uint8_t filenum = 0;
    uint8_t first_unassigned = 0;
    for (int i = 0; i < MAXFILES; i++)
    {
        if (filenum_to_filename[i] == NULL) {
            first_unassigned = i+2;
        }
        else if (strcmp(filenum_to_filename[i],filename) == 0) {
            filenum = i + 2;
            return filenum;
        }

    }
    //if the file name does not have a number assigned, assign one
    if (filenum == 0) {
        if (first_unassigned == 0) {
            return ERROR_HDD_FULL;
        }
        else {
            filenum = first_unassigned;
            filenum_to_filename[filenum-FILENUMOFFSET] = filename;
        }
    }
    return ERROR;

}



/*filenum must be from 2-9.
 *filenum derived after checking the filenum_to_filename array.
 *NOTE: numblocks includes inode.*/
int create_inode(uint8_t filenum, uint8_t numblocks) {

    //check if inode already exists for filenum
    int inode_index = -1;
    if (filenum <= 9 && filenum >= 2 && numblocks > 0 && numblocks < 96)
    {
        inode_index = hdd[0][SBOFFSET + filenum];
    }
    else {
        return ERROR_INVALID_ARG;
    }


    //if no inode exists for this file, index = -1
    if (inode_index == 0) 
    {
        unsigned char inode[256];
        memset(inode, 0, sizeof(inode));
        inode[0] = filenum;

        inode_index = next_free_block();

        //check that block was found successfully 
        if (inode_index == ERROR_HDD_FULL) {
            return ERROR_HDD_FULL;
        }


        hdd[inode_index][0] = filenum;  //done here to allow next_free_block to continue working.
        use_a_block(inode_index);

        int8_t dbindex = 0;
        
        //numblocks is max, accounts for inode as well
        for (int datablock = 0; datablock < numblocks-1; datablock++)
        {
            //will force an error within next_free_block function.
            //store datablock index in inode for all necessary datablocks
            dbindex = next_free_block();
            
            //check that block was found.
            //if allocation fails, undo changes to avoid a partial file
            if (dbindex == ERROR_HDD_FULL) {

                while (datablock > 0) {
                    datablock--;
                    int current_index = inode[datablock+BYTEOFFSET];
                    inode[datablock + BYTEOFFSET] = 0;
                    free_a_block(current_index);
                }
                free_a_block(inode_index);

                return ERROR_HDD_FULL;
            }

            memset(hdd[dbindex], 0, sizeof(hdd[dbindex]));
            hdd[dbindex][0] = filenum;
            use_a_block(dbindex);

            inode[datablock + BYTEOFFSET] = dbindex;
        }
        memcpy(hdd[inode_index], inode, sizeof(inode));

        //update superblock with inode block index
        hdd[0][filenum + SBOFFSET] = inode_index;

        return inode_index;

    }

    else {
        return inode_index;
    }

}

int8_t next_free_block(void) {

    int8_t next_free = -1;



//iterate through superblock's free block list. 1 = free, 0 = occupied.
    for (uint8_t sector = 0; sector < SECTORS*TRACKS; sector++) {
        for (uint8_t platter = 0; platter < PLATTERS; platter++) {
            int current_block = sector + PLATTEROFFSET*platter;
            if (hdd[0][current_block + BYTEOFFSET] == 1) {
                next_free = current_block;
                return next_free;
            }
        }
    }
    
    return ERROR_HDD_FULL;
    

}

int8_t free_a_block(uint8_t blocknum) {
    if (blocknum == 0) {
        return ERROR_FILE_SYSTEM_DELETION_ATTEMPT;
    }
    hdd[0][blocknum + BYTEOFFSET] = 1;
    memset(hdd[blocknum], 0, sizeof(hdd[blocknum]));
    return 1;
}

int8_t use_a_block(uint8_t blocknum) {
    hdd[0][blocknum + BYTEOFFSET] = 0;
    return 1;
}





int8_t create_file(char *filename, uint8_t numblocks) {
    if (strlen(filename) < NAMESIZE) {
        int filenum = 0;
        //assign filenum
        for (int i = 0; i < MAXFILES; i++) {
            //check for duplicates while storing first available filenum

            if (strcmp(filename, filenum_to_filename[i]) == 0) {
                return ERROR_FILE_ALREADY_EXISTS;

                filenum_to_filename[i] = filename;
                filenum = i + 2;
                break;
            }

        }
        if (filenum == 0) {
            return ERROR_MAX_FILES_REACHED;
        }

        int inode_index = create_inode(filenum, numblocks);
        memcpy(hdd[inode_index][NAMEOFFSET], filename, strlen(filename) +1);

        if (inode_index < 1 || inode_index > 95) {
            filenum_to_filename[filenum-2] = NULL;
            return ERROR;
        }

        return filenum;
    }

    else {
        return ERROR_INVALID_ARG;
    }

}