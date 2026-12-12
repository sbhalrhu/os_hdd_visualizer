# File storage optimizer

Build with `make`. Place `input_0.txt` through `input_9.txt` in the current directory and run `./filestorageoptimizer`. The program processes each input file it finds, producing the corresponding `step_X.bin`. To process just one file, run for example `./filestorageoptimizer input_0.txt`. Run `make clean` to remove the executable.

Each input is treated as a separate workload on a newly initialized disk. The assignment does not explicitly state whether the numbered inputs are independent or cumulative; this implementation assumes they are independent. Blank lines are allowed. Commands have the forms `CREATE name count`, `ADD name count`, `REMOVE name count`, and `DELETE name`. Names contain no whitespace and can be at most 159 bytes. CREATE's count includes the inode. ADD and REMOVE count data blocks, and REMOVE must leave the inode in place; use DELETE to remove the entire file. Invalid commands report their input line and cause that input to fail without writing a new output image. Other numbered inputs are still processed. A previously existing output for a failed input is left untouched.

Each image contains 96 blocks of 256 bytes in platter-major order. For a zero-based platter, track, and sector, the block number is `platter * 24 + track * 8 + sector`. Blocks are allocated vertically down a column before advancing to the next column, skipping occupied blocks. CREATE starts at the first column with enough free blocks to hold up to four of its blocks; if no such column exists, it starts at the column with the most free blocks. ADD starts at the column of the file's last data block (or its inode if it has no data blocks). Both scans wrap around the disk as necessary.

Disk metadata uses byte offsets:

- Superblock block 0: byte 0 is 1; bytes 1–96 are allocation flags for blocks 0–95 (1 means used, 0 means free).
- Each inode: byte 0 is its file ID (2–9), byte 1 is its data-block count, bytes 2–95 list the data-block numbers, and bytes 96–255 hold the null-terminated filename.
- Each data block starts with its file ID. A free block is all zeroes.

The inode's data-block list and the superblock allocation flags are maintained as files are changed. IDs are reused after deletion. Commands that cannot be completed, including operations on missing files and allocations exceeding available space, leave that operation unapplied.
