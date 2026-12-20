/* Run the executable's text-to-float conversions on given texts and print
   the exact answers.

   float_oracle.exe GAMEMD.EXE JOBS.TXT

   Each line of JOBS.TXT is one call on a text given in hexadecimal (two
   digits a byte, "-" for the empty text):
     A text        atof (0x7C9D66): prints bits=<the double's 16 hex digits>
     T text        __strgtold12 (0x7D9872) with no scale, decimal point or
                   implicit E: prints ret=<flags> end=<characters read>
                   ld12=<the 12-byte number, high word first>
     S n text      sscanf (0x7CA530) with "%f" (n 1) or "%f,%f,%f" (n 3),
                   the floats set to 0x11111111, 0x22222222 and 0x33333333
                   first: prints ret=<sscanf's answer> f=<the three
                   floats' bits>
   Or FAULT.

   Build as tools/oracle/run_float.sh does. Run under Wine only while the
   game is closed. */
#include "loader.h"

typedef double (__cdecl *AtofFn)(const char *);
typedef int (__cdecl *StrgtoldFn)(unsigned short *, const char **, const char *, int, int, int, int);
typedef int (__cdecl *SscanfFn)(const char *, const char *, ...);

/* Not const: GCC 13 drops a call through a constant address. */
static int (__cdecl *volatile HeapInit)(int) = (int (__cdecl *)(int))0x7CF6B1;
static void heap_init_1(void) { HeapInit(1); }

static AtofFn volatile Atof = (AtofFn)0x7C9D66;
static StrgtoldFn volatile Strgtold = (StrgtoldFn)0x7D9872;
static SscanfFn volatile Sscanf = (SscanfFn)0x7CA530;

static char Text[1024];
static double AtofAnswer;
static unsigned short Ld12[6];
static const char *End;
static int Answer, Fields;
static unsigned Floats[3];

static void call_a(void) { AtofAnswer = Atof(Text); }
static void call_t(void) { Answer = Strgtold(Ld12, &End, Text, 0, 0, 0, 0); }
static void call_s(void)
{
	float *f = (float *)Floats;
	Answer = Fields == 1 ? Sscanf(Text, "%f", &f[0]) : Sscanf(Text, "%f,%f,%f", &f[0], &f[1], &f[2]);
}

static int unhex(const char *hex)
{
	size_t n = 0;
	if (strcmp(hex, "-") != 0)
		for (; hex[0] && hex[1] && n + 1 < sizeof Text; hex += 2) {
			unsigned v;
			if (sscanf(hex, "%2x", &v) != 1) return 0;
			Text[n++] = (char)v;
		}
	Text[n] = 0;
	return 1;
}

int main(int argc, char **argv)
{
	if (argc != 3) { fprintf(stderr, "usage: float_oracle GAMEMD.EXE JOBS.TXT\n"); return 2; }
	if (!map_image(argv[1]))
		return 3;
	set_cw();
	if (call_guarded((void *)heap_init_1) || call_guarded((void *)0x7D1386)) {
		fprintf(stderr, "start-up faulted: 0x%lx at 0x%lx\n", FaultCode, FaultEip);
		return 4;
	}
	/* _cinit's _FPinit (_fpmath): _cfltcvt_init (0x7C8F5E) puts __fassign
	   and the printf conversions into _cfltcvt_tab; without it scanf's %f
	   calls _fptrap. */
	if (call_guarded((void *)0x7C8F5E))
		fprintf(stderr, "_cfltcvt_init faulted: 0x%lx at 0x%lx\n", FaultCode, FaultEip);
	for (DWORD *p = (DWORD *)0x815DA8; p < (DWORD *)0x815DBC; ++p)
		if (*p && call_guarded((void *)*p))
			fprintf(stderr, "C initializer 0x%lx faulted: 0x%lx at 0x%lx\n", *p, FaultCode, FaultEip);
	FILE *jobs = fopen(argv[2], "r");
	if (!jobs) return 2;
	char line[2600];
	while (fgets(line, sizeof line, jobs)) {
		line[strcspn(line, "\r\n")] = 0;
		char op = line[0], hex[2400];
		void (*job)(void) = NULL;
		if (op == 'A' && sscanf(line + 1, "%2399s", hex) == 1 && unhex(hex)) job = call_a;
		else if (op == 'T' && sscanf(line + 1, "%2399s", hex) == 1 && unhex(hex)) job = call_t;
		else if (op == 'S' && sscanf(line + 1, "%d %2399s", &Fields, hex) == 2 && (Fields == 1 || Fields == 3) && unhex(hex)) {
			Floats[0] = 0x11111111; Floats[1] = 0x22222222; Floats[2] = 0x33333333;
			job = call_s;
		}
		if (!job) continue;
		unsigned short cw = 0xE7F;           /* the game's control word (WinMain, _ftol) */
		__asm__ volatile("fninit\n fldcw %0" : : "m"(cw));
		if (call_guarded((void *)job)) { printf("%s\tFAULT 0x%lx at 0x%lx\n", line, FaultCode, FaultEip); continue; }
		if (op == 'A') {
			unsigned long long bits;
			memcpy(&bits, &AtofAnswer, 8);
			printf("%s\tbits=%016llx\n", line, bits);
		} else if (op == 'T') {
			printf("%s\tret=%d end=%d ld12=%04x%04x%04x%04x%04x%04x\n", line, Answer, (int)(End - Text),
				Ld12[5], Ld12[4], Ld12[3], Ld12[2], Ld12[1], Ld12[0]);
		} else {
			printf("%s\tret=%d f=%08x,%08x,%08x\n", line, Answer, Floats[0], Floats[1], Floats[2]);
		}
	}
	return 0;
}
