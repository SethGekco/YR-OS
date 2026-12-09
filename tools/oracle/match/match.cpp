// The runner of tools/oracle/match: loaded by host.c after the executable
// is mapped and started; runs every registered case (or those the filters
// name) and prints one line per case, then every difference found.
#include "match.h"

#include <algorithm>
#include <cfenv>
#include <cmath>
#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <string>
#include <limits>
#include <vector>

#include "runtime/fpu.h"

#include <windows.h>

namespace Match {

namespace {

struct Entry
{
	unsigned Address;
	CaseFunction Function;
	char const * Name;
	int Runs;
};

std::vector<Entry> & Registry()
{
	static std::vector<Entry> entries;
	return entries;
}

Host const * TheHost = nullptr;
std::function<void()> const * Pending = nullptr;

// The stall guard: the time of the last sign of progress (a run started, a
// guarded call returned). Every call is cut off after MATCH_TIMEOUT, so a
// long silence is the harness itself stuck between calls (a call wrote
// through a random index into memory ours then walks forever). The guard
// thread then reports the case and the differences so far and ends the
// host (exit 3); run.sh starts it again after that case (`--after`).
DWORD volatile Heartbeat = 0;
unsigned volatile Stall_Case = 0;
char const * volatile Stall_Name = "";
int volatile Stall_Run = 0;
std::string const * Stall_Report = nullptr;
DWORD Stall_Ms = 180000;
HANDLE Main_Thread = nullptr;

void Write_Out(char const * text)
{
	DWORD written = 0;
	WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, static_cast<DWORD>(std::strlen(text)), &written, nullptr);
}

// Where the stuck (or faulting) thread is: its EIP, then the stack's words
// that point into match.dll's or the executable's code (callers, and stale
// words too), for i686-w64-mingw32-nm on match.dll / the ledger. Words that
// are two ASCII UTF-16 characters are left out (12-08: an environment
// block's copy on the stack looked like the executable's code).
void Write_Where(CONTEXT const & context, char const * what)
{
	HMODULE self = nullptr;
	GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
		reinterpret_cast<char const *>(&Write_Out), &self);
	unsigned const base = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(self));
	MEMORY_BASIC_INFORMATION info{};
	unsigned end = base;
	while (VirtualQuery(reinterpret_cast<void const *>(static_cast<std::uintptr_t>(end)), &info, sizeof info)
		&& info.AllocationBase == self)
		end = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(info.BaseAddress) + info.RegionSize);
	char line[160];
	std::snprintf(line, sizeof line, "  %s EIP 0x%08lX (match.dll at 0x%08X..0x%08X); code words on the stack:", what,
		static_cast<unsigned long>(context.Eip), base, end);
	Write_Out(line);
	unsigned const * sp = reinterpret_cast<unsigned const *>(static_cast<std::uintptr_t>(context.Esp));
	int shown = 0;
	for (int i = 0; i < 4096 && shown < 24; ++i) {
		if (!Readable(static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(sp + i)), 4))
			break;
		unsigned const word = sp[i];
		if ((word & 0xFF80FF80u) == 0)
			continue; // two ASCII UTF-16 characters
		if ((word >= base && word < end) || (word >= 0x401000u && word < 0x7E0000u)) {
			std::snprintf(line, sizeof line, " %08X", word);
			Write_Out(line);
			++shown;
		}
	}
	Write_Out("\n");
}

// MATCH_PROBE=ADDR[,ADDR...] with MATCH_PROBE_RUN=N: an int3 at each
// address (the executable's, or +0xOFF in match.dll as nm shows it less the
// image base) while run N of each case runs; each hit prints the registers,
// ST(0) and 8 stack words (200 hits a run at most). Both sides' paths
// through one input, to find the branch where they part (12-09).
struct Probe
{
	unsigned Address;
	unsigned char Saved;
};
std::vector<Probe> Probes;
unsigned volatile Probe_Pending = 0; // a probe to put back after one step
int Probe_Hits = 0;
int Probe_Run = -1;
// MATCH_WATCH=ADDR: a write watch (DR0, 4 bytes) set at the run's first
// probe hit; each write while armed prints where it happened (the
// instruction after the write) and the word's new value.
unsigned Watch_Address = 0;
bool volatile Watch_Set = false;
bool volatile Probes_On = false;

void Probe_Write(unsigned address, unsigned char byte)
{
	void * const at = reinterpret_cast<void *>(static_cast<std::uintptr_t>(address));
	DWORD old = 0;
	VirtualProtect(at, 1, PAGE_EXECUTE_READWRITE, &old);
	*static_cast<unsigned char volatile *>(at) = byte;
	VirtualProtect(at, 1, old, &old);
	FlushInstructionCache(GetCurrentProcess(), at, 1);
}

