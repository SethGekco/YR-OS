/* rngcount.exe NAME SECONDS RANDOM RANGED OBJECT FRAME LAST [FIRST]: notes
 * each call of one random generator in the running process NAME
 * (openyr.exe or gamemd-spawn.exe), so the draws of two runs of the game
 * can be set side by side by caller (tools/rngcount.sh). It attaches as a
 * debugger and puts hardware breakpoints (debug registers 0 and 1) on
 * Randomizer::Random (address RANDOM) and Randomizer::RandomRanged
 * (RANGED) in the process's first thread, the one that plays the game:
 * the generators of the other threads (the sounds') never stop there, and
 * the code is never patched. A call counts when the generator it is
 * called on (ECX) is OBJECT's address and the frame counter (FRAME's
 * value) is LAST or less and FIRST (0) or more. A breakpoint costs the
 * game time on every call, so they go in only once the frame counter
 * reads 30 frames before FIRST. The addresses are as the executable's own
 * image base places them; OBJECT and FRAME are chains of tools/chain.h
 * (OBJECT's address is taken, FRAME's value read).
 *
 *   i686-w64-mingw32-gcc -O2 -s -o rngcount.exe tools/rngcount.c
 *   wine rngcount.exe gamemd-spawn.exe 120 65c780 65c7e0 a8b230@+218 a8ed84 1
 *
 * One line a call: R (Random) or G (RandomRanged), the frame, the
 * generator's first index (Next1, +4) as the call begins, the return
 * address (as the image base places it) and, for G, its two arguments.
 * The draws a call made are the steps of Next1 to the next line (around
 * 250). It ends, taking its breakpoints out, after SECONDS or once a call
 * comes in a later frame than LAST.
 */
#include "chain.h"

struct Breakpoint
{
	unsigned long Address;
	char Kind;
};

static struct Breakpoint Points[2];
static HANDLE MainThread;   /* the process's first thread (its debug event's handle) */
static DWORD MainId;

/* Debug registers 0 and 1 on the two functions, enabled (DR7's L0 and L1:
 * breaks on execution) or not; with `step`, the trap flag as well, for one
 * instruction. The thread is stopped: in a debug event, or suspended. */
static int Set_Hardware(int enable, int step)
{
	CONTEXT context;
	context.ContextFlags = CONTEXT_DEBUG_REGISTERS | CONTEXT_CONTROL;
	if (!GetThreadContext(MainThread, &context)) {
		return 0;
	}
	context.Dr0 = Points[0].Address;
	context.Dr1 = Points[1].Address;
	context.Dr7 = enable ? 0x5 : 0;
	if (step) {
		context.EFlags |= 0x100;
	}
	context.ContextFlags = CONTEXT_DEBUG_REGISTERS | CONTEXT_CONTROL;
	return SetThreadContext(MainThread, &context);
}

/* The same outside a debug event: the thread suspended meanwhile. */
static int Set_Hardware_Running(int enable)
{
	int done;
	if (SuspendThread(MainThread) == (DWORD)-1) {
		return 0;
	}
	done = Set_Hardware(enable, 0);
	ResumeThread(MainThread);
	return done;
}

