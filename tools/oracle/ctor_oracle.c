/* Run some of the executable's static initializers and dump every byte of
   its writable sections each one changes.

   ctor_oracle.exe GAMEMD.EXE JOBS.TSV OUT.TSV

   Maps the executable as xcu_oracle does (loader.h), then runs the part of
   its start-up the constructors rely on: _heap_init(1) (0x7CF6B1), _mtinit
   (0x7D1386) and the C initializers of .CRT$XI (0x815DA8-0x815DBC), so that
   atexit (0x7C978A) can register the destructors; the end of its table
   (__onexitend, 0xB78BBC) is written then as `START<TAB>ONEXITEND<TAB>0xN`.
   JOBS.TSV holds one initializer address per line, in the order of the
   .CRT$XCU list. Before each, the writable sections are copied; after it,
   every changed run of bytes (runs closer than 8 bytes merged) is written
   as `ADDRESS<TAB>WROTE<TAB>START<TAB>HEX`; when the table grew, the
   function it registered last as `ADDRESS<TAB>ATEXIT<TAB>0xFUNC`; then
   `ADDRESS<TAB>DONE<TAB>RUNS`.
   A fault is written as `ADDRESS<TAB>FAULT<TAB>CODE<TAB>EIP`.

   Build: i686-w64-mingw32-gcc -O1 -static -Wl,--image-base,0x300000
          -Wl,--disable-dynamicbase -Wl,--disable-reloc-section
   Run under Wine only while the game is closed. */
#include "loader.h"

static DWORD WriteLo, WriteHi;
/* Not const: GCC 13 drops a call through a constant address. */
static int (__cdecl *volatile HeapInit)(int) = (int (__cdecl *)(int))0x7CF6B1;
static void heap_init_1(void) { HeapInit(1); }

static void writable_range(void)
{
	IMAGE_NT_HEADERS32 *nt = (IMAGE_NT_HEADERS32 *)(Image + ((IMAGE_DOS_HEADER *)Image)->e_lfanew);
	IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);
	WriteLo = 0xFFFFFFFF;
	for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i)
		if (s[i].Characteristics & IMAGE_SCN_MEM_WRITE) {
			DWORD lo = (DWORD)Image + s[i].VirtualAddress;
			DWORD hi = lo + (s[i].Misc.VirtualSize > s[i].SizeOfRawData ? s[i].Misc.VirtualSize : s[i].SizeOfRawData);
			if (lo < WriteLo) WriteLo = lo;
			if (hi > WriteHi) WriteHi = hi;
		}
}

int main(int argc, char **argv)
{
	if (argc != 4) { fprintf(stderr, "usage: ctor_oracle GAMEMD.EXE JOBS.TSV OUT.TSV\n"); return 2; }
	if (!map_image(argv[1]))
		return 3;
	FILE *jobs = fopen(argv[2], "r"), *out = fopen(argv[3], "w");
	if (!jobs || !out) { fprintf(stderr, "cannot open jobs or output\n"); return 2; }
	writable_range();
	set_cw();
	if (call_guarded((void *)heap_init_1) || call_guarded((void *)0x7D1386)) {
		fprintf(stderr, "start-up faulted: 0x%lx at 0x%lx\n", FaultCode, FaultEip);
		return 4;
	}
	for (DWORD *p = (DWORD *)0x815DA8; p < (DWORD *)0x815DBC; ++p)
		if (*p && call_guarded((void *)*p))
			fprintf(stderr, "C initializer 0x%lx faulted: 0x%lx at 0x%lx\n", *p, FaultCode, FaultEip);
	fprintf(out, "START\tONEXITEND\t0x%lx\n", *(DWORD *)0xB78BBC);
	DWORD n = WriteHi - WriteLo;
	unsigned char *before = malloc(n);
	char line[256];
	int ran = 0, faults = 0;
	while (fgets(line, sizeof line, jobs)) {
		if (line[0] != '0') continue;
		DWORD addr = strtoul(line, NULL, 16);
		memcpy(before, (void *)WriteLo, n);
		DWORD end = *(DWORD *)0xB78BBC;
		FaultCode = 0;
		int r = call_guarded((void *)addr);
		++ran;
		if (r) {
			++faults;
			set_cw();
			fprintf(out, "0x%lx\tFAULT\t0x%lx\t0x%lx\n", addr, FaultCode, FaultEip);
			continue;
		}
		const unsigned char *now = (const unsigned char *)WriteLo;
		int runs = 0;
		for (DWORD i = 0; i < n;) {
			if (now[i] == before[i]) { ++i; continue; }
			DWORD j = i, last = i;
			while (j < n && j - last < 8) {
				if (now[j] != before[j]) last = j;
				++j;
			}
			fprintf(out, "0x%lx\tWROTE\t0x%lx\t", addr, WriteLo + i);
			for (DWORD k = i; k <= last; ++k) fprintf(out, "%02x", now[k]);
			fputc('\n', out);
			++runs;
			i = last + 1;
		}
		if (*(DWORD *)0xB78BBC != end)
			fprintf(out, "0x%lx\tATEXIT\t0x%lx\n", addr, ((DWORD *)*(DWORD *)0xB78BBC)[-1]);
		fprintf(out, "0x%lx\tDONE\t%d\n", addr, runs);
	}
	fclose(out);
	fprintf(stderr, "%d initializers run, %d faulted\n", ran, faults);
	return 0;
}
