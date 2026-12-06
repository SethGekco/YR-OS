// Not a conversion, not built by default: a debugging aid for the 32-bit
// Windows build (wave 28, w28c). Linked into a test (for example through
// -DCMAKE_CXX_STANDARD_LIBRARIES=<this file's object> in a scratch tree), it
// prints the faulting address, the module base (the test executables are
// DYNAMIC_BASE: subtract the base before i686-w64-mingw32-addr2line) and an
// EBP-chain backtrace on an unhandled exception, then exits 77 instead of
// Wine starting its debugger. W28cWatch(address) sets a hardware write
// watchpoint (Dr0/Dr7) on the current thread and prints each hit's
// backtrace; both work under Wine. Compile:
//   i686-w64-mingw32-g++-posix -c -O1 tools/win32_crashfilter.cpp -o crash.o
#include <windows.h>
#include <cstdio>
static LONG WINAPI Filter(EXCEPTION_POINTERS * e)
{
	CONTEXT * c = e->ContextRecord;
	std::fprintf(stderr, "CRASH code %08lx at %08lx eip=%08lx base=%p\n",
		e->ExceptionRecord->ExceptionCode, (unsigned long)(DWORD_PTR)e->ExceptionRecord->ExceptionAddress,
		c->Eip, (void *)GetModuleHandleA(nullptr));
	if (e->ExceptionRecord->NumberParameters >= 2) std::fprintf(stderr, "  access %lu to %08lx\n", (unsigned long)e->ExceptionRecord->ExceptionInformation[0], (unsigned long)e->ExceptionRecord->ExceptionInformation[1]);
	DWORD * esp = (DWORD *)c->Esp;
	if (!IsBadReadPtr(esp, 16)) std::fprintf(stderr, "ESP %08lx %08lx %08lx %08lx\n", esp[0], esp[1], esp[2], esp[3]);
	DWORD * ebp = (DWORD *)c->Ebp;
	std::fprintf(stderr, "BT %08lx", c->Eip);
	for (int i = 0; i < 40 && ebp && !IsBadReadPtr(ebp, 8); ++i) {
		std::fprintf(stderr, " %08lx", ebp[1]);
		ebp = (DWORD *)ebp[0];
	}
	std::fprintf(stderr, "\n");
	std::fflush(stderr);
	ExitProcess(77);
}
static int const Installed = (SetUnhandledExceptionFilter(Filter), 0);
static LONG WINAPI Step(EXCEPTION_POINTERS * e)
{
	if (e->ExceptionRecord->ExceptionCode != EXCEPTION_SINGLE_STEP) return EXCEPTION_CONTINUE_SEARCH;
	CONTEXT * c = e->ContextRecord;
	std::fprintf(stderr, "WATCH hit eip=%08lx base=%p", c->Eip, (void *)GetModuleHandleA(nullptr));
	DWORD * ebp = (DWORD *)c->Ebp;
	for (int i = 0; i < 12 && ebp && !IsBadReadPtr(ebp, 8); ++i) { std::fprintf(stderr, " %08lx", ebp[1]); ebp = (DWORD *)ebp[0]; }
	std::fprintf(stderr, "\n");
	c->Dr6 = 0;
	return EXCEPTION_CONTINUE_EXECUTION;
}
extern "C" void W28cWatch(void * address)
{
	static bool added = false;
	if (!added) { AddVectoredExceptionHandler(1, Step); added = true; }
	CONTEXT ctx{};
	ctx.ContextFlags = CONTEXT_DEBUG_REGISTERS;
	ctx.Dr0 = (DWORD)(DWORD_PTR)address;
	ctx.Dr7 = 1 | (1u << 16) | (3u << 18);
	BOOL ok = SetThreadContext(GetCurrentThread(), &ctx);
	std::fprintf(stderr, "WATCH set %p ok=%d\n", address, ok);
}
