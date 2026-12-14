

/*== Shell ===================================================================*/

/*-- Attribution -------------------------------*/
/*
    All work by Jacob A Brennan
    Based on assignments by Dr. Margaret Black
*/

/*-- Dependencies ------------------------------*/
#include "./terminal.h"
#include "./kernel.h"

/*-- Constants ---------------------------------*/
/* Shell commands (and misc) */
#define SHELL_COMMAND_TYPE "type"
#define SHELL_COMMAND_EXEC "exec"
#define SHELL_COMMAND_WAIT "wait"
#define SHELL_COMMAND_DIR "dir"
#define SHELL_COMMAND_DEL "del"
#define SHELL_COMMAND_COPY "copy"
#define SHELL_COMMAND_CREATE "create"
#define SHELL_COMMAND_KILL "kill"
#define SHELL_PROMPT "AHOY>"
/* Errors */
#define ERROR_MESSAGE_COMMAND_NOT_FOUND "Error. Unrecognized command: "
#define ERROR_MESSAGE_FILE_NAME_MISSING "Error. Missing File Name."
#define ERROR_MESSAGE_FILE_NOT_FOUND "Error. File not found: "
#define ERROR_MESSAGE_MALFORMED_PROGRAM "Error. Executed malformed program."
#define ERROR_MESSAGE_MALFORMED_PARAMS "Error. Malformed command parameters."

/*-- Forward Declarations ----------------------*/
int stringCompare(char *, char *);
void commandType(char *);
void commandExec(char *);
void commandWait(char *);
void commandDir(char *);
void commandDel(char *);
void commandCopy(char *);
void commandCreate(char *);
void commandKill(char *);

/*-- -------------------------------------------*/
int main(void) {
    char commandBuffer[TERMINAL_LINE_LENGTH];
    char commandParam1[TERMINAL_LINE_LENGTH];
    int index;
    /* Note: There is no guarantee the user's input will fit in an 80 character
        buffer, especially due to the addition of control characters at the end.
        As security and robustness are not the focus of this project, I will not
        be addressing these edge cases.
    */
    enableInterrupts();
    while(1) {
        for(index=0; index < TERMINAL_LINE_LENGTH; index++) {
            commandBuffer[index] = 0;
        }
        syscall(SYSCALL_STRING_PRINT, SHELL_PROMPT, 0, 0);
        syscall(SYSCALL_STRING_READ, commandBuffer, 0, 0);
        for(index=0; index < TERMINAL_LINE_LENGTH; index++) {
            if(ASCII_END_OF_STRING == commandBuffer[index] || ASCII_SPACE == commandBuffer[index]) {
                commandParam1[index] = ASCII_END_OF_STRING;
                index++; /* There's a space after param1, advance index to param2 */
                /* (If it isn't a space, then it's an end of string, and all the
                    rest are end of string, also.)*/
                break;
            }
            commandParam1[index] = commandBuffer[index];
        }
        /* A hash map would be great for this - but too much work. */
        if(stringCompare(SHELL_COMMAND_TYPE, commandParam1)) {
            commandType(commandBuffer+index);
        } else if(stringCompare(SHELL_COMMAND_EXEC, commandParam1)) {
            commandExec(commandBuffer+index);
        } else if(stringCompare(SHELL_COMMAND_WAIT, commandParam1)) {
            commandWait(commandBuffer+index);
        } else if(stringCompare(SHELL_COMMAND_DIR, commandParam1)) {
            commandDir(commandBuffer+index);
        } else if(stringCompare(SHELL_COMMAND_DEL, commandParam1)) {
            commandDel(commandBuffer+index);
        } else if(stringCompare(SHELL_COMMAND_COPY, commandParam1)) {
            commandCopy(commandBuffer+index);
        } else if(stringCompare(SHELL_COMMAND_CREATE, commandParam1)) {
            commandCreate(commandBuffer+index);
        } else if(stringCompare(SHELL_COMMAND_KILL, commandParam1)) {
            commandKill(commandBuffer+index);
        } else {
            syscall(SYSCALL_STRING_PRINT, ERROR_MESSAGE_COMMAND_NOT_FOUND, 0, 0);
            syscall(SYSCALL_STRING_PRINT, commandParam1, 0, 0);
            syscall(SYSCALL_STRING_PRINT, "\r\n", 0, 0);
        }
    }
}
int stringCompare(char *stringA, char *stringB) {
    /*
    Let's just ignore all the red flags that come with rolling your own
        string compare function...
    */
    char letterA;
    char letterB;
    int index = 0;
    while(1) {
        letterA = stringA[index];
        letterB = stringB[index];
        if(letterA != letterB) {
            return 0;
        }
        if(ASCII_END_OF_STRING == letterA || ASCII_END_OF_STRING == letterB) {
            return 1;
        }
        index++;
    }
}

