// Function matching (tools/oracle/match): each case calls one function of
// the executable and its conversion on the same inputs and compares what
// they give back and what they leave behind. Not a test of the tree's
// suite: it needs the executable, so it runs only through run.sh.
//
//   MATCH(0x4A1FB0, "Crc32_Words")
//   {
//       unsigned char bytes[64];
//       c.Random.Fill(bytes, sizeof bytes);
//       int const count = c.Random.Range(0, 64);
//       unsigned const crc = c.Random.AnyUnsigned();
//       c.Note("crc 0x%08x, %d bytes", crc, count);
//       unsigned theirs = 0, ours = 0;
//       if (!c.Theirs([&] { theirs = Match::Fastcall<unsigned>(0x4A1FB0, bytes, count, crc); }))
//           return;                      // the executable faults here
//       if (!c.Ours([&] { ours = Crc32_Words(crc, bytes, count); }))
//           return;                      // a difference: ours faulted
//       c.Expect("crc", theirs, ours);
//   }
//
// The executable's calls run with its control word 0x0E7F; ours in the
// thread's chop mode (FPU::Set_Chop_Mode), as app/main.cpp sets it, or
// round to nearest with --nearest (the test suite's mode). Inputs come
// from a generator seeded by the case's address and the run's seed, so a
// difference is reproduced by running the case alone.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <type_traits>

namespace Match {

struct Host
{
	int (__cdecl * CallGuarded)(void * function);
	unsigned long volatile * FaultCode;
	unsigned long volatile * FaultEip;
	int StartupFaults;
	unsigned long volatile * CallStart;   // the watchdog's: the tick a call began
	unsigned long volatile * FaultContext; // the last fault's registers and stack (loader.h)
	unsigned long volatile * FaultStack;      // its stack words from ESP up (loader.h save_stack)
	unsigned long volatile * FaultStackCount; // how many
};

// The fault code of a call the host's watchdog broke off.
constexpr unsigned long Timeout_Code = 0xC0DE7140;

// Inputs: uniform draws, and the values where conversions slip (zero,
// signs, limits, powers of two, NaN and infinities) a quarter of the time.
class Generator
{
public:
	explicit Generator(std::uint64_t seed) : State(seed) {}
	std::uint64_t Next();
	unsigned Bits() { return static_cast<unsigned>(Next() >> 32); }
	bool Chance(int percent) { return Range(0, 99) < percent; }
	int Range(int low, int high);                 // inclusive
	double Uniform(double low, double high);
	int AnyInt();
	unsigned AnyUnsigned() { return static_cast<unsigned>(AnyInt()); }
	short AnyShort();
	double AnyDouble();
	float AnyFloat();
	void Fill(void * bytes, std::size_t count);

private:
	std::uint64_t State;
};

class Context
{
public:
	Generator Random;
	int Run = 0;            // 0 .. runs-1

	Context(std::uint64_t seed) : Random(seed) {}

	// The inputs of this run, printed with a difference.
	void Note(char const * format, ...) __attribute__((format(printf, 2, 3)));
	// The executable's call; false when it faulted (the run is skipped).
	bool Theirs(std::function<void()> const & call);
	// The conversion's call; false when it faulted where the executable did
	// not (a difference).
	bool Ours(std::function<void()> const & call);

	template<class T>
	void Expect(char const * what, T const & theirs, T const & ours)
	{
		static_assert(std::is_trivially_copyable_v<T>);
		if (std::memcmp(&theirs, &ours, sizeof(T)) != 0)
			Differ(what, Show(theirs), Show(ours));
	}
	void Expect_Bytes(char const * what, void const * theirs, void const * ours, std::size_t count);
	void Expect_String(char const * what, char const * theirs, char const * ours);
	void Differ(char const * what, std::string const & theirs, std::string const & ours);
	// The case cannot run (a static function, a parameter type the driver
	// does not take): reported apart, not as a difference.
	void Not_Run(char const * why) { Unrunnable = why; }

	// For the runner.
	std::string Inputs;
	unsigned Address = 0;
	int Differences = 0;
	int DifferingRuns = 0;    // the runs with at least one difference
	int LastDifferingRun = -1;
	int Known = 0;          // differences known.txt explains
	bool Skipped = false;
	int Timeouts = 0;
	unsigned long FirstFault = 0, FirstFaultEip = 0; // the executable's
	unsigned long FirstFaultContext[40] = {}; // its registers and stack words (loader.h)
	char const * Unrunnable = nullptr;
	std::string First;

