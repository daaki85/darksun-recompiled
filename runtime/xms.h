/* The XMS pool's size: it lies just past the guest's memory, in the same allocation (main.c's
 * cpu_alloc_mem; bios.c's XMS driver carves its blocks from it). */
#define XMS_KB (16 * 1024)
