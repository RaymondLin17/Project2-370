/**
 * Project 2
 * LC-2K Linker
 */

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#define MAXSIZE 500
#define MAXLINELENGTH 1000
#define MAXFILES 6

static inline void printHexToFile(FILE *, int);
static int endsWith(char *, char *);

typedef struct FileData FileData;
typedef struct SymbolTableEntry SymbolTableEntry;
typedef struct RelocationTableEntry RelocationTableEntry;
typedef struct CombinedFiles CombinedFiles;

struct SymbolTableEntry {
	char label[7];
	char location;
	unsigned int offset;
};

struct RelocationTableEntry {
    unsigned int file;
	unsigned int offset;
	char inst[6];
	char label[7];
};

struct FileData {
	unsigned int textSize;
	unsigned int dataSize;
	unsigned int symbolTableSize;
	unsigned int relocationTableSize;
	unsigned int textStartingLine; // in final executable
	unsigned int dataStartingLine; // in final executable
	int text[MAXSIZE];
	int data[MAXSIZE];
	SymbolTableEntry symbolTable[MAXSIZE];
	RelocationTableEntry relocTable[MAXSIZE];
};

struct CombinedFiles {
	unsigned int textSize;
	unsigned int dataSize;
	unsigned int symbolTableSize;
	unsigned int relocationTableSize;
	int text[MAXSIZE * MAXFILES];
	int data[MAXSIZE * MAXFILES];
	SymbolTableEntry symbolTable[MAXSIZE * MAXFILES];
	RelocationTableEntry relocTable[MAXSIZE * MAXFILES];
};

void calculateStartingLines(FileData files[], int numFiles);
void checkGlobalSymbols(FileData files[], int numFiles);
int resolveGlobalSymbol(FileData files[], int numFiles, char *label);
void relocateAddresses(FileData files[], int numFiles);
void writeMachineCode(FileData files[], int numFiles, FILE *outFilePtr);

int main(int argc, char *argv[]) {
	char *inFileStr, *outFileStr;
	FILE *inFilePtr, *outFilePtr; 
	unsigned int i, j;

    if (argc <= 2 || argc > 8 ) {
        printf("error: usage: %s <MAIN-object-file> ... <object-file> ... <machine-code-file>, with at most 5 object files\n",
				argv[0]);
		exit(1);
	}

	outFileStr = argv[argc - 1];
    if (endsWith(outFileStr, ".obj")) {
        printf("error: no machine code file given\n");
        exit(1);
    }

	outFilePtr = fopen(outFileStr, "w");
	if (outFilePtr == NULL) {
		printf("error in opening %s\n", outFileStr);
		exit(1);
	}

	FileData files[MAXFILES];

	// read in all files and combine into a "master" file
	for (i = 0; i < argc - 2; ++i) {
		inFileStr = argv[i+1];

		inFilePtr = fopen(inFileStr, "r");
		printf("opening %s\n", inFileStr);

		if (inFilePtr == NULL) {
			printf("error in opening %s\n", inFileStr);
			exit(1);
		}

		char line[MAXLINELENGTH];
		unsigned int textSize, dataSize, symbolTableSize, relocationTableSize;

		// parse first line of file
		fgets(line, MAXSIZE, inFilePtr);
		sscanf(line, "%d %d %d %d",
				&textSize, &dataSize, &symbolTableSize, &relocationTableSize);

		files[i].textSize = textSize;
		files[i].dataSize = dataSize;
		files[i].symbolTableSize = symbolTableSize;
		files[i].relocationTableSize = relocationTableSize;

		// read in text section
		int instr;
		for (j = 0; j < textSize; ++j) {
			fgets(line, MAXLINELENGTH, inFilePtr);
			instr = strtol(line, NULL, 0);
			files[i].text[j] = instr;
		}

		// read in data section
		int data;
		for (j = 0; j < dataSize; ++j) {
			fgets(line, MAXLINELENGTH, inFilePtr);
			data = strtol(line, NULL, 0);
			files[i].data[j] = data;
		}

		// read in the symbol table
		char label[7];
		char type;
		unsigned int addr;
		for (j = 0; j < symbolTableSize; ++j) {
			fgets(line, MAXLINELENGTH, inFilePtr);
			sscanf(line, "%s %c %d",
					label, &type, &addr);
			files[i].symbolTable[j].offset = addr;
			strcpy(files[i].symbolTable[j].label, label);
			files[i].symbolTable[j].location = type;
		}

		// read in relocation table
		char opcode[7];
		for (j = 0; j < relocationTableSize; ++j) {
			fgets(line, MAXLINELENGTH, inFilePtr);
			sscanf(line, "%d %s %s",
					&addr, opcode, label);
			files[i].relocTable[j].offset = addr;
			strcpy(files[i].relocTable[j].inst, opcode);
			strcpy(files[i].relocTable[j].label, label);
			files[i].relocTable[j].file	= i;
		}
		fclose(inFilePtr);
	} // end reading files

	// *** INSERT YOUR CODE BELOW ***
	//    Begin the linking process
	//    Happy coding!!!
	int numFiles = argc - 2;

	calculateStartingLines(files, numFiles);
	checkGlobalSymbols(files, numFiles);

	for (int i = 0; i < numFiles; i++) {
		for (int j =0; j < files[i].symbolTableSize; j++) {
			if (files[i].symbolTable[j].location == 'U') {
				resolveGlobalSymbol(files, numFiles, files[i].symbolTable[j].label);
			}
		}
	}

	relocateAddresses(files, numFiles);
	writeMachineCode(files, numFiles, outFilePtr);

	fclose(outFilePtr);
	return 0;

    /* here is an example of using printHexToFile. This will print a
       machine code word / number in the proper hex format to the output file */
    printHexToFile(outFilePtr, 123);

} // main

