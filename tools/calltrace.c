/* calltrace.exe NAME SECONDS FUNCTION FRAME FIRST LAST [LABEL=CHAIN...]:
 * notes each call of one function in the running process NAME
 * (openyr.exe or gamemd-spawn.exe) from frame FIRST to frame LAST, its
 * object's state on the way in and out, and its answer, so two runs of
 * the game can be set side by side call by call (tools/calltrace.sh).
 *
 *   i686-w64-mingw32-gcc -O2 -s -o calltrace.exe tools/calltrace.c
 *   wine calltrace.exe gamemd-spawn.exe 600 73d630 a8ed84 2860 2870 status=+bc
 *
 * It attaches as a debugger and puts a hardware breakpoint (debug
 * register 0) on FUNCTION in the process's first thread, the one that
 * plays the game; each call there puts a second one (register 1) on its
 * return address. FRAME is a chain of tools/chain.h, read for the frame
 * counter; the breakpoints go in once it reads 30 frames before FIRST.
 * The CHAINs of the labels start at the object (ECX on the way in):
 * +HEX adds, @ reads, as in tools/chain.h; a CHAIN that starts with s
 * starts at the stack pointer on the way in instead (s+4 is the first
 * argument), read on the way in only (an argument).
 *
 * Lines: "E frame object caller values..." on the way in (caller: the
 * return address as the image base places it), "X frame object answer
 * values..." on the way out (answer: EAX); a value that cannot be read is
 * "-". Calls inside calls (to 30 deep) are followed: the return
 * breakpoint is the innermost call's, the stack pointer tells its
 * return from a deeper call's.
 */
#include "chain.h"

enum { MaxLabels = 32 };

static HANDLE MainThread;   /* the process's first thread (its debug event's handle) */
static DWORD MainId;
static unsigned long Entry;
static unsigned long Return; /* the innermost pending call's return address, 0 for none */

enum { MaxDepth = 30 };

struct Pending
{
	unsigned long Return;
	unsigned long Stack;     /* the stack pointer on the way in */
	unsigned long Object;
	unsigned long Frame;
	unsigned long Arguments[32];
	int Read[32];
};

static struct Pending Pendings[MaxDepth];
static int Depth;

/* Debug registers 0 (Entry, L0) and 1 (Return, L1, when one is pending),
 * enabled or not; with `step`, the trap flag as well. The thread is
 * stopped: in a debug event, or suspended. */
static int Set_Hardware(int enable, int step)
{
	CONTEXT context;
	context.ContextFlags = CONTEXT_DEBUG_REGISTERS | CONTEXT_CONTROL;
	if (!GetThreadContext(MainThread, &context)) {
		return 0;
	}
	context.Dr0 = Entry;
	context.Dr1 = Return;
	context.Dr7 = enable ? (Return != 0 ? 0x5 : 0x1) : 0;
	if (step) {
		context.EFlags |= 0x100;
	}
	context.ContextFlags = CONTEXT_DEBUG_REGISTERS | CONTEXT_CONTROL;
	return SetThreadContext(MainThread, &context);
}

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

static struct Chain Labels[MaxLabels];
static int OnStack[MaxLabels];
static int LabelCount;

static void Print_Values(struct Pending const * call)
{
	int i;
	for (i = 0; i < LabelCount; ++i) {
		unsigned long value;
		struct Chain chain = Labels[i];
		int read;
		if (OnStack[i]) {
			value = call->Arguments[i];
			read = call->Read[i];
		} else {
			chain.Start = call->Object;
			read = Evaluate(&chain, &value);
		}
		if (read) {
			printf(" %lx", value);
		} else {
			printf(" -");
		}
	}
	printf("\n");
}

