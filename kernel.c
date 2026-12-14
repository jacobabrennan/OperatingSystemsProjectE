

/*== Operating Systems Project C =============================================*/

/*-- Attribution -------------------------------*/
/*
    All work by Jacob A Brennan
    Based on assignments by Dr. Margaret Black
*/

/*-- Dependencies ------------------------------*/
#include "./kernel.h"
#include "./terminal.h"

/*-- Constants ---------------------------------*/
/* Messages */
#define MESSAGE_ERROR "Error: Malformed Interrupt\r\n"
/* Hard Drive magic numbers */
#define HD_DEVICE_NUMBER 0x80
#define HD_MODE_READ 2
#define HD_MODE_WRITE 3
/* Interrupts */
#define INTERRUPT_BIOS_IO 0x10
#define INTERRUPT_BIOS_SECTOR_ACCESS 0x13
#define INTERRUPT_BIOS_READ_KEY 0x16
#define INTERRUPT_BIOS_PRINT_CHARACTER 0xE
#define INTERRUPT_SYSCALL 0x21
/* OS Misc. Magic Numbers and strings */
#define PROCESS_TABLE_CAPACITY 8
#define PROCESS_STATUS_KILLED 0
#define PROCESS_STATUS_ACTIVE 1
#define PROCESS_STATUS_WAITING 2
#define PROGRAM_NAME_SHELL "shell"

/* "Inline Functions" */
#define PACK_BYTES(H, L) (((H)<<8)+(L))
#define PRINT_CHAR(character) interrupt(INTERRUPT_BIOS_IO, PACK_BYTES(INTERRUPT_BIOS_PRINT_CHARACTER,(character)), 0, 0, 0)

/*-- Forward Declarations ----------------------*/
/* int interrupt (int number, int AX, int BX, int CX, int DX); */
/* Process Table */
void processTableInitialize();
/* Strings */
void printString(char *);
void readString(char *);
/* Hard Drive */
void readSector(char *, int);
void writeSector(char *, int);
/* File System */
int fileSystemNameCompare(char *, char*);
void readFile(char *, char *, int *);
void deleteFile(char *);
void writeFile(char *, char *, int);
/* Program Execution */
int executeProgram(char *);
void terminate();
/* Interrupts */
void handleInterrupt21(int, int, int, int);

/*-- Program Entry Point -----------------------*/
int main(void) {
    processTableInitialize();
	makeInterrupt21();
    interrupt(INTERRUPT_SYSCALL, SYSCALL_EXECUTE, PROGRAM_NAME_SHELL, 0, 0);
    makeTimerInterrupt();
    while(1);
    return 0;
}

/*-- Process Table -----------------------------*/
int processActive[PROCESS_TABLE_CAPACITY];
int processStackPointer[PROCESS_TABLE_CAPACITY];
int processWaitingOn[PROCESS_TABLE_CAPACITY];
int currentProcess;
void processTableInitialize() {
    char index;
    currentProcess = -1;
    for(index = 0; index < PROCESS_TABLE_CAPACITY; index++) {
        processActive[index] = PROCESS_STATUS_KILLED;
        processStackPointer[index] = 0xff00;
    }
}
void processWait(int processIndexChild) {
    int dataseg;
    dataseg = setKernelDataSegment();
    processActive[currentProcess] = PROCESS_STATUS_WAITING;
    processWaitingOn[currentProcess] = processIndexChild;
    restoreDataSegment(dataseg);
}
void processUnwait(int processIndexChild) {
    char index;
    for(index = 0; index < PROCESS_TABLE_CAPACITY; index++) {
        if(processWaitingOn[index] != processIndexChild) { continue;}
        // processWaitingOn[index] = whatever; // not actuallyl necessary
        processActive[index] = PROCESS_STATUS_ACTIVE;
    }
}
void killProcess(int processIndex) {
    int dataseg;
    if(processIndex < 0) { return;}
    if(processIndex >= PROCESS_TABLE_CAPACITY) { return;}
    dataseg = setKernelDataSegment();
    processActive[processIndex] = PROCESS_STATUS_KILLED;
    processUnwait(processIndex);
    restoreDataSegment(dataseg);
}

