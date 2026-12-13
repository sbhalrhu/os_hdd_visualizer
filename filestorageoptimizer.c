#include "backup_code.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


static unsigned char hdd[BLOCKCOUNT][BLOCKSIZE];
/*BLOCK STRUCTURES:
 *
 * INODE BLOCK:
 *  B0: File number (FILE1 -> FILE8)
 *  B1-96: indices of data blocks for FILEx
 *      Unused indices are 0. Block 0 cannot be a data block.
 *  B97-255: null-terminated name of file
 *
 * Superblock:
 *  B0: SUPERBLOCK (for superblock)
 *  B1-96: Free blocks
 *      Each byte is reserved for one block indexed 0-95 (total 96).
 *      1 indicates the block is free; 0 indicates it is not free.
 *  B97-104: inode block indices
 *      Each byte holds the index to an inode block.
 *      The byte within the superblock is found by adding SBOFFSET to FILEx.
 *      If the byte is 0, the inode and corresponding file do not exist.
 *  B105-255: 0
 *
 */

int init_superblock(void) {
    int block;

    //clear the disk and set the superblock indicator
    memset(hdd, 0, sizeof hdd);
    hdd[0][0] = SUPERBLOCK;
    //mark blocks 1-95 as free
    //block 0 is always occupied by the superblock
    for (block = 1; block < BLOCKCOUNT; block++) {
        hdd[0][BYTEOFFSET + block] = 1;
    }
    return 0;
}

//condition was long, abstracted it for readability
static int valid_filename(const char *filename) {
    return filename != NULL && filename[0] != '\0' &&
           strlen(filename) < NAMESIZE;
}

/*find the file number by comparing the filename stored in each inode.*/
int get_file_num(const char *filename) {
    int filenum;

    if (!valid_filename(filename)) {
        return ERROR_INVALID_ARG;
    }
    for (filenum = FILE1; filenum <= FILE8; filenum++) {
        int inode_index = hdd[0][SBOFFSET + filenum];
        if (inode_index != 0 && //meaning it is indexed (0 is superblock)
            strcmp((const char *)&hdd[inode_index][NAMEOFFSET], filename) == 0) { //if the stored name matches the argument
            return filenum;
        }
    }
    return ERROR_FILE_NOT_FOUND;
}

//self explanatory. look at superblock's free block list and count them.
static int count_free_blocks(void) {
    int block, count = 0;

    for (block = 1; block < BLOCKCOUNT; block++) {
        if (hdd[0][BYTEOFFSET + block] == 1) {
            count++;
        }
    }
    return count;
}

//self explanatory. used to ideally store files contiguously. 
static int count_free_in_column(int column) {
    int platter, count = 0;

    for (platter = 0; platter < PLATTERS; platter++) {
        int block = column + PLATTEROFFSET * platter;
        if (hdd[0][BYTEOFFSET + block] == 1) {
            count++;
        }
    }
    return count;
}

/*choose a column with space for up to four blocks of the file.
 *if no column has enough space, choose the one with the most free blocks.
 *used to contiguously allocate a file.*/
static int starting_column(int numblocks) {
    int column, best = 0, most_free = -1;
    //if < 4 blocks, only look for that amount.
    //otherwise look for an empty column to start in.
    int desired = numblocks < PLATTERS ? numblocks : PLATTERS;

    //look for best column. default is 0.
    for (column = 0; column < PLATTEROFFSET; column++) {
        int available = count_free_in_column(column);
        if (available >= desired) {
            return column;
        }
        if (available > most_free) {
            most_free = available;
            best = column;
        }
    }
    return best;
}

/*search vertically through a column, then continue to the next column.*/
static int next_free_from(int start_column) {
    int offset, platter;

    //move through all columns starting from the current one and look for the nearest free block.
    for (offset = 0; offset < PLATTEROFFSET; offset++) {
        int column = (start_column + offset) % PLATTEROFFSET;
        for (platter = 0; platter < PLATTERS; platter++) {
            int block = column + PLATTEROFFSET * platter;
            if (hdd[0][BYTEOFFSET + block] == 1) {
                return block;
            }
        }
    }
    return ERROR_HDD_FULL;
}