LONG CALLBACK Probe_Fault(EXCEPTION_POINTERS * e)
{
	DWORD const code = e->ExceptionRecord->ExceptionCode;
	CONTEXT * const r = e->ContextRecord;
	if (code == EXCEPTION_SINGLE_STEP && Watch_Address && (r->Dr6 & 1)) {
		r->Dr6 = 0;
		if (Probes_On && Probe_Hits++ < 200) {
			std::printf("    watch 0x%08X written before 0x%08lX: now 0x%08X; esp %08lX stack", Watch_Address, r->Eip,
				*reinterpret_cast<unsigned const *>(static_cast<std::uintptr_t>(Watch_Address)), r->Esp);
			for (int i = 0; i < 12; ++i)
				if (Readable(static_cast<unsigned>(r->Esp) + 4 * i, 4))
					std::printf(" %08X", reinterpret_cast<unsigned const *>(static_cast<std::uintptr_t>(r->Esp))[i]);
			std::printf("\n");
			std::fflush(stdout);
		}
		if (!Probe_Pending)
			return EXCEPTION_CONTINUE_EXECUTION;
	}
	if (code == EXCEPTION_SINGLE_STEP && Probe_Pending) {
		Probe_Write(Probe_Pending, 0xCC);
		Probe_Pending = 0;
		return EXCEPTION_CONTINUE_EXECUTION;
	}
	if (code != EXCEPTION_BREAKPOINT)
		return EXCEPTION_CONTINUE_SEARCH;
	unsigned const at = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(e->ExceptionRecord->ExceptionAddress));
	for (Probe const & p : Probes) {
		if (p.Address != at && p.Address + 1 != at)
			continue;
		if (Probe_Hits++ < 200) {
			long double st0 = 0;
			std::memcpy(&st0, r->FloatSave.RegisterArea, 10);
			std::printf("    probe 0x%08X: eax %08lX ebx %08lX ecx %08lX edx %08lX esi %08lX edi %08lX ebp %08lX "
				"esp %08lX st0 %.17Lg stack", p.Address, r->Eax, r->Ebx, r->Ecx, r->Edx, r->Esi, r->Edi, r->Ebp, r->Esp,
				st0);
			for (int i = 0; i < 8; ++i)
				if (Readable(static_cast<unsigned>(r->Esp) + 4 * i, 4))
					std::printf(" %08X", reinterpret_cast<unsigned const *>(static_cast<std::uintptr_t>(r->Esp))[i]);
			std::printf("\n");
			std::fflush(stdout);
		}
		if (Watch_Address && !Watch_Set) {
			r->Dr0 = Watch_Address;
			r->Dr7 = (r->Dr7 & ~0xF0003u) | 0x1u | (1u << 16) | (3u << 18); // L0, on writes, 4 bytes
			Watch_Set = true;
		}
		Probe_Write(p.Address, p.Saved);
		r->Eip = p.Address;
		r->EFlags |= 0x100; // one step, then the probe goes back
		Probe_Pending = p.Address;
		return EXCEPTION_CONTINUE_EXECUTION;
	}
	return EXCEPTION_CONTINUE_SEARCH;
}

void Probes_Read()
{
	char const * const list = std::getenv("MATCH_PROBE");
	char const * const run = std::getenv("MATCH_PROBE_RUN");
	if (!list || !run)
		return;
	Probe_Run = std::atoi(run);
	if (char const * const watch = std::getenv("MATCH_WATCH"))
		Watch_Address = static_cast<unsigned>(std::strtoul(watch, nullptr, 16));
	HMODULE self = nullptr;
	GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
		reinterpret_cast<char const *>(&Probe_Write), &self);
	unsigned const base = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(self));
	for (char const * p = list; *p;) {
		bool const relative = *p == '+';
		char * end = nullptr;
		unsigned long const value = std::strtoul(p + relative, &end, 16);
		if (end == p + relative)
			break;
		Probes.push_back(Probe{relative ? base + static_cast<unsigned>(value) : static_cast<unsigned>(value), 0});
		p = *end == ',' ? end + 1 : end;
	}
	AddVectoredExceptionHandler(1, &Probe_Fault);
	std::printf("probes for run %d:", Probe_Run);
	for (Probe const & p : Probes)
		std::printf(" 0x%08X", p.Address);
	std::printf("\n");
}

void Probes_Arm(bool on)
{
	for (Probe & p : Probes) {
		unsigned char volatile * const at = reinterpret_cast<unsigned char volatile *>(static_cast<std::uintptr_t>(p.Address));
		if (on) {
			p.Saved = *at;
			Probe_Write(p.Address, 0xCC);
		} else {
			Probe_Write(p.Address, p.Saved);
		}
	}
	Probe_Pending = 0;
	Probe_Hits = 0;
	Probes_On = on;
}

void Write_Where()
{
	char line[96];
	if (!Main_Thread) {
		Write_Out("  (the main thread is not known)\n");
		return;
	}
	if (SuspendThread(Main_Thread) == static_cast<DWORD>(-1)) {
		DWORD const error = GetLastError();
		DWORD code = 0;
		GetExitCodeThread(Main_Thread, &code);
		std::snprintf(line, sizeof line, "  (the main thread could not be suspended: error %lu; its exit code 0x%lX%s)\n",
			error, code, code == STILL_ACTIVE ? ", still running" : ", it has ended");
		Write_Out(line);
		return;
	}
	CONTEXT context{};
	context.ContextFlags = CONTEXT_FULL;
	if (GetThreadContext(Main_Thread, &context)) {
		Write_Where(context, "stuck at");
	} else {
		std::snprintf(line, sizeof line, "  (the main thread's context could not be read: error %lu)\n", GetLastError());
		Write_Out(line);
	}
}

