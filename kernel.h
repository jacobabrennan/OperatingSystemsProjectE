

/*== Kernel ==================================================================*/

/*-- Attribution -------------------------------*/
/*
    All work by Jacob A Brennan
    Based on assignments by Dr. Margaret Black
*/

/*-- Include Guard (open) ----------------------*/
#ifndef OS_KERNEL
#define OS_KERNEL

/*-- Constants ---------------------------------*/
/* System Calls */
#define SYSCALL_STRING_PRINT 0
#define SYSCALL_STRING_READ 1
#define SYSCALL_SECTOR_READ 2
#define SYSCALL_FILE_READ 3
#define SYSCALL_EXECUTE 4
#define SYSCALL_TERMINATE 5
#define SYSCALL_SECTOR_WRITE 6
#define SYSCALL_FILE_DELETE 7
#define SYSCALL_FILE_WRITE 8
#define SYSCALL_PROCESS_KILL 9
#define SYSCALL_PROCESS_WAIT 10
#define PROCCES_ID_FAILURE -1
/* Hard Drive magic numbers */
#define HD_SECTOR_SIZE 512
/* File System */
#define FILE_SYSTEM_SECTOR_BOOT 0
#define FILE_SYSTEM_SECTOR_MAP 1
#define FILE_SYSTEM_SECTOR_DIRECTORY 2
#define FILE_SYSTEM_SECTOR_KERNEL 3
#define FILE_SYSTEM_MAP_INDEX_START 3
#define FILE_SYSTEM_DIRECTORY_ENTRY_SIZE 32
#define FILE_SYSTEM_FILE_NAME_SIZE 6
#define FILE_SYSTEM_FILE_SECTORS_MAX ((FILE_SYSTEM_DIRECTORY_ENTRY_SIZE)-(FILE_SYSTEM_FILE_NAME_SIZE))
#define FILE_SYSTEM_FILE_SIZE_MAX ((FILE_SYSTEM_FILE_SECTORS_MAX)*(HD_SECTOR_SIZE))
#define FILE_SYSTEM_DIRECTORY_MAX_ENTRIES ((HD_SECTOR_SIZE)/(FILE_SYSTEM_DIRECTORY_ENTRY_SIZE))
/* Note integer devision above. */
/* #define FILE_SYSTEM_SECTORS_MAX ((FILE_SYSTEM_DIRECTORY_MAX_ENTRIES)*(FILE_SYSTEM_FILE_SECTORS_MAX)) */
#define FILE_SYSTEM_SECTORS_MAX 0xFF

/*-- Include Guard (close) ---------------------*/
#endif