int main(int argc, char ** argv)
{
	struct Chain object;
	struct Chain frame;
	unsigned long last;
	unsigned long first = 0;
	int attached = 0;
	DWORD pid;
	DWORD end;
	int stepping = 0;           /* the first thread stepping past a breakpoint */
	int armed = 0;
	int stopping = 0;
	DEBUG_EVENT event;

	if ((argc != 8 && argc != 9) || !Parse_Chain(argv[5], &object) || !Parse_Chain(argv[6], &frame)) {
		fprintf(stderr, "rngcount.exe NAME SECONDS RANDOM RANGED OBJECT FRAME LAST [FIRST]\n");
		return 2;
	}
	last = strtoul(argv[7], NULL, 10);
	if (argc == 9) {
		first = strtoul(argv[8], NULL, 10);
	}
	pid = Find_Process(argv[1], &Delta);
	if (pid == 0) {
		fprintf(stderr, "no process %s\n", argv[1]);
		return 3;
	}
	Points[0].Address = strtoul(argv[3], NULL, 16) + Delta;
	Points[0].Kind = 'R';
	Points[1].Address = strtoul(argv[4], NULL, 16) + Delta;
	Points[1].Kind = 'G';
	Process = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
	if (Process == NULL || !DebugActiveProcess(pid)) {
		fprintf(stderr, "cannot attach to %lu\n", (unsigned long)pid);
		return 3;
	}
	DebugSetProcessKillOnExit(FALSE);
	end = GetTickCount() + (DWORD)(atof(argv[2]) * 1000.0);
	for (;;) {
		DWORD status = DBG_CONTINUE;
		if ((long)(end - GetTickCount()) <= 0) {
			stopping = 1;
		}
		if (stopping && !stepping) {
			break;
		}
		if (attached && !armed && !stopping) {
			unsigned long now;
			if (Evaluate(&frame, &now) && now + 30 >= first) {
				armed = Set_Hardware_Running(1);
				if (!armed) {
					fprintf(stderr, "cannot set the breakpoints\n");
					stopping = 1;
				}
			}
		}
		if (!WaitForDebugEvent(&event, 10)) {
			continue;
		}
		switch (event.dwDebugEventCode) {
		case CREATE_PROCESS_DEBUG_EVENT:
			if (event.u.CreateProcessInfo.hFile != NULL) {
				CloseHandle(event.u.CreateProcessInfo.hFile);
			}
			MainThread = event.u.CreateProcessInfo.hThread;
			MainId = event.dwThreadId;
			break;
		case LOAD_DLL_DEBUG_EVENT:
			if (event.u.LoadDll.hFile != NULL) {
				CloseHandle(event.u.LoadDll.hFile);
			}
			break;
		case EXIT_PROCESS_DEBUG_EVENT:
			fflush(stdout);
			return 0;
		case EXCEPTION_DEBUG_EVENT: {
			EXCEPTION_RECORD const * const record = &event.u.Exception.ExceptionRecord;
			unsigned long const at = (unsigned long)record->ExceptionAddress;
			struct Breakpoint * point = NULL;
			int i;
			if (record->ExceptionCode == EXCEPTION_BREAKPOINT) {
				/* The attach's own break (or one of the game's): the
				 * breakpoints go in from here on (above). */
				attached = MainThread != NULL;
				break;
			}
			if (record->ExceptionCode != EXCEPTION_SINGLE_STEP || event.dwThreadId != MainId) {
				status = DBG_EXCEPTION_NOT_HANDLED;
				break;
			}
			if (stepping) {
				/* One instruction past the function's start: the
				 * breakpoints again (none once stopping). */
				stepping = 0;
				armed = armed && !stopping && Set_Hardware(1, 0);
				if (!armed) {
					Set_Hardware(0, 0);
				}
				break;
			}
			for (i = 0; i < 2; ++i) {
				if (armed && Points[i].Address == at) {
					point = &Points[i];
				}
			}
			if (point == NULL) {
				status = DBG_EXCEPTION_NOT_HANDLED;
				break;
			}
			{
				CONTEXT context;
				unsigned long target;
				unsigned long now;
				context.ContextFlags = CONTEXT_FULL;
				GetThreadContext(MainThread, &context);
				if (Chain_Address(&object, &target) && context.Ecx == target && Evaluate(&frame, &now)) {
					if (now > last) {
						stopping = 1;
					} else if (now >= first) {
						unsigned long next = 0;
						unsigned long caller = 0;
						Read_Word(target + 4, &next);
						Read_Word(context.Esp, &caller);
						if (point->Kind == 'G') {
							unsigned long low = 0;
							unsigned long high = 0;
							Read_Word(context.Esp + 4, &low);
							Read_Word(context.Esp + 8, &high);
							printf("G %lu %lu %lx %ld %ld\n", now, next, caller - Delta, (long)low, (long)high);
						} else {
							printf("R %lu %lu %lx\n", now, next, caller - Delta);
						}
					}
				}
			}
			/* The breakpoint is a fault: the thread stands on the
			 * function's first instruction. It runs that one with the
			 * breakpoints off (none at all once stopping). */
			if (stopping) {
				Set_Hardware(0, 0);
				armed = 0;
			} else {
				Set_Hardware(0, 1);
				stepping = 1;
			}
			break;
		}
		default:
			break;
		}
		ContinueDebugEvent(event.dwProcessId, event.dwThreadId, status);
	}
	if (armed) {
		Set_Hardware_Running(0);
	}
	DebugActiveProcessStop(pid);
	fflush(stdout);
	return 0;
}
