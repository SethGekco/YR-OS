/* Run the executable's XMP routines on given numbers and print the answers.

   xmp_oracle.exe GAMEMD.EXE JOBS.TXT

   Each line of JOBS.TXT is one call; numbers are unsigned decimals of up to
   64 bits, put into the low dwords of a number of `precision` dwords:
     E precision base exponent modulus   ExponentMod (0x5C8500)
     F precision number rounds           FermatTest (0x5C8980)
     P precision number                  IsPrime (0x5C9020)
   Prints the line, a tab, then `ret=N` and for E the answer's two low
   dwords as one decimal (`answer=N`, `high=1` when any higher dword is
   set), or FAULT.

   Build as tools/oracle/run_xmp.sh does. Run under Wine only while the
   game is closed. */
#include "loader.h"

typedef int (__attribute__((fastcall)) *ExponentModFn)(unsigned *, const unsigned *, const unsigned *, const unsigned *, int);
typedef int (__attribute__((fastcall)) *FermatTestFn)(const unsigned *, unsigned, int);
typedef int (__attribute__((fastcall)) *IsPrimeFn)(const unsigned *, int);

static unsigned A[0x40], B[0x40], C[0x40], D[0x40];
static int Precision, Answer;
static unsigned Rounds;

static void put(unsigned *n, unsigned long long v)
{
	memset(n, 0, sizeof A);
	n[0] = (unsigned)v;
	n[1] = (unsigned)(v >> 32);
}

static void call_e(void) { Answer = ((ExponentModFn)0x5C8500)(A, B, C, D, Precision); }
static void call_f(void) { Answer = ((FermatTestFn)0x5C8980)(B, Rounds, Precision) & 0xFF; }
static void call_p(void) { Answer = ((IsPrimeFn)0x5C9020)(B, Precision) & 0xFF; }

int main(int argc, char **argv)
{
	if (argc != 3) { fprintf(stderr, "usage: xmp_oracle GAMEMD.EXE JOBS.TXT\n"); return 2; }
	if (!map_image(argv[1]))
		return 3;
	FILE *jobs = fopen(argv[2], "r");
	if (!jobs) return 2;
	char line[512];
	while (fgets(line, sizeof line, jobs)) {
		line[strcspn(line, "\r\n")] = 0;
		char op;
		unsigned long long x = 0, y = 0, z = 0;
		int n = sscanf(line, "%c %d %llu %llu %llu", &op, &Precision, &x, &y, &z);
		if (n < 3 || Precision < 1 || Precision > 0x40) continue;
		void (*job)(void) = NULL;
		if (op == 'E' && n == 5) { put(B, x); put(C, y); put(D, z); put(A, 0); job = call_e; }
		else if (op == 'F' && n == 4) { put(B, x); Rounds = (unsigned)y; job = call_f; }
		else if (op == 'P') { put(B, x); job = call_p; }
		if (!job) continue;
		unsigned short cw = 0xE7F;           /* the game's control word (WinMain, _ftol) */
		__asm__ volatile("fninit\n fldcw %0" : : "m"(cw));
		if (call_guarded((void *)job)) { printf("%s\tFAULT 0x%lx at 0x%lx\n", line, FaultCode, FaultEip); continue; }
		printf("%s\tret=%d", line, Answer);
		if (op == 'E') {
			int high = 0;
			for (int i = 2; i < 0x40; ++i) high |= A[i] != 0;
			printf(" answer=%llu%s", (unsigned long long)A[0] | (unsigned long long)A[1] << 32, high ? " high=1" : "");
		}
		putchar('\n');
	}
	return 0;
}