//special case of next_free_from used for creating files
int next_free_block(void) {
    return next_free_from(0);
}

//reset a block to 0 and mark it as free in the superblock.
int free_a_block(int blocknum) {
    if (blocknum == 0) {
        return ERROR_FILE_SYSTEM_DELETION_ATTEMPT; //attempting to delete superblock 
    }
    if (blocknum < 0 || blocknum >= BLOCKCOUNT) {
        return ERROR_INVALID_ARG;
    }
    memset(hdd[blocknum], 0, sizeof hdd[blocknum]);
    hdd[0][BYTEOFFSET + blocknum] = 1;
    return 0;
}


//mark a block as in-use in the superblock
int use_a_block(int blocknum) {
    if (blocknum <= 0 || blocknum >= BLOCKCOUNT) {
        return ERROR_INVALID_ARG;
    }
    hdd[0][BYTEOFFSET + blocknum] = 0;
    return 0;
}

/*mark a free block as belonging to a given filenum in the HDD and superblock.*/
static void allocate_block(int blocknum, int filenum) {
    memset(hdd[blocknum], 0, sizeof hdd[blocknum]);
    hdd[blocknum][0] = (unsigned char)filenum;
    use_a_block(blocknum);
}

/*filenum must be from 2-9.
 *NOTE: numblocks includes the inode. create_file stores the filename afterward.*/
int create_inode(uint8_t filenum, uint8_t numblocks) {
    int inode_index, column, i;
    int allocated[BLOCKCOUNT - 1];
    int allocated_count = 0;

    //check the file number, size, existing inode, and available space
    if (filenum < FILE1 || filenum > FILE8 || numblocks == 0 || numblocks >= BLOCKCOUNT) {
        return ERROR_INVALID_ARG;
    }
    if (hdd[0][SBOFFSET + filenum] != 0) {
        return ERROR_FILE_ALREADY_EXISTS;
    }
    if (count_free_blocks() < numblocks) {
        return ERROR_HDD_FULL;
    }

    //allocate and mark the inode before searching for data blocks
    column = starting_column(numblocks);
    inode_index = next_free_from(column);
    if (inode_index < 0) {
        return inode_index; //will retain the error code
    }
    allocate_block(inode_index, filenum);
    allocated[allocated_count++] = inode_index;
    column = inode_index % PLATTEROFFSET;

    //store the remaining block indices in the inode
    for (i = 0; i < numblocks - 1; i++) {
        int block_index = next_free_from(column);
        if (block_index < 0) {
            //undo allocations if the file can't be stored in its entirety
            while (allocated_count > 0) {
                free_a_block(allocated[--allocated_count]);
            }
            return block_index; //error 
        }
        allocate_block(block_index, filenum);
        allocated[allocated_count++] = block_index;
        hdd[inode_index][BYTEOFFSET + i] = (unsigned char)block_index;
        column = block_index % PLATTEROFFSET;
    }
    //update the superblock with the inode block index
    hdd[0][SBOFFSET + filenum] = (unsigned char)inode_index;
    return inode_index;
}

/*self-explanatory. 
 *check if file already exists,
 *otherwise allocate necessary blocks and file number*/
int create_file(const char *filename, int numblocks) {
    int filenum, inode_index, lookup;

    if (!valid_filename(filename) || numblocks < 1 || numblocks >= BLOCKCOUNT) {
        return ERROR_INVALID_ARG;
    }
    
    //check for an existing filename before assigning a new file number
    lookup = get_file_num(filename);
    if (lookup >= 2) { //if the name is already in use, error
        return ERROR_FILE_ALREADY_EXISTS;
    }
    if (lookup != ERROR_FILE_NOT_FOUND) { //this is the error we are looking for. it means we can safely assign a new filenum
        return lookup;
    }
    for (filenum = FILE1; filenum <= FILE8; filenum++) {
        if (hdd[0][SBOFFSET + filenum] == 0) {
            break;
        }
    }
    if (filenum > FILE8) {
        return ERROR_MAX_FILES_REACHED;
    }

    //create the inode and copy the filename into it
    inode_index = create_inode((uint8_t)filenum, (uint8_t)numblocks);
    if (inode_index < 0) {
        return inode_index; //error
    }
    //copy filename into inode 
    memcpy(&hdd[inode_index][NAMEOFFSET], filename, strlen(filename) + 1);
    return filenum;
}

