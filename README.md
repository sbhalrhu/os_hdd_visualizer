Sahib Bhalrhu
# File storage optimizer

To run the project, place 'input_X.txt' (where X is an integer from 0 to 9) in the current directory, build using 'make', then run using './filestorageoptimizer'. Each input file 'input_X.txt' corresponds to a binary output file 'step_X.bin', where X matches the integer in the input file's name. If there is a singular .txt file you would like to process, specify it after the command listed above.


I assumed each input was independent of the others, so each one is treated as a separate request. The commands specified in the assignment spec have the following formats, where 'name' is the file name and 'count' is a number of blocks:
    CREATE name count
    ADD name count
    REMOVE name count
    DELETE name

Names are limited to 158 characters / bytes to fill the remaining space in the inodes. Invalid commands or inputs stop processing quickly and undo any temporary changes made to avoid the existence of only partially existent files.

The HDD contains 96 blocks of 256 bytes each. The block number is interpreted as `platter * 24 + track * 8 + sector`. Blocks are allocated vertically down a column before advancing to the next column, skipping occupied blocks. CREATE starts at the first column with enough free blocks to hold up to four of its blocks; if no such column exists, it starts at the column with the most free blocks. ADD starts at the column of the file's last data block (or its inode if it has no data blocks).

Disk metadata uses byte offsets:

Superblock / block 0: 
    byte 0 is 1 (superblock identifier);
    bytes 1–96 are free block indicators for blocks 0–95 (1 means free, 0 means used),
    Bytes 97–104 store the inode block numbers for the 8 files that can be stored in the system, numbered 2–9, with 0 indicating that that specific number is unused.

Each inode: 
    byte 0 is the file number of the file it is storing information for (2–9),
        (this byte 0 notation is common for all data blocks corresponding to a file as well)
    bytes 1–96 list the indices of each data block, 
    bytes 97–255 hold the filename with a null terminating zero byte at the end.
        Unused data-block index entries are 0.