/*-- Strings -----------------------------------*/
void printString(char *characters) {
    int letterIndex = 0;
    char letterValue = characters[letterIndex];
    while(ASCII_END_OF_STRING != letterValue) {
        /* Draw character at index */
        PRINT_CHAR(letterValue);
        /* Maintain Loop */
        letterIndex++;
        letterValue = characters[letterIndex];
    }
}
void readString(char *characters) {
    /*
        Characters is an array of at least 80 elements. How many? I don't know.
        The directions say to add line feed and null terminator as the "last
        two characters characters in the array". Without knowing the length of
        the array, this isn't possible. Instead, I'm interpreting this to mean
        "the last two characters that we add to the array at the current
        position".
        Note that this function will result in a buffer overflow if the user
        enters more than 77 characters.
    */
    int index = 0;
    int characterInput;
    while(1) {
        characterInput = interrupt(INTERRUPT_BIOS_READ_KEY, 0, 0, 0, 0);
        switch(characterInput) {
            case ASCII_BACKSPACE:
                if(0 >= index) { continue;}
                index--;
                PRINT_CHAR(ASCII_BACKSPACE);
                PRINT_CHAR(ASCII_SPACE);
                PRINT_CHAR(ASCII_BACKSPACE);
                break;
            case ASCII_ENTER:
                PRINT_CHAR(ASCII_ENTER);
                PRINT_CHAR(ASCII_LINE_FEED);
                characters[index] = ASCII_END_OF_STRING;
                /* The above line isn't what was specified in the assignment,
                    but the control characters make dealing with user input much
                    more complicated in the later assignments.
                characters[index+0] = ASCII_ENTER;
                characters[index+1] = ASCII_LINE_FEED;
                characters[index+2] = ASCII_END_OF_STRING;
                */
                return;
            default:
                characters[index] = characterInput;
                PRINT_CHAR(characterInput);
                index++;
                break;
        }
    }
}

/*-- Hard Drive --------------------------------*/
void readSector(char *buffer, int sector) {
    /* As per assignment:
        - use 0 for the track,
        - 0 for the head,
        - and sector+1 for the relative sector number.
        - for the hard disk, use 0x80
    */
    int ax = PACK_BYTES(HD_MODE_READ, 1);
    int bx = buffer;
    int cx = PACK_BYTES(0, sector+1);
    int dx = PACK_BYTES(0, HD_DEVICE_NUMBER);
    interrupt(INTERRUPT_BIOS_SECTOR_ACCESS, ax, bx, cx, dx);
}
void writeSector(char *buffer, int sector) {
    /* As per assignment:
        - use 0 for the track,
        - 0 for the head,
        - and sector+1 for the relative sector number.
        - for the hard disk, use 0x80
    */
    int ax = PACK_BYTES(HD_MODE_WRITE, 1);
    int bx = buffer;
    int cx = PACK_BYTES(0, sector+1);
    int dx = PACK_BYTES(0, HD_DEVICE_NUMBER);
    interrupt(INTERRUPT_BIOS_SECTOR_ACCESS, ax, bx, cx, dx);
}