// A fault on the guard's threads (the loader's handler takes only the
// guarded calls' thread): the report's writer ends, the guard ends the host
// as a stall all the same.
DWORD volatile Guard_Thread = 0, Writer_Thread = 0;
LONG CALLBACK Guard_Fault(EXCEPTION_POINTERS * e)
{
	DWORD const code = e->ExceptionRecord->ExceptionCode;
	if (code == 0x406D1388 || code == DBG_PRINTEXCEPTION_C)
		return EXCEPTION_CONTINUE_SEARCH;
	DWORD const self = GetCurrentThreadId();
	if (self == Writer_Thread)
		ExitThread(2);
	if (self == Guard_Thread) {
		char line[64];
		std::snprintf(line, sizeof line, "\n(the stall guard faulted)\nSTALLED 0x%06X\n", Stall_Case);
		Write_Out(line);
		TerminateProcess(GetCurrentProcess(), 3);
	}
	return EXCEPTION_CONTINUE_SEARCH;
}

// The differences so far, by their size (the stuck thread may hold the
// string mid-change): only what is readable is written.
DWORD WINAPI Write_Stall_Report(void *)
{
	Writer_Thread = GetCurrentThreadId();
	char const * const data = Stall_Report->data();
	std::size_t const size = Stall_Report->size();
	Write_Out("\nDifferences:\n");
	if (size < (64u << 20) && Readable(static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(data)), static_cast<unsigned>(size))) {
		DWORD written = 0;
		WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), data, static_cast<DWORD>(size), &written, nullptr);
	} else {
		Write_Out("(not readable)\n");
	}
	return 0;
}

DWORD WINAPI Stall_Guard(void *)
{
	Guard_Thread = GetCurrentThreadId();
	AddVectoredExceptionHandler(1, &Guard_Fault);
	for (;;) {
		Sleep(1000);
		DWORD const beat = Heartbeat;
		// signed: a beat stored as the tick | 1 can be a hair ahead of now
		if (beat == 0 || static_cast<LONG>(GetTickCount() - beat) < static_cast<LONG>(Stall_Ms))
			continue;
		// stdio may be held by the stuck thread: straight to the handle
		char line[320];
		std::snprintf(line, sizeof line,
			"0x%06X  %-48s STALLED in run %d (no progress for %lu s outside a call; the host ends here)\n",
			Stall_Case, Stall_Name, Stall_Run, static_cast<unsigned long>(Stall_Ms / 1000));
		Write_Out(line);
		Write_Where();
		// The report from a thread of its own, given 15 s: writing it once
		// spun forever (12-08: the guard looped after "Differences:", the
		// host never ended). The host ends whatever that thread does.
		if (Stall_Report && !Stall_Report->empty()) {
			HANDLE const writer = CreateThread(nullptr, 0, &Write_Stall_Report, nullptr, 0, nullptr);
			if (writer) {
				if (WaitForSingleObject(writer, 15000) != WAIT_OBJECT_0)
					Write_Out("\n(the report's writing did not end)\n");
				CloseHandle(writer);
			}
		}
		std::snprintf(line, sizeof line, "STALLED 0x%06X\n", Stall_Case);
		Write_Out(line);
		TerminateProcess(GetCurrentProcess(), 3);
		ExitProcess(3);
	}
}

// A fault in the host's own code outside any guarded call (the loader's
// handler takes only those): reported like a stall, and the host ends
// (run.sh starts it again after that case). Unhandled, Wine started its
// debugger, and the host hung there (12-08: every types case "stalled" in
// run 1 with an environment block on the stack).
LONG WINAPI Outside_Fault(EXCEPTION_POINTERS * e)
{
	EXCEPTION_RECORD const & r = *e->ExceptionRecord;
	char line[320];
	std::snprintf(line, sizeof line,
		"0x%06X  %-48s FAULTED in run %d outside a call (exception 0x%08lX, address 0x%08lX; the host ends here)\n",
		Stall_Case, Stall_Name, Stall_Run, static_cast<unsigned long>(r.ExceptionCode),
		static_cast<unsigned long>(r.NumberParameters >= 2 ? r.ExceptionInformation[1] : 0));
	Write_Out(line);
	Write_Where(*e->ContextRecord, "at");
	if (Stall_Report && !Stall_Report->empty()) {
		HANDLE const writer = CreateThread(nullptr, 0, &Write_Stall_Report, nullptr, 0, nullptr);
		if (writer) {
			if (WaitForSingleObject(writer, 15000) != WAIT_OBJECT_0)
				Write_Out("\n(the report's writing did not end)\n");
			CloseHandle(writer);
		}
	}
	std::snprintf(line, sizeof line, "STALLED 0x%06X\n", Stall_Case);
	Write_Out(line);
	TerminateProcess(GetCurrentProcess(), 3);
	return EXCEPTION_EXECUTE_HANDLER;
}

void __cdecl Trampoline()
{
	(*Pending)();
}

struct FloatState
{
	unsigned short X87;
	unsigned Sse;
};

FloatState Save_Float()
{
	FloatState state;
	__asm__ volatile("fnstcw %0" : "=m"(state.X87));
	__asm__ volatile("stmxcsr %0" : "=m"(state.Sse));
	return state;
}

void Restore_Float(FloatState const & state)
{
	// fninit too: a call broken off may leave values on the x87 stack.
	__asm__ volatile("fninit\n fldcw %0" : : "m"(state.X87));
	unsigned sse = state.Sse;
	__asm__ volatile("ldmxcsr %0" : : "m"(sse));
}

// Room kept below the stack's guard page for the handler of a stack
// overflow (an endless recursion from a random field) and the way back to
// recover_point.
ULONG constexpr Stack_Guarantee = 0x10000;

