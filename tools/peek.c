/* peek.exe NAME ADDRESS COUNT ...: reads COUNT 32-bit words at each
 * ADDRESS (hexadecimal, as the executable's own image base places them)
 * in the running process NAME, for looking at openyr.exe's globals while
 * it runs (addresses from i686-w64-mingw32-nm on the same file; the
 * executable is built to be movable, and is read where the loader put
 * it). Runs in
 * the game's Wine prefix:
 *
 *   i686-w64-mingw32-gcc -O2 -s -o peek.exe tools/peek.c
 *   wine peek.exe openyr.exe 0x12345678 4
 *
 * An ADDRESS written =ADDRESS is read as it is (the heap, a pointer read
 * before).
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char ** argv)
{
	HANDLE snap;
	PROCESSENTRY32 entry;
	MODULEENTRY32 module;
	DWORD pid = 0;
	HANDLE process;
	unsigned long delta;
	IMAGE_DOS_HEADER dos;
	IMAGE_NT_HEADERS32 nt;
	int i;

	if (argc < 4 || (argc - 2) % 2 != 0) {
		fprintf(stderr, "peek.exe NAME ADDRESS COUNT [ADDRESS COUNT ...]\n");
		return 2;
	}
	snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
	entry.dwSize = sizeof entry;
	for (BOOL more = Process32First(snap, &entry); more; more = Process32Next(snap, &entry)) {
		if (_stricmp(entry.szExeFile, argv[1]) == 0) {
			pid = entry.th32ProcessID;
		}
	}
	CloseHandle(snap);
	if (pid == 0) {
		fprintf(stderr, "no process %s\n", argv[1]);
		return 3;
	}
	process = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
	if (process == NULL) {
		fprintf(stderr, "cannot open %lu\n", (unsigned long)pid);
		return 3;
	}
	snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, pid);
	module.dwSize = sizeof module;
	if (!Module32First(snap, &module)) {
		fprintf(stderr, "no module list\n");
		return 3;
	}
	CloseHandle(snap);
	/* The image base from the file: the loader rewrites the one in memory
	 * when it moves the module. */
	{
		FILE * file = fopen(module.szExePath, "rb");
		if (file == NULL || fread(&dos, sizeof dos, 1, file) != 1 || fseek(file, dos.e_lfanew, SEEK_SET) != 0
			|| fread(&nt, sizeof nt, 1, file) != 1) {
			fprintf(stderr, "cannot read %s\n", module.szExePath);
			return 3;
		}
		fclose(file);
	}
	delta = (unsigned long)module.modBaseAddr - nt.OptionalHeader.ImageBase;
	for (i = 2; i + 1 < argc; i += 2) {
		int const absolute = argv[i][0] == '=';
		unsigned long address = strtoul(argv[i] + absolute, NULL, 16);
		unsigned long const moved = absolute ? 0 : delta;
		int count = atoi(argv[i + 1]);
		printf("%08lx:", address);
		for (int k = 0; k < count; ++k) {
			DWORD word = 0;
			if (!ReadProcessMemory(process, (void *)(address + moved + 4 * k), &word, 4, NULL)) {
				printf(" ????????");
			} else {
				printf(" %08lx(%ld)", (unsigned long)word, (long)(int)word);
			}
		}
		printf("\n");
	}
	CloseHandle(process);
	return 0;
}