//count data blocks assigned to a file given its inode index
static int data_block_count(int inode_index) {
    int count = 0;

    //inode stores indices of data blocks, rest of its data is 0.
    while (count < MAX_DATA_BLOCKS && hdd[inode_index][BYTEOFFSET + count] != 0) {
        count++;
    }
    return count;
}

//add numblocks blocks to an existing file
int add_blocks(const char *filename, int numblocks) {
    int filenum, inode_index, count, column, i;

    if (numblocks < 0) {
        return ERROR_INVALID_ARG;
    }
    filenum = get_file_num(filename);
    if (filenum < 0) {
        return filenum; //error
    }
    inode_index = hdd[0][SBOFFSET + filenum];
    count = data_block_count(inode_index);
    if (numblocks > MAX_DATA_BLOCKS - count || numblocks > count_free_blocks()) {
        return ERROR_HDD_FULL;
    }
    /*set the starting column. 
    *if no data blocks, use the inode block's column. 
    *otherwise use the latest data block's column.
    */
    if (count == 0) {
        column = inode_index % PLATTEROFFSET;
    }
    else {
        int last_block = hdd[inode_index][count];
        column = last_block % PLATTEROFFSET;
    }

    //allocate all necessary blocks.
    //undo if errors occur
    for (i = 0; i < numblocks; i++) {
        int block = next_free_from(column);
        if (block < 0) {
            //undo blocks allocated by this call if allocation fails
            while (i > 0) {
                int index = BYTEOFFSET + count + --i;
                free_a_block(hdd[inode_index][index]);
                hdd[inode_index][index] = 0;
            }
            return block; //error
        }
        allocate_block(block, filenum);
        hdd[inode_index][BYTEOFFSET + count + i] = (unsigned char)block;
        column = block % PLATTEROFFSET;
    }
    return 0;
}

//self explanatory. remove data blocks starting with the index at the end of the list in the inode.
int remove_blocks(const char *filename, int numblocks) {
    int filenum, inode_index, count;

    if (numblocks < 0) {
        return ERROR_INVALID_ARG;
    }
    filenum = get_file_num(filename);
    if (filenum < 0) {
        return filenum;
    }
    inode_index = hdd[0][SBOFFSET + filenum];
    count = data_block_count(inode_index);
    if (numblocks > count) {
        return ERROR_NOT_ENOUGH_BLOCKS;
    }
    //remove data blocks from the end of the inode list
    while (numblocks-- > 0) {
        int index = BYTEOFFSET + --count;
        free_a_block(hdd[inode_index][index]);
        hdd[inode_index][index] = 0;
    }
    return 0;
}

//use free_a_block function to deallocate data and inode blocks, then clear superblock's file num field.
//when the file num field is cleared, that number is open for a newly created file to be assigned to.
int delete_file(const char *filename) {
    int filenum, inode_index, count;

    filenum = get_file_num(filename);
    if (filenum < 0) {
        return filenum;
    }
    inode_index = hdd[0][SBOFFSET + filenum];
    count = data_block_count(inode_index);

    while (count > 0) {
        free_a_block(hdd[inode_index][BYTEOFFSET + --count]);
    }
    free_a_block(inode_index);
    hdd[0][SBOFFSET + filenum] = 0;
    return 0;
}


//moved block count parsing out for readability
static int parse_block_count(const char *text, int *number) {
    char *end;
    long value = strtol(text, &end, 10);

    //end == text if there was no long to convert
    if (end == text || *end != '\0' || value < 0 || value >= BLOCKCOUNT) {
        return ERROR_INVALID_ARG;
    }

    *number = (int)value;
    return 0;
}

