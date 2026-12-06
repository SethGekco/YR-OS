/* watch.exe NAME SECONDS SPEC...: samples values of the running process
 * NAME (openyr.exe or gamemd-spawn.exe) for SECONDS, one line each time
 * the first value (the frame counter) changes, so two runs of the game
 * can be set side by side frame by frame (tools/lockstep.sh).
 *
 *   i686-w64-mingw32-gcc -O2 -s -o watch.exe tools/watch.c
 *   wine watch.exe openyr.exe 60 frame=e75400 seed=e753c0
 *
 * A SPEC is LABEL=CHAIN, a chain of tools/chain.h: an address, then +HEX
 * steps that add and @ steps that read; #N at the end hashes N words.
 * A chain through a null pointer or unreadable memory gives "-".
 *
 * Each line is the labels' values in order. A sample is kept only when
 * the frame counter reads the same before and after it, so the values on
 * a line were read within one frame (the logic may still be part way
 * through that frame: the frame counter goes up at the frame's end, the
 * line is the latest sample of each frame).
 */
#include "chain.h"

enum { MaxSpecs = 64 };

int main(int argc, char ** argv)
{
	static struct Chain specs[MaxSpecs];
	static char const * labels[MaxSpecs];
	unsigned long values[MaxSpecs];
	int ok[MaxSpecs];
	int count = argc - 3;
	DWORD pid;
	DWORD end;
	unsigned long last = 0xFFFFFFFFul;
	char line[4096];
	char held[4096] = "";
	int i;

	if (argc < 4 || count > MaxSpecs) {
		fprintf(stderr, "watch.exe NAME SECONDS LABEL=CHAIN ...\n");
		return 2;
	}
	for (i = 0; i < count; ++i) {
		char * const equals = strchr(argv[i + 3], '=');
		if (equals == NULL || equals == argv[i + 3] || !Parse_Chain(equals + 1, &specs[i])) {
			fprintf(stderr, "bad spec %s\n", argv[i + 3]);
			return 2;
		}
		*equals = '\0';
		labels[i] = argv[i + 3];
	}
	pid = Find_Process(argv[1], &Delta);
	if (pid == 0) {
		fprintf(stderr, "no process %s\n", argv[1]);
		return 3;
	}
	Process = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION | SYNCHRONIZE, FALSE, pid);
	if (Process == NULL) {
		fprintf(stderr, "cannot open %lu\n", (unsigned long)pid);
		return 3;
	}
	for (i = 0; i < count; ++i) {
		printf(i == 0 ? "%s" : " %s", labels[i]);
	}
	printf("\n");
	end = GetTickCount() + (DWORD)(atof(argv[2]) * 1000.0);
	while ((long)(end - GetTickCount()) > 0 && WaitForSingleObject(Process, 0) == WAIT_TIMEOUT) {
		unsigned long after;
		for (i = 0; i < count; ++i) {
			ok[i] = Evaluate(&specs[i], &values[i]);
		}
		if (!ok[0] || !Evaluate(&specs[0], &after) || after != values[0]) {
			continue;
		}
		if (values[0] != last && held[0] != '\0') {
			fputs(held, stdout);
			fflush(stdout);
		}
		last = values[0];
		line[0] = '\0';
		for (i = 0; i < count; ++i) {
			char word[16];
			if (ok[i]) {
				snprintf(word, sizeof word, i == 0 ? "%lu" : " %lx", values[i]);
			} else {
				snprintf(word, sizeof word, i == 0 ? "-" : " -");
			}
			strcat(line, word);
		}
		strcat(line, "\n");
		strcpy(held, line);
		Sleep(2);
	}
	if (held[0] != '\0') {
		fputs(held, stdout);
	}
	CloseHandle(Process);
	return 0;
}
