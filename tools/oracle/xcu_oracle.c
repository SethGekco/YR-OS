/* Run the executable's own static initializers and dump what they store.

   xcu_oracle.exe GAMEMD.EXE JOBS.TSV OUT.TSV [reset]

   Maps the executable (relocations stripped, so at its ImageBase 0x400000)
   into this process, binds its imports through LoadLibrary/GetProcAddress
   (a missing DLL or name binds to a stub that faults), and never runs its
   entry point. JOBS.TSV holds one line per initializer to run, in the
   order of the .CRT$XCU list: `ADDRESS<TAB>GLOBAL:SIZE[,GLOBAL:SIZE...]`.
   The FPU control word starts as the CRT has it when `_cinit` begins
   (0x27F: 53-bit precision, round to nearest, all exceptions masked) and is
   carried from one initializer to the next, as in the executable: its
   _ftol (0x7C5F00) loads 0xE7F (round toward zero) on its first call and
   never restores it, so every initializer after the first conversion chops.
   With `reset`, each initializer starts from 0x27F instead. The control word
   each one started with is written as `ADDRESS<TAB>CW<TAB>0xNNNN`, then,
   right after it returns, the bytes of its globals as
   `ADDRESS<TAB>GLOBAL<TAB>SIZE<TAB>HEX`. A fault is caught and written as
   `ADDRESS<TAB>FAULT<TAB>CODE<TAB>EIP`.

   Build: i686-w64-mingw32-gcc -O1 -static -Wl,--image-base,0x300000
          -Wl,--disable-dynamicbase -Wl,--disable-reloc-section
   Run under Wine only while the game is closed. */
#include "loader.h"

int main(int argc, char **argv)
{
	if (argc != 4 && argc != 5) { fprintf(stderr, "usage: xcu_oracle GAMEMD.EXE JOBS.TSV OUT.TSV\n"); return 2; }
	if (!map_image(argv[1]))
		return 3;
	FILE *jobs = fopen(argv[2], "r"), *out = fopen(argv[3], "w");
	if (!jobs || !out) { fprintf(stderr, "cannot open jobs or output\n"); return 2; }
	int reset = argc == 5 && !strcmp(argv[4], "reset");
	char line[8192];
	set_cw();
	int ran = 0, faults = 0;
	while (fgets(line, sizeof line, jobs)) {
		if (line[0] != '0') continue;
		char *tab = strchr(line, '\t');
		DWORD addr = strtoul(line, NULL, 16);
		if (reset) set_cw();
		unsigned short cw;
		__asm__ volatile("fnstcw %0" : "=m"(cw));
		fprintf(out, "0x%lx\tCW\t0x%x\n", addr, cw);
		FaultCode = 0;
		int r = call_guarded((void *)addr);
		++ran;
		if (r) {
			++faults;
			__asm__ volatile("fnclex\n fldcw %0" : : "m"(cw));
			fprintf(out, "0x%lx\tFAULT\t0x%lx\t0x%lx\n", addr, FaultCode, FaultEip);
			continue;
		}
		for (char *p = tab ? tab + 1 : NULL; p && *p && *p != '\n';) {
			DWORD g = strtoul(p, &p, 16);
			DWORD sz = (*p == ':') ? strtoul(p + 1, &p, 10) : 4;
			fprintf(out, "0x%lx\t0x%lx\t%lu\t", addr, g, sz);
			for (DWORD k = 0; k < sz; ++k) fprintf(out, "%02x", ((unsigned char *)g)[k]);
			fputc('\n', out);
			if (*p == ',') ++p;
		}
	}
	fclose(out);
	fprintf(stderr, "%d initializers run, %d faulted\n", ran, faults);
	return 0;
}