// After a stack overflow the main thread's stack has no guard page left
// (Wine turns the guaranteed pages plain, as Windows does): the next
// overflow ran into the last page with no room to raise it, and Wine ended
// the thread (12-09: AircraftClass::SetDestination "stalled" in run 217,
// the host's main thread gone, exit code 0). A guard again at the top of
// the guaranteed pages, as _resetstkoflw puts one back.
void Reset_Stack_Guard()
{
	char const * const teb = reinterpret_cast<char const *>(NtCurrentTeb());
	char * const bottom = *reinterpret_cast<char * const *>(teb + 0xE0C); // DeallocationStack
	ULONG guarantee = 0; // 0 asks for the current one and changes nothing
	SetThreadStackGuarantee(&guarantee);
	ULONG constexpr page = 0x1000;
	DWORD old = 0;
	VirtualProtect(bottom + page + (guarantee > page ? guarantee : page), page, PAGE_READWRITE | PAGE_GUARD, &old);
}

// One guarded call; true when it returned.
bool Guarded(std::function<void()> const & call)
{
	Pending = &call;
	*TheHost->CallStart = GetTickCount() | 1;
	bool const faulted = TheHost->CallGuarded(reinterpret_cast<void *>(&Trampoline)) != 0;
	*TheHost->CallStart = 0;
	Pending = nullptr;
	Heartbeat = GetTickCount() | 1;
	if (faulted && *TheHost->FaultCode == STATUS_STACK_OVERFLOW)
		Reset_Stack_Guard();
	static bool const trace = std::getenv("MATCH_TRACE") != nullptr;
	if (faulted && trace) {
		std::fprintf(stderr, "trace:   fault 0x%08lX at 0x%08lX\n", static_cast<unsigned long>(*TheHost->FaultCode),
			static_cast<unsigned long>(*TheHost->FaultEip));
		std::fflush(stderr);
	}
	return !faulted;
}

} // namespace

bool Guarded_Call(std::function<void()> const & call)
{
	return Guarded(call);
}

std::uint64_t Generator::Next()
{
	std::uint64_t z = (State += 0x9E3779B97F4A7C15ull);
	z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
	z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
	return z ^ (z >> 31);
}

int Generator::Range(int low, int high)
{
	std::uint64_t const span = static_cast<std::uint64_t>(static_cast<std::int64_t>(high) - low) + 1;
	return static_cast<int>(low + static_cast<std::int64_t>(Next() % span));
}

double Generator::Uniform(double low, double high)
{
	return low + (high - low) * (static_cast<double>(Next() >> 11) / 9007199254740992.0);
}

int Generator::AnyInt()
{
	static int const edges[] = {0, 1, -1, 2, -2, 3, 7, 8, 15, 16, 31, 32, 127, 128, 255, 256, -128, -255, -256,
		0x7FFF, 0x8000, 0xFFFF, 0x10000, -0x7FFF, -0x8000, -0x10000, 0x7FFFFFFF, -0x7FFFFFFF - 1, 0x7FFFFFFE,
		-0x7FFFFFFF, 1000, -1000, 1 << 20, 1 << 30};
	switch (Range(0, 3)) {
	case 0: return edges[Next() % (sizeof edges / sizeof edges[0])];
	case 1: return Range(-300, 300);
	case 2: return Range(-100000, 100000);
	default: return static_cast<int>(Bits());
	}
}

short Generator::AnyShort()
{
	static short const edges[] = {0, 1, -1, 2, -2, 127, 128, 255, 256, -128, -256, 0x3FFF, 0x4000, 0x7FFF, -0x7FFF,
		-0x8000, 0x2000, -0x2000};
	switch (Range(0, 2)) {
	case 0: return edges[Next() % (sizeof edges / sizeof edges[0])];
	case 1: return static_cast<short>(Range(-300, 300));
	default: return static_cast<short>(Bits());
	}
}

double Generator::AnyDouble()
{
	double const inf = std::numeric_limits<double>::infinity();
	static double const edges[] = {0.0, -0.0, 1.0, -1.0, 0.5, -0.5, 2.0, -2.0, 3.141592653589793, -3.141592653589793,
		6.283185307179586, 1.5707963267948966, -1.5707963267948966, 0.1, 1e-300, -1e-300, 1e300, -1e300, 4.9e-324,
		2.2250738585072014e-308, 1.7976931348623157e308, 65536.0, 256.0, 1e9, -1e9, 0.999999999, 1.000000001};
	switch (Range(0, 9)) {
	case 0:
	case 1: return edges[Next() % (sizeof edges / sizeof edges[0])];
	case 2: {
		int const k = Range(0, 2);
		return k == 0 ? inf : k == 1 ? -inf : std::numeric_limits<double>::quiet_NaN();
	}
	case 3:
	case 4:
	case 5: return Uniform(-10.0, 10.0);
	case 6:
	case 7: return Uniform(-1e6, 1e6);
	case 8: return static_cast<double>(Range(-100000, 100000));
	default: {
		std::uint64_t bits = Next();
		double value;
		std::memcpy(&value, &bits, 8);
		return value;
	}
	}
}

float Generator::AnyFloat()
{
	if (Range(0, 9) == 9) {
		unsigned bits = Bits();
		float value;
		std::memcpy(&value, &bits, 4);
		return value;
	}
	return static_cast<float>(AnyDouble());
}