/*-- File System -------------------------------*/
int fileSystemNameCompare(char *fileNameA, char *fileNameB) {
    /* Handles max-length / null termination differently than stringCompare. */
    char letterA;
    char letterB;
    int index;
    for(index = 0; index < FILE_SYSTEM_FILE_NAME_SIZE; index++) {
        letterA = fileNameA[index];
        letterB = fileNameB[index];
        /* Return false if strings don't match at any point. */
        if(letterA != letterB) {
            return 0;
        }
        /* Return false if both strings contain null character at index 0. */
        if(ASCII_END_OF_STRING == letterA && ASCII_END_OF_STRING == letterB) {
            if(0 == index) { return 0;}
        /* Return true if both strings terminate early. */
            return 1;
        }
    }
    return 1;
}
void readFile(char *fileName, char *fileBuffer, int *sectorsRead) {
    char fileSystemDirectory[HD_SECTOR_SIZE];
    char *directoryEntry = 0;
    int index = 0;
    if(0 != sectorsRead) {
        *sectorsRead = 0;
    }
    /* 1. Load the directory sector into a 512 byte character array using readSector */
    readSector(&fileSystemDirectory, FILE_SYSTEM_SECTOR_DIRECTORY);
    /* 2. Go through the directory trying to match the file name. */
    for(index = 0; index < FILE_SYSTEM_DIRECTORY_MAX_ENTRIES; index++) {
        directoryEntry = fileSystemDirectory + index*FILE_SYSTEM_DIRECTORY_ENTRY_SIZE;
        if(!fileSystemNameCompare(fileName, directoryEntry)) {
            directoryEntry = 0;
            continue;
        }
        break;
    }
    /* 2+. If you do not find it, set the number of sectors read to 0 and return. */
    if(0 == directoryEntry) {
        return;
    }
    /* 3. Using the sector numbers in the directory, load the file, sector by sector, into the buffer array.
        You should add 512 to the buffer address every time you call readSector.
        Make sure to increment the number of sectors read as you go.
    */
    for(index = FILE_SYSTEM_FILE_NAME_SIZE; index < FILE_SYSTEM_DIRECTORY_ENTRY_SIZE; index++) {
        if(0 == directoryEntry[index]) {
            break;
        }
        readSector(fileBuffer+HD_SECTOR_SIZE*(index-FILE_SYSTEM_FILE_NAME_SIZE), directoryEntry[index]);
        if(0 != sectorsRead) {
            *sectorsRead = *sectorsRead+1;
        }
    }
}
void deleteFile(char *fileName) {
    char fileSystemDirectory[HD_SECTOR_SIZE];
    char fileSystemMap[HD_SECTOR_SIZE];
    char *directoryEntry = 0;
    int index = 0;
    /* 1. Load the Directory and Map to 512 byte character arrays dir and map */
    readSector(&fileSystemDirectory, FILE_SYSTEM_SECTOR_DIRECTORY);
    readSector(&fileSystemMap, FILE_SYSTEM_SECTOR_MAP);
    /* 2. Search through the directory and try to find the file name. */
    for(index = 0; index < FILE_SYSTEM_DIRECTORY_MAX_ENTRIES; index++) {
        directoryEntry = fileSystemDirectory + index*FILE_SYSTEM_DIRECTORY_ENTRY_SIZE;
        if(!fileSystemNameCompare(fileName, directoryEntry)) {
            directoryEntry = 0;
            continue;
        }
        break;
    }
    if(0 == directoryEntry) {
        return;
    }
    /* 3. Set the first byte of the file name to '\0'. */
    directoryEntry[0] = 0;
    /* 4. Step through the sectors numbers listed as belonging to the file. For each sector, set the corresponding Map byte to 0. For example, if sector 7 belongs to the file, set map[7] to 0 */
    for(index = FILE_SYSTEM_FILE_NAME_SIZE; index < FILE_SYSTEM_DIRECTORY_ENTRY_SIZE; index++) {
        if(0 == directoryEntry[index]) {
            break;
        }
        fileSystemMap[directoryEntry[index]] = 0;
    }
    /* 5. Write the character arrays holding the Directory and Map back to their appropriate sectors. */
    writeSector(&fileSystemDirectory, FILE_SYSTEM_SECTOR_DIRECTORY);
    writeSector(&fileSystemMap, FILE_SYSTEM_SECTOR_MAP);
}
void writeFile(char *buffer, char *fileName, int numberOfSectors) {
    /* Note that checking for duplicate filenames wasn't part of the specification. */
    char fileSystemDirectory[HD_SECTOR_SIZE];
    char fileSystemMap[HD_SECTOR_SIZE];
    char *directoryEntry;
    int index;
    int sectorsFound;
    int nullFound;
    int fileSectors[FILE_SYSTEM_FILE_SECTORS_MAX];
    /* 1. Load the Directory and Map to 512 byte character arrays dir and map */
    readSector(&fileSystemDirectory, FILE_SYSTEM_SECTOR_DIRECTORY);
    readSector(&fileSystemMap, FILE_SYSTEM_SECTOR_MAP);
    /* Find free directory index */
    for(index = 0; index < FILE_SYSTEM_DIRECTORY_MAX_ENTRIES; index++) {
        directoryEntry = fileSystemDirectory + index*FILE_SYSTEM_DIRECTORY_ENTRY_SIZE;
        if(0 == directoryEntry[0]) {break;}
        if(FILE_SYSTEM_DIRECTORY_MAX_ENTRIES-1 == index) { return;} /* Directory Full. */
    }
    /* Ensure enough sectors are free */
    sectorsFound = 0;
    for(index = FILE_SYSTEM_MAP_INDEX_START; index < FILE_SYSTEM_SECTORS_MAX; index++) {
        if(0 != fileSystemMap[index]) { continue;}
        fileSectors[sectorsFound] = index;
        sectorsFound++;
        if(sectorsFound >= numberOfSectors) { break;}
    }
    if(sectorsFound < numberOfSectors) { return;}
    /* Write Directory Entry */
    nullFound = 0;
    for(index = 0; index < FILE_SYSTEM_DIRECTORY_ENTRY_SIZE; index++) {
        /* Write Name*/
        if(index < FILE_SYSTEM_FILE_NAME_SIZE) {
            if(nullFound) {
                directoryEntry[index] = 0;
                continue;
            }
            directoryEntry[index] = fileName[index];
            if(0 == fileName[index]) {
                nullFound = 1;
            }
        }
        /* Write Sector Indices */
        else if(index < FILE_SYSTEM_FILE_NAME_SIZE+numberOfSectors) {
            directoryEntry[index] = fileSectors[index-FILE_SYSTEM_FILE_NAME_SIZE];
        }
        /* Zero out remaining sector indices */
        else {
            directoryEntry[index] = 0;
        }
    }
    /* Write Map Indices */
    for(index = 0; index < numberOfSectors; index++) {
        fileSystemMap[fileSectors[index]] = 0xFF;
    }
    /* Write file contents to sectors */
    for(index = 0; index < numberOfSectors; index++) {
        writeSector(buffer+(HD_SECTOR_SIZE*index), fileSectors[index]);
    }
    /* Update Directory and Map */
    writeSector(&fileSystemMap, FILE_SYSTEM_SECTOR_MAP);
    writeSector(&fileSystemDirectory, FILE_SYSTEM_SECTOR_DIRECTORY);
    return;
}