/*-- Commands ----------------------------------*/
void commandType(char *params) {
    char fileData[FILE_SYSTEM_FILE_SIZE_MAX];
    int sectorsRead = 0;
    if(ASCII_END_OF_STRING == params[0]) {
        syscall(SYSCALL_STRING_PRINT, ERROR_MESSAGE_FILE_NAME_MISSING, 0, 0);
        syscall(SYSCALL_STRING_PRINT, "\r\n", 0, 0);
        return;
    }
    syscall(SYSCALL_FILE_READ, params, fileData, &sectorsRead);
    if(0 == sectorsRead) {
        syscall(SYSCALL_STRING_PRINT, ERROR_MESSAGE_FILE_NOT_FOUND, 0, 0);
        syscall(SYSCALL_STRING_PRINT, params, 0, 0);
        syscall(SYSCALL_STRING_PRINT, "\r\n", 0, 0);
        return;
    }
    syscall(SYSCALL_STRING_PRINT, fileData, 0, 0);
    syscall(SYSCALL_STRING_PRINT, "\r\n", 0, 0);
}
void commandWait(char *params) {
    int processIdChild;
    if(ASCII_END_OF_STRING == params[0]) {
        syscall(SYSCALL_STRING_PRINT, ERROR_MESSAGE_FILE_NAME_MISSING, 0, 0);
        syscall(SYSCALL_STRING_PRINT, "\r\n", 0, 0);
        return;
    }
    syscall(SYSCALL_EXECUTE, params, &processIdChild, 0);
    if(PROCCES_ID_FAILURE == processIdChild) { return;}
    syscall(SYSCALL_PROCESS_WAIT, processIdChild);
}
void commandExec(char *params) {
    if(ASCII_END_OF_STRING == params[0]) {
        syscall(SYSCALL_STRING_PRINT, ERROR_MESSAGE_FILE_NAME_MISSING, 0, 0);
        syscall(SYSCALL_STRING_PRINT, "\r\n", 0, 0);
        return;
    }
    syscall(SYSCALL_EXECUTE, params, 0, 0);
}
void commandDir(char *params) {
    char fileSystemDirectory[HD_SECTOR_SIZE];
    char fileName[FILE_SYSTEM_FILE_NAME_SIZE+3]; /* \r\n\0 */
    char *directoryEntry;
    int fileIndex;
    int nameIndex;
    /* Load the directory */
    syscall(SYSCALL_SECTOR_READ, &fileSystemDirectory, FILE_SYSTEM_SECTOR_DIRECTORY);
    /* Iterate over directory and print file name and data */
    for(fileIndex = 0; fileIndex < FILE_SYSTEM_DIRECTORY_MAX_ENTRIES; fileIndex++) {
        directoryEntry = fileSystemDirectory + fileIndex*FILE_SYSTEM_DIRECTORY_ENTRY_SIZE;
        if(0 == directoryEntry[0]) {
            continue; /* Nothing at file index*/
        }
        for(nameIndex = 0; nameIndex < FILE_SYSTEM_FILE_NAME_SIZE; nameIndex++) {
            fileName[nameIndex] = directoryEntry[nameIndex];
            if(0 == fileName[nameIndex]) { fileName[nameIndex] = ' ';} /* Prevent premature string termination */
        }
        fileName[FILE_SYSTEM_FILE_NAME_SIZE+0] = '\r';
        fileName[FILE_SYSTEM_FILE_NAME_SIZE+1] = '\n';
        fileName[FILE_SYSTEM_FILE_NAME_SIZE+2] = 0;
        syscall(SYSCALL_STRING_PRINT, &fileName);
    }
}
void commandDel(char *params) {
    syscall(SYSCALL_FILE_DELETE, params);
}
void commandCopy(char *params) {
    char fileName1[FILE_SYSTEM_FILE_NAME_SIZE+1]; /* +1 for null terminator */
    char fileName2[FILE_SYSTEM_FILE_NAME_SIZE+1]; /* +1 for null terminator */
    int index;
    int spaceIndex;
    char fileData[FILE_SYSTEM_FILE_SIZE_MAX];
    int sectorsRead = 0;
    /**/
    for(index=0; index < FILE_SYSTEM_FILE_NAME_SIZE+1; index++) {
        fileName1[index] = 0;
        fileName2[index] = 0;
    }
    /* Split params into two file names on position of space */
    spaceIndex = 0;
    for(index=0; index < TERMINAL_LINE_LENGTH; index++) {
        if(' ' == params[index]) {
            spaceIndex = index;
            break;
        }
    }
    if(0 == spaceIndex) {
        syscall(SYSCALL_STRING_PRINT, ERROR_MESSAGE_MALFORMED_PARAMS, 0, 0);
        syscall(SYSCALL_STRING_PRINT, "\r\n", 0, 0);
        return;
    }
    for(index=0; index < FILE_SYSTEM_FILE_NAME_SIZE; index++) {
        if(index >= spaceIndex) { break;}
        fileName1[index] = params[index];
    }
    for(index=spaceIndex+1; index-(spaceIndex+1) < FILE_SYSTEM_FILE_NAME_SIZE; index++) {
        if(
            0 == params[index]
            || '\r' == params[index]
            || '\n' == params[index]
        ) {
            if(index == spaceIndex+1) {
                syscall(SYSCALL_STRING_PRINT, ERROR_MESSAGE_MALFORMED_PARAMS, 0, 0);
                syscall(SYSCALL_STRING_PRINT, "\r\n", 0, 0);
                return;
            }
            break;
        }
        fileName2[index-(spaceIndex+1)] = params[index];
    }
    /* Copy file with first filename into buffer */
    syscall(SYSCALL_FILE_READ, fileName1, fileData, &sectorsRead);
    if(0 == sectorsRead) { return;}
    syscall(SYSCALL_FILE_WRITE, fileData, fileName2, sectorsRead);
}
void commandCreate(char *params) {
    char fileData[FILE_SYSTEM_FILE_SIZE_MAX];
    char inputLine[TERMINAL_LINE_LENGTH];
    int fileLength = 0;
    int prompting = 1;
    int index;
    int sectors;
    while(prompting) {
        syscall(SYSCALL_STRING_READ, &inputLine, 0, 0);
        for(index = 0; index < TERMINAL_LINE_LENGTH; index++) {
            if(0 == inputLine[index]) {
                if(0 == index) { prompting = 0;}
                else {
                    fileData[fileLength++] = '\r';
                    fileData[fileLength++] = '\n';
                }
                break;
            }
            fileData[fileLength] = inputLine[index];
            fileLength++;
        }
    }
    fileData[fileLength++] = 0;
    sectors = fileLength/HD_SECTOR_SIZE;
    if(sectors * HD_SECTOR_SIZE != fileLength) {
        sectors++; /* Round up */
    }
    syscall(SYSCALL_FILE_WRITE, fileData, params, sectors);
}
void commandKill(char *params) {
    int processIndex;
    processIndex = params[0] - '0';
    if(processIndex < 0) { return;}
    syscall(SYSCALL_PROCESS_KILL, processIndex);
}