void Generator::Fill(void * bytes, std::size_t count)
{
	unsigned char * p = static_cast<unsigned char *>(bytes);
	for (std::size_t i = 0; i < count; ++i)
		p[i] = static_cast<unsigned char>(Next() >> 56);
}

void Context::Note(char const * format, ...)
{
	char text[1024];
	va_list list;
	va_start(list, format);
	std::vsnprintf(text, sizeof text, format, list);
	va_end(list);
	if (!Inputs.empty())
		Inputs += "; ";
	Inputs += text;
}

bool Context::Theirs(std::function<void()> const & call)
{
	FloatState const ours = Save_Float();
	unsigned short const game = 0x0E7F; // WinMain's, and _ftol's from _cinit on
	__asm__ volatile("fninit\n fldcw %0" : : "m"(game));
	// What the case does with the answer inside the call (a float store)
	// rounds as the game's caller would: toward zero.
	unsigned const chop = 0x7F80;
	__asm__ volatile("ldmxcsr %0" : : "m"(chop));
	bool const returned = Guarded(call);
	Restore_Float(ours);
	if (!returned) {
		Skipped = true;
		Timeouts += *TheHost->FaultCode == Timeout_Code;
		if (!FirstFault) {
			FirstFault = *TheHost->FaultCode;
			FirstFaultEip = *TheHost->FaultEip;
			for (int i = 0; i < 40; ++i)
				FirstFaultContext[i] = TheHost->FaultContext[i];
		}
	}
	return returned;
}

bool Context::Ours(std::function<void()> const & call)
{
	FloatState const saved = Save_Float();
	// A C++ exception of ours (a ComError where the executable answers an
	// HRESULT) is caught here, inside our own frames, not left to unwind
	// through the host's.
	bool threw = false;
	std::string what;
	bool const returned = Guarded([&] {
		try {
			call();
		} catch (std::exception const & e) {
			threw = true;
			what = e.what();
		} catch (...) {
			threw = true;
		}
	});
	unsigned long const code = *TheHost->FaultCode, eip = *TheHost->FaultEip;
	Restore_Float(saved);
	if (returned && threw) {
		Differ("the call", "returns", what.empty() ? "throws a C++ exception" : "throws a C++ exception: " + what);
		return false;
	}
	if (!returned) {
		Timeouts += code == Timeout_Code;
		char text[112];
		// an address in match.dll also as its offset there (nm: the file's
		// image base plus it), as the DLL loads at another base each time
		char where[48] = "";
		HMODULE module = nullptr;
		HMODULE self = nullptr;
		GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
			reinterpret_cast<char const *>(&Restore_Float), &self);
		if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
				reinterpret_cast<char const *>(static_cast<std::uintptr_t>(eip)), &module)
			&& module == self)
			std::snprintf(where, sizeof where, ", match.dll+0x%lx",
				static_cast<unsigned long>(eip - reinterpret_cast<std::uintptr_t>(self)));
		if (code == Timeout_Code)
			std::snprintf(text, sizeof text, "still running after 4 s (at 0x%lx%s)", eip, where);
		else
			std::snprintf(text, sizeof text, "fault 0x%lx at 0x%lx%s", code, eip, where);
		Differ("the call", "returns", text);
		static bool const regs = std::getenv("MATCH_FAULTREGS") != nullptr;
		if (regs && self) {
			// The conversion's callers: the stack's words in match.dll (as
			// offsets, for nm) or the executable's code, up from the fault.
			MEMORY_BASIC_INFORMATION info{};
			std::uintptr_t const base = reinterpret_cast<std::uintptr_t>(self);
			std::uintptr_t end = base;
			while (VirtualQuery(reinterpret_cast<void const *>(end), &info, sizeof info) && info.AllocationBase == self)
				end = reinterpret_cast<std::uintptr_t>(info.BaseAddress) + info.RegionSize;
			std::printf("    run %d, the conversion's stack:", Run);
			unsigned long const count = *TheHost->FaultStackCount;
			int shown = 0;
			for (unsigned long i = 0; i < count && shown < 48; ++i) {
				unsigned long const word = TheHost->FaultStack[i];
				if (word >= base && word < end) {
					std::printf(" +%lx", static_cast<unsigned long>(word - base));
					++shown;
				} else if (word >= 0x401000u && word < 0x7E0000u && (word & 0xFF80FF80u) != 0) {
					std::printf(" %06lx", word);
					++shown;
				}
			}
			std::printf("\n");
		}
	}
	return returned;
}

void Context::Expect_Bytes(char const * what, void const * theirs, void const * ours, std::size_t count)
{
	if (std::memcmp(theirs, ours, count) == 0)
		return;
	unsigned char const * a = static_cast<unsigned char const *>(theirs);
	unsigned char const * b = static_cast<unsigned char const *>(ours);
	std::size_t first = 0;
	while (a[first] == b[first])
		++first;
	std::size_t const from = first & ~std::size_t{15};
	std::size_t const length = std::min<std::size_t>(32, count - from);
	char label[160];
	std::snprintf(label, sizeof label, "%s (first at +0x%zx, bytes from +0x%zx)", what, first, from);
	Differ(label, Hex(a + from, length), Hex(b + from, length));
}