/*-- Program Execution -------------------------*/
int executeProgram(char *name) {
    int dataseg;
    char program[FILE_SYSTEM_FILE_SIZE_MAX];
    int sectorsRead;
    int index;
    int processIndex;
    int segmentDestination;
    // 1. read the file into the buffer
    readFile(name, &program, &sectorsRead);
    if(0 == sectorsRead) { return PROCCES_ID_FAILURE;}
    // 2. step through the processActive array looking for a free entry (0).
    processIndex = PROCCES_ID_FAILURE;
    dataseg = setKernelDataSegment();
    for(index = 0; index < PROCESS_TABLE_CAPACITY; index++) {
        if(PROCESS_STATUS_KILLED != processActive[index]) { continue;}
        processIndex = index;
        break;
    }
    restoreDataSegment(dataseg);
    if(PROCCES_ID_FAILURE == processIndex) { return PROCCES_ID_FAILURE;}
    // 3. determine the segment: take the entry number, add 2, and multiply by 0x1000.
    segmentDestination = (processIndex+2)*0x1000;
    // 4. copy the buffer into the segment with putInMemory
    for(index = 0; index < sectorsRead*HD_SECTOR_SIZE; index++) {
        putInMemory(segmentDestination, index, program[index]);
    }
    // 5. call initializeProgram
    initializeProgram(segmentDestination);
    // 6. set the processActive for that entry to 1.  also set the entry's processStackPointer to 0xff00.
    dataseg = setKernelDataSegment();
    processActive[processIndex] = PROCESS_STATUS_ACTIVE;
    processStackPointer[processIndex] = 0xff00;
    restoreDataSegment(dataseg);
    return processIndex;
}
void terminate() {
    setKernelDataSegment();
    processActive[currentProcess] = PROCESS_STATUS_KILLED;
    processUnwait(currentProcess);
    while(1);
}

