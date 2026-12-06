/* rngcount.exe NAME SECONDS RANDOM RANGED OBJECT FRAME LAST: notes each
 * call of one random generator in the running process NAME (openyr.exe or
 * gamemd-spawn.exe), so the draws of two runs of the game can be set side
 * by side by caller (tools/rngcount.sh). It attaches as a debugger and
 * puts a breakpoint on Randomizer::Random (address RANDOM) and
 * Randomizer::RandomRanged (RANGED); a call counts when the generator it
 * is called on (ECX) is OBJECT's address and the frame counter (FRAME's
 * value) is LAST or less. The addresses are as the executable's own image
 * base places them; OBJECT and FRAME are chains of tools/chain.h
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
	unsigned char Saved;
	char Kind;
};

static struct Breakpoint Points[2];

static int Poke(unsigned long address, unsigned char byte)
{
	SIZE_T done = 0;
	if (!WriteProcessMemory(Process, (void *)address, &byte, 1, &done) || done != 1) {
		return 0;
	}
	FlushInstructionCache(Process, (void *)address, 1);
	return 1;
}

static int Arm(struct Breakpoint * point)
{
	SIZE_T done = 0;
	if (!ReadProcessMemory(Process, (void const *)point->Address, &point->Saved, 1, &done) || done != 1) {
		return 0;
	}
	return Poke(point->Address, 0xCC);
}

int main(int argc, char ** argv)
{
	struct Chain object;
	struct Chain frame;
	unsigned long last;
	DWORD pid;
	DWORD end;
	DWORD stepping = 0;             /* the thread stepping over a breakpoint */
	struct Breakpoint * rearm = NULL;
	int armed = 0;
	int stopping = 0;
	DEBUG_EVENT event;

	if (argc != 8 || !Parse_Chain(argv[5], &object) || !Parse_Chain(argv[6], &frame)) {
		fprintf(stderr, "rngcount.exe NAME SECONDS RANDOM RANGED OBJECT FRAME LAST\n");
		return 2;
	}
	last = strtoul(argv[7], NULL, 10);
	pid = Find_Process(argv[1], &Delta);
	if (pid == 0) {
		fprintf(stderr, "no process %s\n", argv[1]);
		return 3;
	}
	Points[0].Address = strtoul(argv[3], NULL, 16) + Delta;
	Points[0].Kind = 'R';
	Points[1].Address = strtoul(argv[4], NULL, 16) + Delta;
	Points[1].Kind = 'G';
	Process = OpenProcess(PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION | PROCESS_QUERY_INFORMATION, FALSE, pid);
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
		if (stopping && stepping == 0) {
			break;
		}
		if (!WaitForDebugEvent(&event, 100)) {
			continue;
		}
		switch (event.dwDebugEventCode) {
		case CREATE_PROCESS_DEBUG_EVENT:
			if (event.u.CreateProcessInfo.hFile != NULL) {
				CloseHandle(event.u.CreateProcessInfo.hFile);
			}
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
			for (i = 0; i < 2; ++i) {
				if (armed && Points[i].Address == at) {
					point = &Points[i];
				}
			}
			if (record->ExceptionCode == EXCEPTION_BREAKPOINT && point == NULL) {
				/* The attach's own break (or one of the game's): arm now. */
				if (!armed && !stopping) {
					armed = Arm(&Points[0]) && Arm(&Points[1]);
					if (!armed) {
						fprintf(stderr, "cannot set the breakpoints\n");
						stopping = 1;
					}
				}
				break;
			}
			if (record->ExceptionCode == EXCEPTION_BREAKPOINT) {
				HANDLE thread = OpenThread(THREAD_GET_CONTEXT | THREAD_SET_CONTEXT, FALSE, event.dwThreadId);
				CONTEXT context;
				unsigned long target;
				unsigned long now;
				context.ContextFlags = CONTEXT_FULL;
				GetThreadContext(thread, &context);
				if (Chain_Address(&object, &target) && context.Ecx == target && Evaluate(&frame, &now)) {
					if (now > last) {
						stopping = 1;
					} else {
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
				/* Back to the breakpoint's instruction with the original
				 * byte; one step, then the breakpoint again (none once
				 * stopping: every breakpoint comes out). */
				context.Eip = point->Address;
				if (stopping) {
					Poke(Points[0].Address, Points[0].Saved);
					Poke(Points[1].Address, Points[1].Saved);
					armed = 0;
				} else {
					Poke(point->Address, point->Saved);
					context.EFlags |= 0x100;
					stepping = event.dwThreadId;
					rearm = point;
				}
				SetThreadContext(thread, &context);
				CloseHandle(thread);
				break;
			}
			if (record->ExceptionCode == EXCEPTION_SINGLE_STEP && event.dwThreadId == stepping) {
				if (armed && rearm != NULL) {
					Poke(rearm->Address, 0xCC);
				}
				stepping = 0;
				rearm = NULL;
				break;
			}
			status = DBG_EXCEPTION_NOT_HANDLED;
			break;
		}
		default:
			break;
		}
		ContinueDebugEvent(event.dwProcessId, event.dwThreadId, status);
	}
	if (armed) {
		Poke(Points[0].Address, Points[0].Saved);
		Poke(Points[1].Address, Points[1].Saved);
	}
	DebugActiveProcessStop(pid);
	fflush(stdout);
	return 0;
}