	// A value as the report prints it.
	template<class T>
	static std::string Show(T const & value)
	{
		char text[96];
		if constexpr (std::is_same_v<T, double>) {
			std::uint64_t bits;
			std::memcpy(&bits, &value, 8);
			std::snprintf(text, sizeof text, "%.17g (0x%016llx)", value, static_cast<unsigned long long>(bits));
		} else if constexpr (std::is_same_v<T, float>) {
			std::uint32_t bits;
			std::memcpy(&bits, &value, 4);
			std::snprintf(text, sizeof text, "%.9g (0x%08x)", static_cast<double>(value), bits);
		} else if constexpr (std::is_same_v<T, bool>) {
			return value ? "true" : "false";
		} else if constexpr (std::is_integral_v<T> || std::is_enum_v<T>) {
			long long const v = static_cast<long long>(value);
			std::snprintf(text, sizeof text, "%lld (0x%llx)", v, static_cast<unsigned long long>(v) & ((sizeof(T) == 8) ? ~0ull : ((1ull << (8 * sizeof(T))) - 1)));
		} else {
			return Hex(&value, sizeof(T));
		}
		return text;
	}
	static std::string Hex(void const * bytes, std::size_t count);
};

using CaseFunction = void (*)(Context &);

struct Registration
{
	Registration(unsigned address, CaseFunction function, char const * name, int runs = 2000);
};

// A word of the executable's memory: one of its globals.
template<class T>
T & Global(unsigned address)
{
	return *reinterpret_cast<T *>(static_cast<std::uintptr_t>(address));
}

// Calls into the executable by its convention. Through a volatile pointer:
// GCC 13 drops a call through a constant address as unreachable.
template<class R, class... A>
R Cdecl(unsigned address, A... arguments)
{
	using F = R (__attribute__((cdecl)) *)(A...);
	F volatile f = reinterpret_cast<F>(static_cast<std::uintptr_t>(address));
	return f(arguments...);
}
template<class R, class... A>
R Stdcall(unsigned address, A... arguments)
{
	using F = R (__attribute__((stdcall)) *)(A...);
	F volatile f = reinterpret_cast<F>(static_cast<std::uintptr_t>(address));
	return f(arguments...);
}
// ECX and EDX take the first two arguments of 32 bits or fewer.
template<class R, class... A>
R Fastcall(unsigned address, A... arguments)
{
	using F = R (__attribute__((fastcall)) *)(A...);
	F volatile f = reinterpret_cast<F>(static_cast<std::uintptr_t>(address));
	return f(arguments...);
}
// ECX takes the first (this).
template<class R, class... A>
R Thiscall(unsigned address, A... arguments)
{
	using F = R (__attribute__((thiscall)) *)(A...);
	F volatile f = reinterpret_cast<F>(static_cast<std::uintptr_t>(address));
	return f(arguments...);
}

// Whether `size` bytes at `address` of this process are committed and
// readable (an object the executable made during a call, before it is
// compared).
bool Readable(unsigned address, unsigned size);

// MATCH_TRACE: names a step of a run on stderr (where a stall began).
void Trace_Step(char const * step);

// Zeroed memory outside our heap (VirtualAlloc), `bytes` long and followed
// by a page that faults; Arena_Free gives it back. bridge.h's World.
unsigned char * Arena_Reserve(std::size_t bytes);
void Arena_Free(unsigned char * base);

// `call` under the fault handler and the watchdog, as a case's call of the
// executable runs; false when it faulted or was cut off. For the
// harness's own calls into the executable (its allocator), which a heap
// left half-updated by a call cut off earlier could hang.
bool Guarded_Call(std::function<void()> const & call);

} // namespace Match

#define MATCH_JOIN2(a, b) a##b
#define MATCH_JOIN(a, b) MATCH_JOIN2(a, b)
// MATCH(address, name) or MATCH(address, name, runs). Named by a counter
// (two on one line of a generated file would share a line number).
#define MATCH_NAMED(N, ADDRESS, ...) \
	static void MATCH_JOIN(MatchCase_, N)(Match::Context & c); \
	static Match::Registration const MATCH_JOIN(MatchRegistration_, N)( \
		ADDRESS, MATCH_JOIN(MatchCase_, N), __VA_ARGS__); \
	static void MATCH_JOIN(MatchCase_, N)([[maybe_unused]] Match::Context & c)
#define MATCH(ADDRESS, ...) MATCH_NAMED(__COUNTER__, ADDRESS, __VA_ARGS__)