void Context::Expect_String(char const * what, char const * theirs, char const * ours)
{
	if (std::strcmp(theirs, ours) != 0)
		Differ(what, std::string("\"") + theirs + "\"", std::string("\"") + ours + "\"");
}

namespace {
// known.txt: ADDRESS<TAB>WHAT<TAB>why — a difference the conversion keeps
// on purpose (the executable stores garbage there, say). ADDRESS * is a
// field of any object a call makes (the constructor leaves it to the
// heap's old bytes, which differ between the two heaps): WHAT is the
// field's name, the end of the reported one, optionally "& 0xMASK" to
// compare only the bits the constructor writes. ADDRESS `any` is a field
// of any object in any case (a word that carries no data: CDTimerClass's
// clock).
struct Known_Row
{
	bool Every = false;   // ADDRESS any
	bool Any = false;     // ADDRESS *
	unsigned Address = 0;
	std::string What;
	unsigned long long Mask = 0; // 0: the whole value differs on purpose
};
std::vector<Known_Row> & Known_List()
{
	static std::vector<Known_Row> list;
	return list;
}
void Load_Known(char const * path)
{
	FILE * f = std::fopen(path, "r");
	if (!f)
		return;
	char line[1024];
	while (std::fgets(line, sizeof line, f)) {
		bool const every = std::strncmp(line, "any\t", 4) == 0;
		if (line[0] != '0' && line[0] != '*' && !every)
			continue;
		char * tab = std::strchr(line, '\t');
		if (!tab)
			continue;
		char * end = std::strchr(tab + 1, '\t');
		if (!end)
			end = tab + 1 + std::strcspn(tab + 1, "\r\n");
		Known_Row row;
		row.Every = every;
		row.Any = line[0] == '*';
		row.Address = row.Any || every ? 0 : static_cast<unsigned>(std::strtoul(line, nullptr, 16));
		row.What.assign(tab + 1, end);
		std::size_t const amp = row.What.find(" & 0x");
		if (amp != std::string::npos) {
			row.Mask = std::strtoull(row.What.c_str() + amp + 3, nullptr, 16);
			row.What.resize(amp);
		}
		Known_List().push_back(row);
	}
	std::fclose(f);
}
bool Is_Known(Known_Row const & k, unsigned address, std::string const & what, std::string const & theirs,
	std::string const & ours)
{
	if (k.Every) {
		// that field wherever it is
		std::string const tail = "> " + k.What;
		if (what != k.What
			&& (what.size() < tail.size() || what.compare(what.size() - tail.size(), tail.size(), tail) != 0))
			return false;
	} else if (k.Any) {
		// only inside an object made by the call, and only that field
		std::string const tail = "> " + k.What;
		if (what.find("(made by the call) >") == std::string::npos || what.size() < tail.size()
			|| what.compare(what.size() - tail.size(), tail.size(), tail) != 0)
			return false;
	} else if (k.Address != address || k.What != what) {
		return false;
	}
	if (k.Mask == 0)
		return true;
	// the values are reported as "N (0xN)"
	unsigned long long const t = std::strtoull(theirs.c_str(), nullptr, 0);
	unsigned long long const o = std::strtoull(ours.c_str(), nullptr, 0);
	return ((t ^ o) & k.Mask) == 0;
}
} // namespace

void Context::Differ(char const * what, std::string const & theirs, std::string const & ours)
{
	for (auto const & k : Known_List())
		if (Is_Known(k, Address, what, theirs, ours)) {
			++Known;
			return;
		}
	if (Run != LastDifferingRun) {
		LastDifferingRun = Run;
		++DifferingRuns;
	}
	if (Differences++ < 3) {
		First += "    run " + std::to_string(Run) + ": " + what + ": the executable " + theirs + ", the conversion "
			+ ours + "\n      inputs: " + (Inputs.empty() ? "(none)" : Inputs) + "\n";
		// MATCH_PEEK=0xADDR[,0xADDR...]: the executable's words there at
		// a difference (its data the headers do not place, which a stray
		// write may have changed)
		if (char const * const peek = std::getenv("MATCH_PEEK")) {
			std::string words = "      the executable's words:";
			for (char const * p = peek; *p;) {
				char * end = nullptr;
				unsigned long const at = std::strtoul(p, &end, 0);
				if (end == p)
					break;
				char text[40];
				if (Readable(static_cast<unsigned>(at), 4))
					std::snprintf(text, sizeof text, " [0x%lX] 0x%08X", at,
						*reinterpret_cast<unsigned const *>(static_cast<std::uintptr_t>(at)));
				else
					std::snprintf(text, sizeof text, " [0x%lX] unreadable", at);
				words += text;
				p = *end == ',' ? end + 1 : end;
			}
			First += words + "\n";
		}
	}
}

std::string Context::Hex(void const * bytes, std::size_t count)
{
	std::string text;
	char two[4];
	for (std::size_t i = 0; i < count; ++i) {
		std::snprintf(two, sizeof two, "%02x", static_cast<unsigned char const *>(bytes)[i]);
		if (i && i % 4 == 0)
			text += ' ';
		text += two;
	}
	return text;
}

