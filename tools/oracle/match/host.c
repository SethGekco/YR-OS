/* Function matching: call the executable's functions and the conversion's
   on the same inputs, in one process, and report every difference.

   match_host.exe GAMEMD.EXE MATCH.DLL [FILTER...] [--runs N] [--seed N]
                  [--nearest] [--list]

   This program maps re/gamemd-spawn.exe at its own base (loader.h), runs
   the start-up its functions rely on, as the executable's _cinit does:
   _heap_init(1) (0x7CF6B1), _mtinit (0x7D1386), the C initializers of
   .CRT$XI and then every C++ static initializer of .CRT$XCU in order (the
   control word carried from one to the next: the first _ftol leaves it
   0x0E7F). Then it loads MATCH.DLL (the .cpp files of tools/oracle/match linked with
   the 32-bit build's libopenyr.a, so the conversion's own static
   initializers run there) and hands it the fault-catching call. The cases
   and the report are the DLL's (match.cpp).

   Built and run by tools/oracle/match/run.sh. Run under Wine only while
   the game is closed. */
#include "../loader.h"

struct MatchHost {
	int (__cdecl *CallGuarded)(void *function);
	volatile DWORD *FaultCode;
	volatile DWORD *FaultEip;
	int StartupFaults;
	volatile DWORD *CallStart;
	volatile DWORD *FaultContext;
	volatile DWORD *FaultStack;
	volatile DWORD *FaultStackCount;
};

/* The watchdog: a call that runs longer than this is broken off as a fault
   with code TIMEOUT (a random field can make a loop endless). The tick the
   current guarded call started (0 between calls) is the DLL's to set.
   MATCH_TIMEOUT (seconds, default 4) sets the limit: build-win32 is
   unoptimized, and a slow multi-precision call of ours can need more. */
#define TIMEOUT_CODE 0xC0DE7140
static volatile DWORD CallStart;
static DWORD TimeoutMs = 4000;
static HANDLE MainThread;

static DWORD WINAPI watchdog(void *unused)
{
	(void)unused;
	for (;;) {
		Sleep(250);
		DWORD start = CallStart;
		/* signed: the DLL stores the tick | 1, a hair ahead of ours at
		   times, which unsigned made an age of 49 days (a call cut off as
		   it began, maybe inside the heap) */
		if (!start || (LONG)(GetTickCount() - start) < (LONG)TimeoutMs)
			continue;
		if (SuspendThread(MainThread) == (DWORD)-1)
			continue;
		CONTEXT c;
		c.ContextFlags = CONTEXT_CONTROL;
		if (CallStart == start && GetThreadContext(MainThread, &c)) {
			FaultCode = TIMEOUT_CODE;
			FaultEip = c.Eip;
			save_stack(c.Esp);
			c.Eip = (DWORD)recover_point;
			c.Esp = SavedEsp;
			SetThreadContext(MainThread, &c);
			CallStart = 0;
		}
		ResumeThread(MainThread);
	}
	return 0;
}

/* Not const: GCC 13 drops a call through a constant address. */
static int (__cdecl *volatile HeapInit)(int) = (int (__cdecl *)(int))0x7CF6B1;
static void heap_init_1(void) { HeapInit(1); }

static DWORD read32(DWORD address) { return *(DWORD *)address; }

int main(int argc, char **argv)
{
	if (argc < 3) {
		fprintf(stderr, "usage: match_host GAMEMD.EXE MATCH.DLL [FILTER...] [--runs N] [--seed N] [--nearest] [--list]\n");
		return 2;
	}
	char const *limit = getenv("MATCH_TIMEOUT");
	if (limit && atoi(limit) > 0)
		TimeoutMs = (DWORD)atoi(limit) * 1000;
	if (!map_image(argv[1]))
		return 3;
	set_cw();
	if (call_guarded((void *)heap_init_1) || call_guarded((void *)0x7D1386)) {
		fprintf(stderr, "start-up faulted: 0x%lx at 0x%lx\n", FaultCode, FaultEip);
		return 4;
	}
	int faults = 0, ran = 0;
	for (DWORD p = 0x815DA8; p < 0x815DBC; p += 4)
		if (read32(p) && call_guarded((void *)read32(p))) {
			++faults;
			set_cw();
		}
	/* .CRT$XCU: from 0x812004 to the first null word, in order. */
	for (DWORD p = 0x812004; read32(p); p += 4) {
		unsigned short cw;
		__asm__ volatile("fnstcw %0" : "=m"(cw));
		++ran;
		if (call_guarded((void *)read32(p))) {
			++faults;
			fprintf(stderr, "initializer 0x%lx faulted: 0x%lx at 0x%lx\n", read32(p), FaultCode, FaultEip);
			__asm__ volatile("fnclex\n fldcw %0" : : "m"(cw));
		}
	}
	fprintf(stderr, "%d static initializers run, %d faulted\n", ran, faults);

	HMODULE dll = LoadLibraryA(argv[2]);
	if (!dll) { fprintf(stderr, "cannot load %s (error %lu)\n", argv[2], GetLastError()); return 5; }
	typedef int (__cdecl *MainFn)(const struct MatchHost *, int, char **);
	MainFn run = (MainFn)GetProcAddress(dll, "Match_Main");
	if (!run) { fprintf(stderr, "%s has no Match_Main\n", argv[2]); return 5; }
	DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &MainThread, 0, FALSE,
	                DUPLICATE_SAME_ACCESS);
	CreateThread(NULL, 0, watchdog, NULL, 0, NULL);
	struct MatchHost host = { call_guarded, &FaultCode, &FaultEip, faults, &CallStart, FaultContext, FaultStack, &FaultStackCount };
	return run(&host, argc - 3, argv + 3);
}