/*



/*parse one command; blank lines are ignored and filenames cannot contain spaces.*/
static int execute_command(char *line) {

    const char *special_chars = " \t\r\n\v\f"; //anything separating characters 
    
    //use strtok to separate string using special_chars as endpoints!
    char *command = strtok(line, special_chars);
    char *filename, *number_text, *extra;
    int number;

    if (command == NULL) {
        return 0;
    }
    filename = strtok(NULL, special_chars);
    number_text = strtok(NULL, special_chars);
    extra = strtok(NULL, special_chars);
    if (filename == NULL || extra != NULL) {
        return ERROR_INVALID_ARG;
    }
    if (strcmp(command, "DELETE") == 0) {
        if (number_text == NULL) {
            return delete_file(filename);
        }
        else {
            return ERROR_INVALID_ARG;
        }
    }
    if (number_text == NULL || parse_block_count(number_text, &number) < 0) {
        return ERROR_INVALID_ARG;
    }
    if (strcmp(command, "CREATE") == 0) {
        return create_file(filename, number);
    }
    if (strcmp(command, "ADD") == 0) {
        return add_blocks(filename, number);
    }
    if (strcmp(command, "REMOVE") == 0) {
        return remove_blocks(filename, number);
    }
    return ERROR_INVALID_ARG;
}



/*process an input .txt file on a fresh disk and write its corresponding step file.
 *stop at the first error since a write failure would leave an incomplete image.
 *return 1 for success, 0 for an optional missing input, or a negative error.*/
static int process_input(int number, int required) {
    char input_name[] = "input_0.txt";
    char output_name[] = "step_0.bin";
    char line[1024];
    FILE *input, *output;
    unsigned long line_number = 0;


    if (number < 0 || number > 9) {
        printf("Invalid input number: %d\n", number);
        return -1;
    }

    //replace the '0' in each filename
    input_name[6] = '0' + number;
    output_name[5] = '0' + number;

    input = fopen(input_name, "r");

    if (input == NULL) {

        if (!required) {
            return 0;
        }
        return ERROR;
    }

    //initialize the disk and read then execute each line from the input file
    init_superblock();
    while (fgets(line, sizeof line, input) != NULL) {
        int result;
        line_number++;

        //check length
        if (strchr(line, '\n') == NULL && !feof(input)) {
            int ch = fgetc(input);
            if (ch != '\n' && ch != EOF) {
                while (ch != '\n' && ch != EOF) {
                    ch = fgetc(input);
                }
                fclose(input);
                return ERROR;
            }
        }
        result = execute_command(line);
        if (result < 0) {
            fclose(input);
            return ERROR;
        }
    }

    //check input/output errors 
    if (ferror(input)) {
        fclose(input);
        return ERROR;
    }
    if (fclose(input) != 0) {
        return ERROR;
    }

    //write every block to the output bin file
    output = fopen(output_name, "wb");
    if (output == NULL) {
        return ERROR_FILE_NOT_FOUND;
    }
    if (fwrite(hdd, 1, sizeof hdd, output) != sizeof hdd) {
        fclose(output);
        return ERROR_CLOSED_INCORRECTLY;
    }
    if (fclose(output) != 0) {
        return ERROR_CLOSED_INCORRECTLY;
    }

    return EXIT_SUCCESS;
}

//get number associated with input to use for naming the output bin.
//must be named input_X.txt
static int input_number(const char *name) {
    if (strlen(name) != 11 || strncmp(name, "input_", 6) != 0 ||
        name[6] < '0' || name[6] > '9' || strcmp(name + 7, ".txt") != 0) {
        return -1;
    }
    return name[6] - '0';
}

int main(int argc, char *argv[]) {
    int i;
    /* track if there is an input file found. */
    int found = 0;

    if (argc > 1) {
        for (i = 1; i < argc; i++) {
            if (input_number(argv[i]) < 0) {
                return ERROR_INVALID_ARG;
            }
        }
        for (i = 1; i < argc; i++) {
            if (process_input(input_number(argv[i]), 1) < 0) {
                return ERROR_INVALID_ARG;
            }
        }
        return EXIT_SUCCESS;
    }

    //without arguments, process all numbered inputs that exist
    for (i = 0; i < 10; i++) {
        int result = process_input(i, 0);
        if (result < 0) {
            return EXIT_FAILURE;
        }

        if (result > 0) {
            found = 1;
        }
    }

    if (!found) {
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