// The address space left to the host: the free regions' sum (the
// largest into `largest`). A call the executable faults in leaks what it
// allocated (12-09: DrawCachedVoxel's buffers took 1.8 GB in 300 runs, and
// the cases after it got null from the executable's allocator, their
// vectors' images null: differences of no case's making).
std::size_t Free_Address_Space(std::size_t & largest)
{
	std::size_t free = 0;
	largest = 0;
	MEMORY_BASIC_INFORMATION m;
	for (char * at = nullptr; VirtualQuery(at, &m, sizeof m) == sizeof m;) {
		if (m.State == MEM_FREE) {
			free += m.RegionSize;
			largest = m.RegionSize > largest ? m.RegionSize : largest;
		}
		char * const next = static_cast<char *>(m.BaseAddress) + m.RegionSize;
		if (next <= at)
			break;
		at = next;
	}
	return free;
}

Registration::Registration(unsigned address, CaseFunction function, char const * name, int runs)
{
	Registry().push_back(Entry{address, function, name, runs});
}

unsigned char * Arena_Reserve(std::size_t bytes)
{
	std::size_t const page = 0x1000;
	std::size_t const size = (bytes + page - 1) & ~(page - 1);
	void * const base = VirtualAlloc(nullptr, size + page, MEM_RESERVE, PAGE_NOACCESS);
	if (!base)
		return nullptr;
	if (!VirtualAlloc(base, size, MEM_COMMIT, PAGE_READWRITE)) {
		VirtualFree(base, 0, MEM_RELEASE);
		return nullptr;
	}
	return static_cast<unsigned char *>(base);
}

void Arena_Free(unsigned char * base)
{
	if (base)
		VirtualFree(base, 0, MEM_RELEASE);
}

void Trace_Step(char const * step)
{
	static bool const trace = std::getenv("MATCH_TRACE") != nullptr;
	if (trace) {
		std::fprintf(stderr, "trace:   %s\n", step);
		std::fflush(stderr);
	}
}

bool Readable(unsigned address, unsigned size)
{
	unsigned const end = address + size;
	if (address < 0x10000 || end < address)
		return false;
	while (address < end) {
		MEMORY_BASIC_INFORMATION info;
		if (!VirtualQuery(reinterpret_cast<void const *>(static_cast<std::uintptr_t>(address)), &info, sizeof info)
			|| info.State != MEM_COMMIT || (info.Protect & (PAGE_GUARD | PAGE_NOACCESS))
			|| !(info.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ
				| PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)))
			return false;
		unsigned const next = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(info.BaseAddress) + info.RegionSize);
		if (next <= address)
			return false;
		address = next;
	}
	return true;
}

} // namespace Match

