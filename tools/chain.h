/* Address chains into another process, for tools/watch.c and
 * tools/rngcount.c (both built with i686-w64-mingw32-gcc).
 *
 * A chain starts at an address (hexadecimal, as the executable's own image
 * base places it; =ADDRESS for one read as it is), then any number of
 * steps: +HEX adds, @ reads the word there and goes on from the value. The
 * value is the word at the chain's end, or, when the chain ends in #N
 * (decimal), a hash (FNV-1a) of the N words from there; a chain through a
 * null pointer or unreadable memory has no value.
 */
#ifndef OPENYR_TOOLS_CHAIN_H
#define OPENYR_TOOLS_CHAIN_H

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MaxSteps = 16 };

struct Chain
{
	int Absolute;
	unsigned long Start;
	int Steps;
	char Kind[MaxSteps];          /* '+' or '@' */
	unsigned long Offset[MaxSteps];
	int Hashed;                   /* words hashed at the end, 0: one word read */
};

/* The process read and the distance its image was moved by. */
static HANDLE Process;
static unsigned long Delta;

static int Read_Word(unsigned long address, unsigned long * value)
{
	SIZE_T got = 0;
	DWORD word = 0;
	if (address < 0x10000 || !ReadProcessMemory(Process, (void const *)address, &word, sizeof word, &got) || got != sizeof word) {
		return 0;
	}
	*value = word;
	return 1;
}

static int Parse_Chain(char const * text, struct Chain * chain)
{
	char * p;
	chain->Absolute = *text == '=';
	text += chain->Absolute;
	chain->Start = strtoul(text, &p, 16);
	if (p == text) {
		return 0;
	}
	chain->Steps = 0;
	chain->Hashed = 0;
	while (*p != '\0') {
		if (chain->Steps == MaxSteps) {
			return 0;
		}
		if (*p == '@') {
			chain->Kind[chain->Steps] = '@';
			chain->Offset[chain->Steps++] = 0;
			++p;
		} else if (*p == '+') {
			chain->Kind[chain->Steps] = '+';
			chain->Offset[chain->Steps++] = strtoul(p + 1, &p, 16);
		} else if (*p == '#') {
			chain->Hashed = (int)strtol(p + 1, &p, 10);
			return *p == '\0' && chain->Hashed > 0 && chain->Hashed <= 4096;
		} else {
			return 0;
		}
	}
	return 1;
}

/* The address a chain names, before its last read (its hash's start). */
static int Chain_Address(struct Chain const * chain, unsigned long * result)
{
	unsigned long address = chain->Start + (chain->Absolute ? 0 : Delta);
	int i;
	for (i = 0; i < chain->Steps; ++i) {
		if (chain->Kind[i] == '+') {
			address += chain->Offset[i];
		} else if (!Read_Word(address, &address)) {
			return 0;
		}
	}
	*result = address;
	return 1;
}

static int Evaluate(struct Chain const * chain, unsigned long * value)
{
	unsigned long address;
	if (!Chain_Address(chain, &address)) {
		return 0;
	}
	if (chain->Hashed > 0) {
		static DWORD words[4096];
		SIZE_T const size = (SIZE_T)chain->Hashed * sizeof words[0];
		SIZE_T got = 0;
		unsigned long hash = 2166136261ul;
		int k;
		if (address < 0x10000 || !ReadProcessMemory(Process, (void const *)address, words, size, &got) || got != size) {
			return 0;
		}
		for (k = 0; k < chain->Hashed * 4; ++k) {
			hash = (hash ^ ((unsigned char const *)words)[k]) * 16777619ul;
		}
		*value = hash & 0xFFFFFFFFul;
		return 1;
	}
	return Read_Word(address, value);
}

/* The process named `name` (the last one listed), its path and the
 * distance its image was moved from the image base in the file (the
 * loader rewrites the one in memory when it moves the module). 0 when
 * there is none. */
static DWORD Find_Process(char const * name, unsigned long * delta)
{
	HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
	PROCESSENTRY32 entry;
	MODULEENTRY32 module;
	IMAGE_DOS_HEADER dos;
	IMAGE_NT_HEADERS32 nt;
	DWORD pid = 0;
	FILE * file;
	entry.dwSize = sizeof entry;
	for (BOOL more = Process32First(snap, &entry); more; more = Process32Next(snap, &entry)) {
		if (_stricmp(entry.szExeFile, name) == 0) {
			pid = entry.th32ProcessID;
		}
	}
	CloseHandle(snap);
	if (pid == 0) {
		return 0;
	}
	snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, pid);
	module.dwSize = sizeof module;
	if (!Module32First(snap, &module)) {
		CloseHandle(snap);
		return 0;
	}
	CloseHandle(snap);
	file = fopen(module.szExePath, "rb");
	if (file == NULL || fread(&dos, sizeof dos, 1, file) != 1 || fseek(file, dos.e_lfanew, SEEK_SET) != 0
		|| fread(&nt, sizeof nt, 1, file) != 1) {
		if (file != NULL) {
			fclose(file);
		}
		return 0;
	}
	fclose(file);
	*delta = (unsigned long)module.modBaseAddr - nt.OptionalHeader.ImageBase;
	return pid;
}

#endif