/*-- Interrupts --------------------------------*/
void handleInterrupt21(int ax, int bx, int cx, int dx) {
    switch(ax) {
        case SYSCALL_STRING_PRINT:
            printString((char *)bx);
            break;
        case SYSCALL_STRING_READ:
            readString((char *)bx);
            break;
        case SYSCALL_SECTOR_READ:
            readSector((char *)bx, cx);
            break;
        case SYSCALL_SECTOR_WRITE:
            writeSector((char *)bx, cx);
            break;
        case SYSCALL_FILE_READ:
            readFile((char *)bx, (char *)cx, (int *)dx);
            break;
        case SYSCALL_FILE_DELETE:
            deleteFile((char *)bx);
            break;
        case SYSCALL_FILE_WRITE:
            writeFile((char *)bx, (char *)cx, dx);
            break;
        case SYSCALL_EXECUTE:
            if(0 == cx) {
                executeProgram((char *)bx);
            } else {
                *((int *)cx) = executeProgram((char *)bx);
            }
            break;
        case SYSCALL_TERMINATE:
            terminate();
            break;
        case SYSCALL_PROCESS_KILL:
            killProcess(bx);
            break;
        case SYSCALL_PROCESS_WAIT:
            processWait(bx);
            break;
        default:
            /* Print an error message */
            PRINT_CHAR(ASCII_ENTER);
            PRINT_CHAR(ASCII_LINE_FEED);
            printString(MESSAGE_ERROR);
            break;
    }
}
void handleTimerInterrupt(int segment, int sp) {
    int dataseg;
    // 1.  call dataseg=setKernelDataSegment so you can access the process table
    dataseg=setKernelDataSegment();
    // 2.  save the stack pointer (sp parameter) into the processStackPointer entry as indexed by the currentProcess.  Only do this, however, if the currentProcess is not -1.
    if(-1 != currentProcess) {
        processStackPointer[currentProcess] = sp;
    }
    // 3.  Find an active process to run.
    //  Add one to the currentProcess, looping back to 0 if the currentProcess reaches 8.
    //  Then check if the processActive entry for currentProcess is 1.
    //  Repeat this and break when you reach an active process.
    while(1) { // Is this loop guaranteed to end?
        currentProcess++;
        if(currentProcess >= PROCESS_TABLE_CAPACITY) {
            currentProcess = 0;
        }
        if(PROCESS_STATUS_ACTIVE != processActive[currentProcess]) { continue;}
        break;
    }
    // 4.  set the segment to (currentProcess+2)*0x1000 and sp to processStackPointer[currentProcess]
    segment = (currentProcess+2)*0x1000;
    sp = processStackPointer[currentProcess];
    // 5.  call restoreDataSegment(dataseg) and finally returnFromTimer.
    restoreDataSegment(dataseg);
    returnFromTimer(segment, sp);
}