extern "C" __declspec(dllexport) int __cdecl Match_Main(Match::Host const * host, int argc, char ** argv)
{
	using namespace Match;
	TheHost = host;
	{
		ULONG guarantee = Stack_Guarantee;
		SetThreadStackGuarantee(&guarantee);
	}
	std::vector<char const *> filters;
	int runs = 0;
	std::uint64_t seed = 1;
	bool nearest = false, list = false;
	unsigned after = 0; // --after ADDR: only the cases past it (run.sh after a stall)
	bool resumed = false;
	for (int i = 0; i < argc; ++i) {
		std::string const a = argv[i];
		if (a == "--runs" && i + 1 < argc)
			runs = std::atoi(argv[++i]);
		else if (a == "--seed" && i + 1 < argc)
			seed = std::strtoull(argv[++i], nullptr, 0);
		else if (a == "--nearest")
			nearest = true;
		else if (a == "--list")
			list = true;
		else if (a == "--known" && i + 1 < argc)
			Load_Known(argv[++i]);
		else if (a == "--after" && i + 1 < argc)
			after = static_cast<unsigned>(std::strtoul(argv[++i], nullptr, 16));
		else
			filters.push_back(argv[i]);
	}
	if (!nearest)
		FPU::Set_Chop_Mode();

	std::vector<Entry> cases = Registry();
	std::stable_sort(cases.begin(), cases.end(), [](Entry const & a, Entry const & b) { return a.Address < b.Address; });
	int ran = 0, differ = 0, skippedAll = 0, notRun = 0;
	std::string report;
	if (char const * stall = std::getenv("MATCH_STALL"))
		Stall_Ms = static_cast<DWORD>(std::atoi(stall)) * 1000;
	if (!list)
		SetUnhandledExceptionFilter(&Outside_Fault);
	if (!list)
		Probes_Read();
	if (!list && Stall_Ms > 0) {
		Stall_Report = &report;
		// the pseudo handle's own (full) access: Wine refused SuspendThread
		// on a handle asked for THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT
		// (error 5), so no stall report had said where the host was stuck
		DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &Main_Thread, 0, FALSE,
			DUPLICATE_SAME_ACCESS);
		CloseHandle(CreateThread(nullptr, 0, &Stall_Guard, nullptr, 0, nullptr));
	}
	for (Entry const & e : cases) {
		if (after != 0 && e.Address <= after) {
			resumed = true;
			continue;
		}
		if (!filters.empty()) {
			bool wanted = false;
			for (char const * f : filters)
				wanted = wanted || std::strstr(e.Name, f) || std::strtoul(f, nullptr, 16) == e.Address;
			if (!wanted)
				continue;
		}
		if (list) {
			std::printf("0x%06X  %s\n", e.Address, e.Name);
			continue;
		}
		Context c(seed * 0x9E3779B97F4A7C15ull ^ e.Address);
		c.Address = e.Address;
		int n = runs > 0 ? runs : e.Runs;
		int skipped = 0;
		std::size_t lowSpace = 0; // the MB left when the address space ran low
		static bool const trace = std::getenv("MATCH_TRACE") != nullptr; // each run, to find a stall
		static bool const heapcheck = std::getenv("MATCH_HEAPCHECK") != nullptr;
		for (int r = 0; r < n && !c.Unrunnable; ++r) {
			c.Run = r;
			Stall_Case = e.Address;
			Stall_Name = e.Name;
			Stall_Run = r;
			Heartbeat = GetTickCount() | 1;
			if (trace) {
				// the address space left (free regions, the largest), to
				// see a leak run the process out of it
				std::size_t largest = 0;
				std::size_t const free = Free_Address_Space(largest);
				std::fprintf(stderr, "trace: 0x%06X run %d at %lu ms (%lu MB free, %lu MB the largest)\n", e.Address, r,
					static_cast<unsigned long>(GetTickCount()), static_cast<unsigned long>(free >> 20),
					static_cast<unsigned long>(largest >> 20));
				std::fflush(stderr);
			}
			c.Inputs.clear();
			c.Skipped = false;
			bool const probing = r == Probe_Run && !Probes.empty();
			if (probing) {
				std::printf("0x%06X run %d, probes armed\n", e.Address, r);
				Probes_Arm(true);
			}
			e.Function(c);
			if (probing) {
				Probes_Arm(false);
				std::printf("0x%06X run %d, probes off (inputs: %s)\n", e.Address, r, c.Inputs.c_str());
			}
			skipped += c.Skipped;
			if (heapcheck) {
				// MATCH_HEAPCHECK: every heap of the process checked after
				// each run, to find the run that damaged one (a later
				// allocation then loops: the stall guard's report)
				HANDLE heaps[64];
				DWORD const count = GetProcessHeaps(64, heaps);
				for (DWORD h = 0; h < count && h < 64; ++h)
					if (!HeapValidate(heaps[h], 0, nullptr)) {
						std::printf("0x%06X  %-48s heap %p damaged after run %d (inputs: %s)\n", e.Address, e.Name,
							heaps[h], r, c.Inputs.c_str());
						std::fflush(stdout);
						TerminateProcess(GetCurrentProcess(), 4);
					}
			}
			if (c.Timeouts > 3)
				break; // an endless loop with these inputs; the rest would wait too
			// Below 512 MB of address space the executable's allocator is
			// near its end: the runs so far stand, the rest are left out,
			// and the host starts again after this case (run.sh).
			if (r % 8 == 7 || r == n - 1) {
				std::size_t largest = 0;
				if (std::size_t const free = Free_Address_Space(largest); free < (512u << 20)) {
					lowSpace = (free >> 20) | 1;
					n = r + 1;
					break;
				}
			}
		}
		if (c.Unrunnable) {
			std::printf("0x%06X  %-48s not run: %s\n", e.Address, e.Name, c.Unrunnable);
			++notRun;
			continue;
		}
		++ran;
		std::printf("0x%06X  %-48s %6d runs  %s", e.Address, e.Name, n,
			c.Differences ? "DIFFER" : skipped == n ? "ALL SKIPPED" : "match");
		if (c.Timeouts)
			std::printf("  [%d timed out]", c.Timeouts);
		if (c.Known)
			std::printf("  [%d known differences, known.txt]", c.Known);
		if (c.Differences)
			std::printf(" (%d of the runs)", c.DifferingRuns);
		if (skipped)
			std::printf("  [%d skipped: the executable faulted, first 0x%lx at 0x%lx]", skipped, c.FirstFault,
				c.FirstFaultEip);
		std::printf("\n");
		if (skipped && std::getenv("MATCH_FAULTREGS")) {
			unsigned long const * const r = c.FirstFaultContext;
			std::printf("    eax %08lX ebx %08lX ecx %08lX edx %08lX esi %08lX edi %08lX ebp %08lX esp %08lX\n    stack",
				r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[7]);
			for (int i = 8; i < 40; ++i)
				std::printf(" %08lX", r[i]);
			std::printf("\n");
		}
		std::fflush(stdout);
		if (c.Differences) {
			++differ;
			char head[160];
			std::snprintf(head, sizeof head, "0x%06X %s\n", e.Address, e.Name);
			report += head + c.First;
		}
		if (skipped == n)
			++skippedAll;
		if (lowSpace) {
			std::printf("    (the address space ran low after run %d, %lu MB left: these calls leak; the host ends here"
				" and starts again after this case)\n", n - 1, static_cast<unsigned long>(lowSpace));
			if (!report.empty())
				std::printf("\nDifferences:\n%s", report.c_str());
			std::printf("STALLED 0x%06X\n", e.Address);
			std::fflush(stdout);
			TerminateProcess(GetCurrentProcess(), 3);
			ExitProcess(3);
		}
	}
	Heartbeat = 0; // done: nothing more to guard
	if (list)
		return 0;
	std::printf("\n%d cases: %d match, %d differ, %d never ran (the executable faulted every time), %d not run; "
		"the conversion in %s; %d of the executable's start-up initializers faulted\n",
		ran + notRun, ran - differ - skippedAll, differ, skippedAll, notRun, nearest ? "round to nearest" : "chop mode",
		host->StartupFaults);
	if (resumed)
		std::printf("(after a stall: the cases from 0x%06X on; the counts before it are above)\n", after + 1);
	if (!report.empty())
		std::printf("\nDifferences:\n%s", report.c_str());
	return differ ? 1 : 0;
}