int main(int argc, char ** argv)
{
	struct Chain frame;
	unsigned long first;
	unsigned long last;
	int attached = 0;
	int armed = 0;
	int stopping = 0;
	int stepping = 0;
	DWORD pid;
	DWORD end;
	DEBUG_EVENT event;
	int i;

	if (argc < 7 || argc - 7 > MaxLabels || !Parse_Chain(argv[4], &frame)) {
		fprintf(stderr, "calltrace.exe NAME SECONDS FUNCTION FRAME FIRST LAST [LABEL=CHAIN...]\n");
		return 2;
	}
	first = strtoul(argv[5], NULL, 10);
	last = strtoul(argv[6], NULL, 10);
	for (i = 7; i < argc; ++i) {
		char text[256];
		char const * equals = strchr(argv[i], '=');
		if (equals == NULL || strlen(equals) > 200) {
			fprintf(stderr, "bad label %s\n", argv[i]);
			return 2;
		}
		/* The chain from address 0 as it is (=0), its start set to the
		 * object (or the stack pointer) at each call. */
		OnStack[LabelCount] = equals[1] == 's';
		snprintf(text, sizeof text, "=0%s", equals + 1 + OnStack[LabelCount]);
		if (!Parse_Chain(text, &Labels[LabelCount])) {
			fprintf(stderr, "bad label %s\n", argv[i]);
			return 2;
		}
		printf(LabelCount == 0 ? "# %.*s" : " %.*s", (int)(equals - argv[i]), argv[i]);
		++LabelCount;
	}
	printf("\n");
	pid = Find_Process(argv[1], &Delta);
	if (pid == 0) {
		fprintf(stderr, "no process %s\n", argv[1]);
		return 3;
	}
	Entry = strtoul(argv[3], NULL, 16) + Delta;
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
		if (armed && !stopping && Return == 0) {
			/* Past LAST without a call: done. */
			unsigned long now;
			if (Evaluate(&frame, &now) && now > last) {
				stopping = 1;
				Set_Hardware_Running(0);
				armed = 0;
				continue;
			}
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
			CONTEXT context;
			unsigned long now = 0;
			if (record->ExceptionCode == EXCEPTION_BREAKPOINT) {
				attached = MainThread != NULL;
				break;
			}
			if (record->ExceptionCode != EXCEPTION_SINGLE_STEP || event.dwThreadId != MainId) {
				status = DBG_EXCEPTION_NOT_HANDLED;
				break;
			}
			if (stepping) {
				stepping = 0;
				armed = armed && !stopping && Set_Hardware(1, 0);
				if (!armed) {
					Set_Hardware(0, 0);
				}
				break;
			}
			if (!armed || (at != Entry && (Return == 0 || at != Return))) {
				status = DBG_EXCEPTION_NOT_HANDLED;
				break;
			}
			context.ContextFlags = CONTEXT_FULL;
			GetThreadContext(MainThread, &context);
			Evaluate(&frame, &now);
			if (at == Return && Depth > 0 && context.Esp > Pendings[Depth - 1].Stack) {
				/* The innermost call has returned (a deeper call of
				 * the same place would have a lower stack). */
				struct Pending const * const call = &Pendings[--Depth];
				printf("X %lu %lx %lx", call->Frame, call->Object, (unsigned long)context.Eax);
				Print_Values(call);
				Return = Depth > 0 ? Pendings[Depth - 1].Return : 0;
			} else if (at == Entry && now > last && Depth == 0) {
				stopping = 1;
			} else if (at == Entry && now >= first && now <= last && Depth < MaxDepth) {
				struct Pending * const call = &Pendings[Depth++];
				int k;
				Read_Word(context.Esp, &call->Return);
				call->Stack = context.Esp;
				call->Object = context.Ecx;
				call->Frame = now;
				for (k = 0; k < LabelCount; ++k) {
					if (OnStack[k]) {
						struct Chain chain = Labels[k];
						chain.Start = context.Esp;
						call->Read[k] = Evaluate(&chain, &call->Arguments[k]);
					}
				}
				printf("E %lu %lx %lx", now, call->Object, call->Return - Delta);
				Print_Values(call);
				Return = call->Return;
			}
			/* A breakpoint is a fault: the thread stands on the
			 * instruction. It runs that one with the breakpoints off. */
			if (stopping && Return == 0) {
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