void calculateStartingLines(FileData files[], int numFiles) {
	int totalText = 0;
	for (int i = 0; i < numFiles; i++) {
		totalText += files[i].textSize;
	}
	int textStart = 0;
	int dataStart = totalText;

	for (int i = 0; i < numFiles; i++) {
		files[i].textStartingLine = textStart;
		files[i].dataStartingLine = dataStart; 

		textStart += files[i].textSize;
		dataStart += files[i].dataSize;
	}
}

void checkGlobalSymbols(FileData files[], int numFiles) {
	for (int i = 0; i < numFiles; i++) {
		for (int j = 0; j < files[i].symbolTableSize; j++) {
			SymbolTableEntry current = files[i].symbolTable[j];
			if (current.location == 'U') {
				continue;
			}
			if (strcmp(current.label, "Stack") == 0) {
				printf("error: Stack cannot be defined\n");
				exit(1);
			}
			for (int k = i; k < numFiles; k++) {
				int start = 0;
				if (k == i) {
					start = j + 1;
				}
				for (int m = start; m < files[k].symbolTableSize; m++) {
					SymbolTableEntry other = files[k].symbolTable[m];

					if (other.location == 'U') {
						continue;
					}
					if (strcmp(current.label, other.label) == 0) {
						printf("error: duplicate global label %s\n", current.label);
						exit(1);
					}
				}
			}
		} 
	}
}

int resolveGlobalSymbol(FileData files[], int numFiles, char *label) {
	if (strcmp(label, "Stack") == 0) {
		int total = 0;

		for (int i = 0; i < numFiles; i++) {
			total += files[i].textSize;
			total += files[i].dataSize;
		}
		return total;
	}

	for (int i = 0; i < numFiles; i++) {
		for (int j = 0; j < files[i].symbolTableSize; j++) {
			SymbolTableEntry current = files[i].symbolTable[j];

			if (strcmp(current.label, label) == 0) {
				if (current.location == 'T') {
					return files[i].textStartingLine + current.offset;
				}
				if (current.location == 'D') {
					return files[i].dataStartingLine + current.offset;
				}
			}
		}
	}
	printf("error: undefined global label %s\n", label);
	exit(1);
}

void relocateAddresses(FileData files[], int numFiles) {
	for (int i = 0; i < numFiles; i++) {
		for (int j = 0; j < files[i].relocationTableSize; j++) {
			RelocationTableEntry current = files[i].relocTable[j];
			int oldAddress = 0;
			int newAddress = 0;
			if (strcmp(current.inst, ".fill") == 0) {
				oldAddress = files[i].data[current.offset];
			} else {
				oldAddress = files[i].text[current.offset] & 0xFFFF;
			}
			if (current.label[0] >= 'A' && current.label[0] <= 'Z') {
				newAddress = resolveGlobalSymbol(files, numFiles, current.label);
			} else {
				if (oldAddress < files[i].textSize) {
					newAddress = files[i].textStartingLine + oldAddress;
				} else {
					newAddress = files[i].dataStartingLine + oldAddress - files[i].textSize;
				}
			}
			if (strcmp(current.inst, ".fill") == 0) {
				files[i].data[current.offset] = newAddress;
			} else {
				int instruction = files[i].text[current.offset];
				instruction = (instruction & 0xFFFF0000) | (newAddress & 0xFFFF);
				files[i].text[current.offset] = instruction;
			}
		}
	}
}

void writeMachineCode(FileData files[], int numFiles, FILE *outFilePtr) {
	for (int i = 0; i < numFiles; i++) {
		for (int j = 0; j < files[i].textSize; j++) {
			printHexToFile(outFilePtr, files[i].text[j]);
		}
	}
	for (int i = 0; i < numFiles; i++) {
		for (int j = 0; j < files[i].dataSize; j++) {
			printHexToFile(outFilePtr, files[i].data[j]);
		}
	}
}

// Prints a machine code word in the proper hex format to the file
static inline void 
printHexToFile(FILE *outFilePtr, int word) {
    fprintf(outFilePtr, "0x%08X\n", word);
}

// Returns 1 if string ends with substr, 0 otherwise
static int
endsWith(char *string, char *substr) {
    size_t stringLen = strlen(string);
    size_t substrLen = strlen(substr);
    if (stringLen < substrLen) {
        return 0; // string too short
    }
    char *stringEnd = string + stringLen - substrLen;
    if (strcmp(stringEnd, substr) == 0) {
        return 1;
    }
    return 0;
}
