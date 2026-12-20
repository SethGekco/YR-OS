// Not a conversion: the freeze recorder (recorder.h). It runs beside the
// game: the DirectDraw adapters, the window hooks, the exception handler
// and the throw wrapper write events into a ring in memory on whatever
// thread they are on, and a watch thread of its own turns the ring into
// the summary, samples the game's thread and writes the dumps. Nothing
// the game reads is changed.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#include <tlhelp32.h>
#include <psapi.h>

#include <cxxabi.h>

#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <map>
#include <set>
#include <string>
#include <typeinfo>
#include <vector>

#include "recorder.h"

#include "game/globals.h"
#include "graphics/surface.h"
#include "platform/directxnative.h"
#include "platform/surfacetrace.h"
#include "sidebar/sidebarclass.h"
#include "ui/mousethreadclass.h"

// After the game's headers: its platform/ddraw.h names the same constants.
#include <ddraw.h>

namespace {

using Report = Platform::SurfaceTrace::Report;
using Call = Platform::SurfaceTrace::Call;

// ---------------------------------------------------------------------
// Time, threads, the executable's code.

bool Running = false;
DWORD MainThread = 0;
DWORD WatchThread = 0;
HANDLE MainHandle = nullptr;
uintptr_t MainStackBase = 0;
LARGE_INTEGER Frequency{};
int64_t Origin = 0;
uintptr_t ImageBase = 0;
uintptr_t TextBegin = 0;
uintptr_t TextEnd = 0;
std::string Folder;     // the recorder's folder, with a trailing backslash
std::string SessionDir; // this run's, with a trailing backslash

int64_t Now()
{
	LARGE_INTEGER t;
	::QueryPerformanceCounter(&t);
	return t.QuadPart;
}

double Seconds(int64_t ticks)
{
	return static_cast<double>(ticks) / static_cast<double>(Frequency.QuadPart);
}

int64_t Ticks(double seconds)
{
	return static_cast<int64_t>(seconds * static_cast<double>(Frequency.QuadPart));
}

// Milliseconds since the recorder started.
double Ms(int64_t t)
{
	return Seconds(t - Origin) * 1000.0;
}

int Game_Frame()
{
	return *static_cast<int volatile *>(&Unsorted::CurrentFrame);
}

bool In_Text(uintptr_t a)
{
	return a >= TextBegin + 8 && a < TextEnd;
}

// Whether `a` follows a call: a return address (E8 rel32, or FF /2 in
// its register and memory forms).
bool Looks_Like_Return(uintptr_t a)
{
	if (!In_Text(a)) {
		return false;
	}
	auto const * c = reinterpret_cast<unsigned char const *>(a);
	if (c[-5] == 0xE8) {
		return true;
	}
	auto call = [](unsigned modrm) { return ((modrm >> 3) & 7) == 2; };
	unsigned m = c[-1];
	if (c[-2] == 0xFF && call(m) && ((m >> 6) == 3 || ((m >> 6) == 0 && (m & 7) != 4 && (m & 7) != 5))) {
		return true;
	}
	m = c[-2];
	if (c[-3] == 0xFF && call(m) && (((m >> 6) == 1 && (m & 7) != 4) || ((m >> 6) == 0 && (m & 7) == 4))) {
		return true;
	}
	m = c[-3];
	if (c[-4] == 0xFF && call(m) && (m >> 6) == 1 && (m & 7) == 4) {
		return true;
	}
	m = c[-5];
	if (c[-6] == 0xFF && call(m) && (((m >> 6) == 2 && (m & 7) != 4) || ((m >> 6) == 0 && (m & 7) == 5))) {
		return true;
	}
	m = c[-6];
	if (c[-7] == 0xFF && call(m) && (((m >> 6) == 2 && (m & 7) == 4) || ((m >> 6) == 0 && (m & 7) == 4))) {
		return true;
	}
	return false;
}

// The return addresses among the words from `from` up to `end` (at most
// `max` of them, at most 2,048 words looked at).
int Scan(uintptr_t const * from, uintptr_t const * end, uint32_t * out, int max)
{
	int n = 0;
	for (int i = 0; from + i < end && i < 2048 && n < max; ++i) {
		uintptr_t const word = from[i];
		if (Looks_Like_Return(word)) {
			out[n++] = static_cast<uint32_t>(word);
		}
	}
	return n;
}

uintptr_t const * This_Stack_End()
{
	return reinterpret_cast<uintptr_t const *>(reinterpret_cast<NT_TIB *>(NtCurrentTeb())->StackBase);
}

// ---------------------------------------------------------------------
// The event ring: 262,144 events of 64 bytes, each finished by its
// sequence number plus one; the chains (the caller's return addresses)
// of 16,384 of them beside it.

enum Kind : uint8_t
{
	KSurface = 1, // Sub: the Call
	KPosted = 2,  // a posted message taken: A window, B message, P wParam, Result lParam
	KSent = 3,    // a sent message
	KSeh = 4,     // A code, B address, P the first two parameters' second, Flags their first
	KThrow = 5,   // A the type's name, B where it was thrown
	KNote = 6,    // the recorder's own: A a static text
};

constexpr uint8_t HasChain = 0x80;

struct Event
{
	uint32_t Seq;  // the event's sequence number plus one, once written
	uint32_t Thread;
	int64_t Time;
	int32_t Frame;
	uint8_t Kind;
	uint8_t Sub;
	uint16_t Spare;
	uint32_t A;
	uint32_t B;
	int32_t Result;
	uint32_t Flags;
	int16_t R[8];
	uint32_t P;
};
static_assert(sizeof(Event) == 64);

constexpr uint32_t RingSize = 1u << 18;
constexpr uint32_t ChainSize = 1u << 14;
constexpr int ChainLength = 15;

struct Chain
{
	uint32_t Seq;
	uint32_t Addr[ChainLength];
};

Event * Ring = nullptr;
Chain * Chains = nullptr;
uint32_t Head = 0; // the next sequence number

Event & Claim(uint32_t & seq)
{
	seq = __atomic_fetch_add(&Head, 1, __ATOMIC_RELAXED);
	Event & e = Ring[seq & (RingSize - 1)];
	__atomic_store_n(&e.Seq, 0u, __ATOMIC_RELAXED);
	e.Thread = ::GetCurrentThreadId();
	e.Time = Now();
	e.Frame = Game_Frame();
	e.Sub = 0;
	e.Spare = 0;
	e.A = 0;
	e.B = 0;
	e.Result = 0;
	e.Flags = 0;
	std::memset(e.R, 0, sizeof(e.R));
	e.P = 0;
	return e;
}

void Publish(Event & e, uint32_t seq)
{
	__atomic_store_n(&e.Seq, seq + 1, __ATOMIC_RELEASE);
}

// The chain of the calling thread's stack from `from` (its own frame
// when null) kept for event `seq`.
void Keep_Chain(Event & e, uint32_t seq, uintptr_t const * from = nullptr, uintptr_t const * end = nullptr,
	uint32_t first = 0)
{
	Chain & c = Chains[seq & (ChainSize - 1)];
	__atomic_store_n(&c.Seq, 0u, __ATOMIC_RELAXED);
	uintptr_t probe = 0;
	if (from == nullptr) {
		from = &probe;
	}
	if (end == nullptr) {
		end = This_Stack_End();
	}
	int n = 0;
	if (first != 0) {
		c.Addr[n++] = first;
	}
	n += Scan(from, end, c.Addr + n, ChainLength - n);
	for (int i = n; i < ChainLength; ++i) {
		c.Addr[i] = 0;
	}
	__atomic_store_n(&c.Seq, seq + 1, __ATOMIC_RELEASE);
	e.Kind |= HasChain;
}

void Note(char const * text)
{
	if (Ring == nullptr) {
		return;
	}
	uint32_t seq;
	Event & e = Claim(seq);
	e.Kind = KNote;
	e.A = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(text));
	Publish(e, seq);
}

// ---------------------------------------------------------------------
// The surfaces the adapters made, with what was asked of each.

struct SurfaceEntry
{
	void const * Adapter = nullptr;
	bool Alive = false;
	int Width = 0;
	int Height = 0;
	int Bits = 0;
	unsigned Caps = 0;
	int64_t Made = 0;
	int64_t Gone = 0;
	int MadeFrame = 0;
	volatile LONG BltDestOk = 0;
	volatile LONG BltDestFail = 0;
	volatile LONG BltSource = 0;
	volatile LONG BltSourceFail = 0;
	volatile LONG LockOk = 0;
	volatile LONG LockFail = 0;
	volatile LONG Unlocks = 0;
	volatile LONG UnlockFail = 0;
	volatile LONG Lost = 0;
	volatile LONG Restores = 0;
	volatile LONG LockDepth = 0;
	DWORD LockThread = 0;
	int64_t LockTime = 0;
	int LockFrame = 0;
	uint32_t LockSeq = 0;
	void const * LockPixels = nullptr;
	int LockPitch = 0;
	int64_t LastActivity = 0; // a lock or a Blt onto it
	int32_t LastFail = 0;
};

constexpr int SurfaceCapacity = 2048;
SurfaceEntry * Surfaces = nullptr;
volatile LONG SurfaceCount = 0;
CRITICAL_SECTION SurfaceGuard;
volatile LONG SurfaceIndex[256]; // index + 1 by the adapter's address

unsigned Hash(void const * adapter)
{
	return (static_cast<unsigned>(reinterpret_cast<uintptr_t>(adapter)) >> 4) & 255;
}

int Find(void const * adapter)
{
	if (adapter == nullptr) {
		return -1;
	}
	LONG const cached = SurfaceIndex[Hash(adapter)] - 1;
	if (cached >= 0 && Surfaces[cached].Adapter == adapter && Surfaces[cached].Alive) {
		return cached;
	}
	for (LONG i = SurfaceCount - 1; i >= 0; --i) {
		if (Surfaces[i].Adapter == adapter && Surfaces[i].Alive) {
			SurfaceIndex[Hash(adapter)] = i + 1;
			return i;
		}
	}
	return -1;
}

// The present: a Blt onto the primary surface.
volatile LONG PresentOk = 0;
volatile LONG PresentFail = 0;
int64_t LastPresentOk = 0;
int64_t LastPresentFail = 0;
int32_t LastPresentFailResult = 0;
volatile LONG IsLostOk = 0;
volatile LONG Floods = 0; // mouse moves, cursor and hit tests, timers
int64_t LastMainEvent = 0;

// A surface let go while held locked (Wine's "unloaded while mapped").
volatile LONG ReleasedLocked = 0;
int ReleasedEntry = -1;
uint32_t ReleasedSeq = 0;

// The snapshot asked of the game's thread (1 asked, 2 being taken).
volatile LONG SnapshotRequest = 0;
HANDLE SnapshotDone = nullptr;
void Take_Snapshot(bool onGameThread);

void Main_Tick()
{
	LastMainEvent = Now();
	if (SnapshotRequest == 1 && ::InterlockedCompareExchange(&SnapshotRequest, 2, 1) == 1) {
		Take_Snapshot(true);
		::SetEvent(SnapshotDone);
	}
}

void Surface_Sink(Report const & r)
{
	if (!Running) {
		return;
	}
	DWORD const thread = ::GetCurrentThreadId();
	if (r.What == Call::IsLost && r.Result == DD_OK) {
		::InterlockedIncrement(&IsLostOk);
		if (thread == MainThread) {
			Main_Tick();
		}
		return;
	}
	int64_t const now = Now();
	int index = -1;
	if (r.What == Call::MakeSurface) {
		::EnterCriticalSection(&SurfaceGuard);
		if (SurfaceCount < SurfaceCapacity) {
			index = SurfaceCount;
			SurfaceEntry & s = Surfaces[index];
			s.Adapter = r.Surface;
			s.Width = r.Width;
			s.Height = r.Height;
			s.Bits = r.Bits;
			s.Caps = r.Caps;
			s.Made = now;
			s.MadeFrame = Game_Frame();
			s.Alive = true;
			::InterlockedIncrement(&SurfaceCount);
			SurfaceIndex[Hash(r.Surface)] = index + 1;
		}
		::LeaveCriticalSection(&SurfaceGuard);
	} else {
		index = Find(r.Surface);
	}
	SurfaceEntry * const s = index >= 0 ? &Surfaces[index] : nullptr;

	uint32_t seq;
	Event & e = Claim(seq);
	e.Kind = KSurface;
	e.Sub = static_cast<uint8_t>(r.What);
	e.A = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(r.Surface));
	e.B = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(r.Other));
	e.Result = r.Result;
	e.Flags = r.Flags;
	e.Spare = static_cast<uint16_t>(index + 1);
	for (int i = 0; i < 8; ++i) {
		e.R[i] = static_cast<int16_t>(r.Rect[i]);
	}
	bool chain = r.Result != DD_OK;
	switch (r.What) {
	case Call::MakeSurface:
		e.R[0] = static_cast<int16_t>(r.Width);
		e.R[1] = static_cast<int16_t>(r.Height);
		e.R[2] = static_cast<int16_t>(r.Bits);
		e.Flags = r.Caps;
		chain = true;
		break;
	case Call::ReleaseSurface:
		chain = true;
		if (s != nullptr) {
			if (s->LockDepth > 0 && ::InterlockedCompareExchange(&ReleasedLocked, 1, 0) == 0) {
				ReleasedEntry = index;
				ReleasedSeq = seq;
			}
			s->Alive = false;
			s->Gone = now;
		}
		break;
	case Call::Blt:
		if (s != nullptr) {
			if (r.Result == DD_OK) {
				::InterlockedIncrement(&s->BltDestOk);
				s->LastActivity = now;
			} else {
				::InterlockedIncrement(&s->BltDestFail);
				s->LastFail = r.Result;
			}
			if ((s->Caps & DDSCAPS_PRIMARYSURFACE) != 0) {
				if (r.Result == DD_OK) {
					::InterlockedIncrement(&PresentOk);
					LastPresentOk = now;
				} else {
					::InterlockedIncrement(&PresentFail);
					LastPresentFail = now;
					LastPresentFailResult = r.Result;
				}
			}
		}
		if (r.Other != nullptr) {
			int const from = Find(r.Other);
			if (from >= 0) {
				::InterlockedIncrement(r.Result == DD_OK ? &Surfaces[from].BltSource : &Surfaces[from].BltSourceFail);
				e.P = static_cast<uint32_t>(from + 1);
			}
		}
		break;
	case Call::Lock:
		chain = true;
		e.P = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(r.Pixels));
		e.R[4] = static_cast<int16_t>(r.Pitch);
		if (s != nullptr) {
			if (r.Result == DD_OK) {
				::InterlockedIncrement(&s->LockOk);
				s->LockThread = thread;
				s->LockTime = now;
				s->LockFrame = e.Frame;
				s->LockSeq = seq;
				s->LockPixels = r.Pixels;
				s->LockPitch = r.Pitch;
				s->LastActivity = now;
				::InterlockedIncrement(&s->LockDepth);
			} else {
				::InterlockedIncrement(&s->LockFail);
				s->LastFail = r.Result;
			}
		}
		break;
	case Call::Unlock:
		chain = true;
		if (s != nullptr) {
			if (r.Result == DD_OK) {
				::InterlockedIncrement(&s->Unlocks);
				if (s->LockDepth > 0) {
					::InterlockedDecrement(&s->LockDepth);
				}
			} else {
				::InterlockedIncrement(&s->UnlockFail);
				s->LastFail = r.Result;
			}
		}
		break;
	case Call::IsLost:
		if (s != nullptr) {
			::InterlockedIncrement(&s->Lost);
		}
		break;
	case Call::Restore:
		chain = true;
		if (s != nullptr) {
			::InterlockedIncrement(&s->Restores);
		}
		break;
	case Call::GetDC:
	case Call::ReleaseDC:
	case Call::GetAttached:
		chain = true;
		break;
	default:
		break;
	}
	if (chain) {
		Keep_Chain(e, seq);
	}
	Publish(e, seq);
	if (thread == MainThread) {
		Main_Tick();
	}
}

// ---------------------------------------------------------------------
// Messages, exceptions, throws.

bool Flood(unsigned message)
{
	switch (message) {
	case WM_MOUSEMOVE:
	case WM_SETCURSOR:
	case WM_NCHITTEST:
	case WM_NCMOUSEMOVE:
	case WM_TIMER:
	case WM_GETICON:
	case 0x0118: // WM_SYSTIMER
		return true;
	default:
		return false;
	}
}

void Note_Message(uint8_t kind, HWND window, unsigned message, WPARAM wParam, LPARAM lParam)
{
	if (Flood(message)) {
		::InterlockedIncrement(&Floods);
		return;
	}
	uint32_t seq;
	Event & e = Claim(seq);
	e.Kind = kind;
	e.A = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(window));
	e.B = message;
	e.P = static_cast<uint32_t>(wParam);
	e.Result = static_cast<int32_t>(lParam);
	Publish(e, seq);
}

HHOOK SentHook = nullptr;
HHOOK PostedHook = nullptr;
volatile LONG HotkeyAsked = 0; // Ctrl+Shift+F12 seen among the game's keys

// A crash: the unhandled-exception filter asks the watch for a dump and
// waits for it (CrashDone) before the process ends.
volatile LONG CrashAsked = 0;
char CrashDetail[256] = {};
HANDLE CrashDone = nullptr;

LRESULT CALLBACK Sent_Hook(int code, WPARAM wParam, LPARAM lParam)
{
	if (code == HC_ACTION && Running) {
		auto const * m = reinterpret_cast<CWPSTRUCT const *>(lParam);
		Note_Message(KSent, m->hwnd, m->message, m->wParam, m->lParam);
	}
	return ::CallNextHookEx(SentHook, code, wParam, lParam);
}

LRESULT CALLBACK Posted_Hook(int code, WPARAM wParam, LPARAM lParam)
{
	if (code == HC_ACTION && Running && wParam == PM_REMOVE) {
		auto const * m = reinterpret_cast<MSG const *>(lParam);
		Note_Message(KPosted, m->hwnd, m->message, m->wParam, m->lParam);
		if (m->message == WM_KEYDOWN && m->wParam == VK_F12 && (::GetKeyState(VK_CONTROL) & 0x8000) != 0
			&& (::GetKeyState(VK_SHIFT) & 0x8000) != 0) {
			::InterlockedExchange(&HotkeyAsked, 1);
		}
	}
	return ::CallNextHookEx(PostedHook, code, wParam, lParam);
}

LONG CALLBACK Exception_Hook(EXCEPTION_POINTERS * info)
{
	if (Running && ::GetCurrentThreadId() != WatchThread && info != nullptr && info->ExceptionRecord != nullptr) {
		EXCEPTION_RECORD const & x = *info->ExceptionRecord;
		uint32_t seq;
		Event & e = Claim(seq);
		e.Kind = KSeh;
		e.A = x.ExceptionCode;
		e.B = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(x.ExceptionAddress));
		if (x.NumberParameters >= 2) {
			e.Flags = static_cast<uint32_t>(x.ExceptionInformation[0]);
			e.P = static_cast<uint32_t>(x.ExceptionInformation[1]);
		}
		if (info->ContextRecord != nullptr) {
			auto const * sp = reinterpret_cast<uintptr_t const *>(info->ContextRecord->Esp);
			MEMORY_BASIC_INFORMATION region;
			if (::VirtualQuery(sp, &region, sizeof(region)) == sizeof(region) && region.State == MEM_COMMIT) {
				auto const * end = reinterpret_cast<uintptr_t const *>(
					static_cast<char const *>(region.BaseAddress) + region.RegionSize);
				Keep_Chain(e, seq, sp, end, static_cast<uint32_t>(info->ContextRecord->Eip));
			}
		}
		Publish(e, seq);
	}
	return EXCEPTION_CONTINUE_SEARCH;
}

} // namespace

// Every C++ throw (the link wraps __cxa_throw: app/CMakeLists.txt).
extern "C" [[noreturn]] void __real___cxa_throw(void * object, std::type_info * type, void * destroy);

extern "C" [[noreturn]] void __wrap___cxa_throw(void * object, std::type_info * type, void * destroy)
{
	if (Running && Ring != nullptr) {
		uint32_t seq;
		Event & e = Claim(seq);
		e.Kind = KThrow;
		e.A = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(type != nullptr ? type->name() : nullptr));
		e.B = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(__builtin_return_address(0)));
		Keep_Chain(e, seq);
		Publish(e, seq);
	}
	__real___cxa_throw(object, type, destroy);
}

namespace {

// ---------------------------------------------------------------------
// Names: the executable's own symbols (its COFF table, read from the
// file when a dump is written) and other modules by name and offset.

class Symbols
{
public:
	bool Load()
	{
		char path[MAX_PATH];
		if (::GetModuleFileNameA(nullptr, path, sizeof(path)) == 0) {
			return false;
		}
		FILE * f = std::fopen(path, "rb");
		if (f == nullptr) {
			return false;
		}
		std::fseek(f, 0, SEEK_END);
		long const size = std::ftell(f);
		std::fseek(f, 0, SEEK_SET);
		File.resize(size > 0 ? static_cast<size_t>(size) : 0);
		bool const read = size > 0 && std::fread(File.data(), 1, File.size(), f) == File.size();
		std::fclose(f);
		if (!read || File.size() < 0x400) {
			File.clear();
			return false;
		}
		auto const * dos = reinterpret_cast<IMAGE_DOS_HEADER const *>(File.data());
		auto const * nt = reinterpret_cast<IMAGE_NT_HEADERS32 const *>(File.data() + dos->e_lfanew);
		auto const * sections = IMAGE_FIRST_SECTION(nt);
		unsigned const count = nt->FileHeader.NumberOfSymbols;
		size_t const table = nt->FileHeader.PointerToSymbolTable;
		if (table == 0 || table + count * 18ull + 4 > File.size()) {
			File.clear();
			return false;
		}
		char const * const strings = File.data() + table + count * 18ull;
		for (unsigned i = 0; i < count; ++i) {
			auto const * sym = reinterpret_cast<IMAGE_SYMBOL const *>(File.data() + table + i * 18ull);
			int const section = sym->SectionNumber;
			if (section >= 1 && section <= nt->FileHeader.NumberOfSections
				&& (sym->StorageClass == IMAGE_SYM_CLASS_EXTERNAL || sym->StorageClass == IMAGE_SYM_CLASS_STATIC)
				&& (sections[section - 1].Characteristics & IMAGE_SCN_CNT_CODE) != 0) {
				char const * name;
				char shortName[9];
				if (sym->N.Name.Short == 0) {
					name = strings + sym->N.Name.Long;
				} else {
					std::memcpy(shortName, sym->N.ShortName, 8);
					shortName[8] = 0;
					name = Keep(shortName);
				}
				if (name[0] != '.') {
					Table.push_back({static_cast<uint32_t>(ImageBase + sections[section - 1].VirtualAddress + sym->Value), name});
				}
			}
			i += sym->NumberOfAuxSymbols;
		}
		std::sort(Table.begin(), Table.end(), [](Entry const & a, Entry const & b) { return a.Address < b.Address; });
		return !Table.empty();
	}

	std::string Name(uint32_t address)
	{
		char text[600];
		if (address >= TextBegin && address < TextEnd && !Table.empty()) {
			auto it = std::upper_bound(Table.begin(), Table.end(), address,
				[](uint32_t a, Entry const & e) { return a < e.Address; });
			if (it != Table.begin()) {
				--it;
				std::snprintf(text, sizeof(text), "%s+0x%x", Demangled(it->Name).c_str(), address - it->Address);
				return text;
			}
		}
		HMODULE module = nullptr;
		if (::GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
				reinterpret_cast<char const *>(static_cast<uintptr_t>(address)), &module)
			&& module != nullptr) {
			char path[MAX_PATH];
			if (::GetModuleFileNameA(module, path, sizeof(path)) != 0) {
				char const * base = std::strrchr(path, '\\');
				std::snprintf(text, sizeof(text), "%s+0x%x", base != nullptr ? base + 1 : path,
					address - static_cast<uint32_t>(reinterpret_cast<uintptr_t>(module)));
				return text;
			}
		}
		std::snprintf(text, sizeof(text), "0x%08x", address);
		return text;
	}

	void Free()
	{
		Table.clear();
		Table.shrink_to_fit();
		File.clear();
		File.shrink_to_fit();
		Kept.clear();
		Cache.clear();
	}

private:
	struct Entry
	{
		uint32_t Address;
		char const * Name;
	};

	char const * Keep(char const * name)
	{
		Kept.emplace_back(name);
		return Kept.back().c_str();
	}

	std::string const & Demangled(char const * name)
	{
		auto found = Cache.find(name);
		if (found != Cache.end()) {
			return found->second;
		}
		char const * plain = name;
		if (plain[0] == '_' && plain[1] == '_' && plain[2] == 'Z') {
			++plain;
		}
		std::string result;
		int status = -1;
		if (plain[0] == '_' && plain[1] == 'Z') {
			char * made = abi::__cxa_demangle(plain, nullptr, nullptr, &status);
			if (status == 0 && made != nullptr) {
				result = made;
			}
			std::free(made);
		}
		if (result.empty()) {
			result = plain[0] == '_' ? plain + 1 : plain;
		}
		return Cache.emplace(name, std::move(result)).first->second;
	}

	std::vector<char> File;
	std::vector<Entry> Table;
	std::vector<std::string> Kept;
	std::map<char const *, std::string> Cache;
};

// A name without its parameter list: "A::f(int) const+0x12" becomes
// "A::f+0x12".
std::string Brief(std::string const & full)
{
	size_t const plus = full.rfind('+');
	std::string const name = plus == std::string::npos ? full : full.substr(0, plus);
	std::string const offset = plus == std::string::npos ? std::string() : full.substr(plus);
	int depth = 0;
	for (size_t i = 0; i < name.size(); ++i) {
		char const c = name[i];
		if (c == '<') {
			++depth;
		} else if (c == '>') {
			--depth;
		} else if (c == '(' && depth == 0) {
			if (name.compare(i, 21, "(anonymous namespace)") == 0) {
				i += 20;
				continue;
			}
			return name.substr(0, i) + offset;
		}
	}
	return full;
}

// The recorder's own frames (and the adapters' report), left out of the
// chains.
bool Own_Frame(std::string const & brief)
{
	static char const * const own[] = {"(anonymous namespace)::Surface_Sink", "(anonymous namespace)::Keep_Chain",
		"(anonymous namespace)::Main_Tick", "(anonymous namespace)::Now", "(anonymous namespace)::Claim",
		"(anonymous namespace)::Publish", "(anonymous namespace)::Take_Snapshot", "Platform::(anonymous namespace)::Tell",
		"(anonymous namespace)::Exception_Hook", "__wrap___cxa_throw"};
	for (char const * name : own) {
		size_t const n = std::strlen(name);
		if (brief.compare(0, n, name) == 0 && (brief.size() == n || brief[n] == '+')) {
			return true;
		}
	}
	return false;
}

// A chain on one line, nearest first: brief names, the recorder's own
// frames and repeats left out, at most `max`.
std::string Chain_Text(Symbols & symbols, uint32_t const * addr, int count, int max)
{
	std::string text;
	std::string last;
	int shown = 0;
	for (int i = 0; i < count && shown < max; ++i) {
		if (addr[i] == 0) {
			continue;
		}
		std::string const name = Brief(symbols.Name(addr[i]));
		if (name == last || Own_Frame(name)) {
			continue;
		}
		text += " < " + name;
		last = name;
		++shown;
	}
	return text;
}

// ---------------------------------------------------------------------
// Words for codes.

char const * Result_Name(int32_t result)
{
	switch (static_cast<uint32_t>(result)) {
	case 0: return "OK";
	case 0x887601AEu: return "SURFACEBUSY";
	case 0x887601C2u: return "SURFACELOST";
	case 0x8876021Cu: return "WASSTILLDRAWING";
	case 0x88760096u: return "INVALIDRECT";
	case 0x88760248u: return "NOTLOCKED";
	case 0x887600A0u: return "LOCKEDSURFACES";
	case 0x88760082u: return "INVALIDOBJECT";
	case 0x8876017Cu: return "OUTOFVIDEOMEMORY";
	case 0x887600E1u: return "NOEXCLUSIVEMODE";
	case 0x8876024Bu: return "WRONGMODE";
	case 0x8876023Fu: return "NOBLTHW";
	case 0x88760245u: return "EXCLUSIVEMODEALREADYSET";
	case 0x80070057u: return "INVALIDPARAMS";
	case 0x80004005u: return "GENERIC";
	case 0x8007000Eu: return "OUTOFMEMORY";
	case 0x80004001u: return "UNSUPPORTED";
	default: return nullptr;
	}
}

std::string Result_Text(int32_t result)
{
	char const * name = Result_Name(result);
	if (name != nullptr) {
		return name;
	}
	char text[16];
	std::snprintf(text, sizeof(text), "0x%08x", static_cast<unsigned>(result));
	return text;
}

char const * Call_Name(int call)
{
	switch (static_cast<Call>(call)) {
	case Call::MakeSurface: return "Make";
	case Call::ReleaseSurface: return "Release";
	case Call::Blt: return "Blt";
	case Call::Lock: return "Lock";
	case Call::Unlock: return "Unlock";
	case Call::IsLost: return "IsLost";
	case Call::Restore: return "Restore";
	case Call::GetDC: return "GetDC";
	case Call::ReleaseDC: return "ReleaseDC";
	case Call::GetAttached: return "GetAttached";
	case Call::SetClipper: return "SetClipper";
	case Call::WaitForVerticalBlank: return "WaitForVBlank";
	default: return "?";
	}
}

char const * Message_Name(unsigned message)
{
	switch (message) {
	case WM_CREATE: return "CREATE";
	case WM_DESTROY: return "DESTROY";
	case WM_MOVE: return "MOVE";
	case WM_SIZE: return "SIZE";
	case WM_ACTIVATE: return "ACTIVATE";
	case WM_SETFOCUS: return "SETFOCUS";
	case WM_KILLFOCUS: return "KILLFOCUS";
	case WM_ENABLE: return "ENABLE";
	case WM_PAINT: return "PAINT";
	case WM_CLOSE: return "CLOSE";
	case WM_QUIT: return "QUIT";
	case WM_ERASEBKGND: return "ERASEBKGND";
	case WM_SHOWWINDOW: return "SHOWWINDOW";
	case WM_ACTIVATEAPP: return "ACTIVATEAPP";
	case WM_CANCELMODE: return "CANCELMODE";
	case WM_GETMINMAXINFO: return "GETMINMAXINFO";
	case WM_WINDOWPOSCHANGING: return "WINDOWPOSCHANGING";
	case WM_WINDOWPOSCHANGED: return "WINDOWPOSCHANGED";
	case WM_DISPLAYCHANGE: return "DISPLAYCHANGE";
	case WM_NCACTIVATE: return "NCACTIVATE";
	case WM_KEYDOWN: return "KEYDOWN";
	case WM_KEYUP: return "KEYUP";
	case WM_CHAR: return "CHAR";
	case WM_SYSKEYDOWN: return "SYSKEYDOWN";
	case WM_SYSKEYUP: return "SYSKEYUP";
	case WM_SYSCOMMAND: return "SYSCOMMAND";
	case WM_LBUTTONDOWN: return "LBUTTONDOWN";
	case WM_LBUTTONUP: return "LBUTTONUP";
	case WM_RBUTTONDOWN: return "RBUTTONDOWN";
	case WM_RBUTTONUP: return "RBUTTONUP";
	case WM_MOUSEWHEEL: return "MOUSEWHEEL";
	case WM_CAPTURECHANGED: return "CAPTURECHANGED";
	case WM_ENTERSIZEMOVE: return "ENTERSIZEMOVE";
	case WM_EXITSIZEMOVE: return "EXITSIZEMOVE";
	case WM_IME_SETCONTEXT: return "IME_SETCONTEXT";
	case WM_IME_NOTIFY: return "IME_NOTIFY";
	case WM_PALETTECHANGED: return "PALETTECHANGED";
	case WM_QUERYNEWPALETTE: return "QUERYNEWPALETTE";
	case WM_SETCURSOR: return "SETCURSOR";
	case WM_MOUSEACTIVATE: return "MOUSEACTIVATE";
	case WM_NCCALCSIZE: return "NCCALCSIZE";
	case WM_NCPAINT: return "NCPAINT";
	case WM_STYLECHANGED: return "STYLECHANGED";
	case WM_STYLECHANGING: return "STYLECHANGING";
	case 0xBEEF: return "launcher 0xBEEF";
	default: return nullptr;
	}
}

// Messages worth a line in the summary as they come.
bool Notable_Message(unsigned message)
{
	switch (message) {
	case WM_SIZE:
	case WM_ACTIVATE:
	case WM_SETFOCUS:
	case WM_KILLFOCUS:
	case WM_CLOSE:
	case WM_QUIT:
	case WM_SHOWWINDOW:
	case WM_ACTIVATEAPP:
	case WM_DISPLAYCHANGE:
	case WM_SYSCOMMAND:
	case WM_CANCELMODE:
	case WM_ENTERSIZEMOVE:
	case WM_EXITSIZEMOVE:
	case WM_CAPTURECHANGED:
	case WM_PALETTECHANGED:
		return true;
	default:
		return false;
	}
}

// ---------------------------------------------------------------------
// The game's surfaces by the names it gives them, read from the watch
// thread with care (a surface may be going away as it is read).

struct RoleView
{
	char const * Name;
	char Letter;
	void const * Surface;
	void const * Adapter;
	int LockLevel;
	void const * Buffer;
	bool Read;
};

constexpr int RoleCount = 6;

void Read_Roles(RoleView (&out)[RoleCount])
{
	struct
	{
		char const * Name;
		char Letter;
		Surface ** Where;
	} const roles[RoleCount] = {
		{"Primary", 'P', &DSurface::Primary},     {"Hidden", 'H', &DSurface::Hidden},
		{"Composite", 'C', &DSurface::Composite}, {"Sidebar", 'S', &DSurface::Sidebar},
		{"Alternate", 'A', &DSurface::Alternate}, {"Temp", 'T', &DSurface::Temp},
	};
	for (int i = 0; i < RoleCount; ++i) {
		RoleView & v = out[i];
		v.Name = roles[i].Name;
		v.Letter = roles[i].Letter;
		v.Surface = *static_cast<Surface * volatile *>(roles[i].Where);
		v.Adapter = nullptr;
		v.LockLevel = 0;
		v.Buffer = nullptr;
		v.Read = false;
		if (v.Surface != nullptr && !::IsBadReadPtr(v.Surface, sizeof(DSurface))) {
			auto const * d = static_cast<DSurface const *>(static_cast<Surface const *>(v.Surface));
			v.Adapter = d->VideoSurfacePtr;
			v.LockLevel = d->LockLevel;
			v.Buffer = d->Buffer;
			v.Read = true;
		}
	}
}

std::string Label(int index, RoleView const (&roles)[RoleCount])
{
	char text[64];
	if (index < 0) {
		return "?";
	}
	SurfaceEntry const & s = Surfaces[index];
	for (RoleView const & r : roles) {
		if (r.Adapter != nullptr && r.Adapter == s.Adapter && s.Alive) {
			std::snprintf(text, sizeof(text), "%s#%d", r.Name, index);
			return text;
		}
	}
	if ((s.Caps & DDSCAPS_PRIMARYSURFACE) != 0) {
		std::snprintf(text, sizeof(text), "primary#%d", index);
	} else {
		std::snprintf(text, sizeof(text), "#%d(%dx%d)", index, s.Width, s.Height);
	}
	return text;
}

std::string Thread_Name(DWORD thread)
{
	if (thread == MainThread) {
		return "game";
	}
	if (thread == Game::MouseThread.ThreadID && thread != 0) {
		return "mouse";
	}
	if (thread == WatchThread) {
		return "recorder";
	}
	char text[24];
	std::snprintf(text, sizeof(text), "t%04x", static_cast<unsigned>(thread));
	return text;
}

std::string Window_Text(HWND window)
{
	if (window == nullptr) {
		return "none";
	}
	// InternalGetWindowText sends no message: GetWindowText waits on a
	// window of a thread that does not answer (a frozen or crashed game).
	wchar_t wide[96] = L"";
	::InternalGetWindowText(window, wide, 96);
	char title[96] = "";
	::WideCharToMultiByte(CP_ACP, 0, wide, -1, title, sizeof(title), nullptr, nullptr);
	char kind[64] = "";
	::GetClassNameA(window, kind, sizeof(kind));
	char text[256];
	std::snprintf(text, sizeof(text), "%p \"%s\" [%s]%s", static_cast<void *>(window), title, kind,
		window == static_cast<HWND>(Game::hWnd) ? " (the game's)" : "");
	return text;
}

// ---------------------------------------------------------------------
// Files.

FILE * SummaryFile = nullptr;
std::vector<std::string> RecentLines; // the last 120 summary lines
CRITICAL_SECTION FileGuard;

void Write_Line(std::string const & line)
{
	::EnterCriticalSection(&FileGuard);
	if (SummaryFile != nullptr) {
		std::fputs(line.c_str(), SummaryFile);
		std::fputc('\n', SummaryFile);
		std::fflush(SummaryFile);
	}
	RecentLines.push_back(line);
	if (RecentLines.size() > 120) {
		RecentLines.erase(RecentLines.begin(), RecentLines.begin() + 20);
	}
	::LeaveCriticalSection(&FileGuard);
}

std::string Format(char const * format, ...)
{
	char text[2048];
	va_list args;
	va_start(args, format);
	std::vsnprintf(text, sizeof(text), format, args);
	va_end(args);
	return text;
}

std::string Clock()
{
	SYSTEMTIME t;
	::GetLocalTime(&t);
	return Format("%02d:%02d:%02d.%03d", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
}

void Make_Folders(std::string const & path)
{
	for (size_t i = 0; i < path.size(); ++i) {
		if ((path[i] == '\\' || path[i] == '/') && i > 0 && path[i - 1] != ':') {
			::CreateDirectoryA(path.substr(0, i).c_str(), nullptr);
		}
	}
	::CreateDirectoryA(path.c_str(), nullptr);
}

// A picture: 16- or 32-bit with its masks, 8-bit as grey; rows top down.
void Write_Bmp(std::string const & path, int width, int height, int bits, unsigned const masks[3],
	unsigned char const * pixels, int pitch)
{
	if (width <= 0 || height <= 0 || pixels == nullptr) {
		return;
	}
	FILE * f = std::fopen(path.c_str(), "wb");
	if (f == nullptr) {
		return;
	}
	int const outBits = bits == 8 ? 8 : bits;
	int const rowBytes = ((width * outBits / 8) + 3) & ~3;
	int const paletteBytes = bits == 8 ? 256 * 4 : (bits == 16 || bits == 32 ? 12 : 0);
	int const offset = 14 + 40 + paletteBytes;
	unsigned const fileSize = static_cast<unsigned>(offset + rowBytes * height);
	unsigned char header[54] = {'B', 'M'};
	auto put32 = [&](int at, unsigned v) { std::memcpy(header + at, &v, 4); };
	auto put16 = [&](int at, unsigned v) {
		header[at] = static_cast<unsigned char>(v);
		header[at + 1] = static_cast<unsigned char>(v >> 8);
	};
	put32(2, fileSize);
	put32(10, static_cast<unsigned>(offset));
	put32(14, 40);
	put32(18, static_cast<unsigned>(width));
	put32(22, static_cast<unsigned>(-height)); // top down
	put16(26, 1);
	put16(28, static_cast<unsigned>(outBits));
	put32(30, bits == 8 ? 0 : 3); // BI_RGB or BI_BITFIELDS
	put32(34, static_cast<unsigned>(rowBytes * height));
	std::fwrite(header, 1, sizeof(header), f);
	if (bits == 8) {
		for (int i = 0; i < 256; ++i) {
			unsigned char entry[4] = {static_cast<unsigned char>(i), static_cast<unsigned char>(i),
				static_cast<unsigned char>(i), 0};
			std::fwrite(entry, 1, 4, f);
		}
	} else {
		std::fwrite(masks, 4, 3, f);
	}
	std::vector<unsigned char> row(static_cast<size_t>(rowBytes), 0);
	for (int y = 0; y < height; ++y) {
		std::memcpy(row.data(), pixels + static_cast<ptrdiff_t>(y) * pitch, static_cast<size_t>(width * outBits / 8));
		std::fwrite(row.data(), 1, row.size(), f);
	}
	std::fclose(f);
}

// ---------------------------------------------------------------------
// Snapshots: every surface's pixels, taken on the game's thread when it
// answers in time (between two of its own DirectDraw calls), else here.

struct Picture
{
	std::string Name;
	int Width = 0;
	int Height = 0;
	int Bits = 0;
	int Pitch = 0;
	unsigned Masks[3] = {};
	std::vector<unsigned char> Pixels;
	std::string Note;
};

std::vector<Picture> Pictures;
bool PicturesOnGameThread = false;

void Take_Snapshot(bool onGameThread)
{
	Pictures.clear();
	PicturesOnGameThread = onGameThread;
	std::vector<int> chosen;
	for (LONG i = 0; i < SurfaceCount; ++i) {
		SurfaceEntry const & s = Surfaces[i];
		if (s.Alive && s.Width * s.Height >= 1024 && (s.Bits == 8 || s.Bits == 16 || s.Bits == 32)) {
			chosen.push_back(static_cast<int>(i));
		}
	}
	std::sort(chosen.begin(), chosen.end(), [](int a, int b) {
		return Surfaces[a].Width * Surfaces[a].Height > Surfaces[b].Width * Surfaces[b].Height;
	});
	if (chosen.size() > 16) {
		chosen.resize(16);
	}
	for (int index : chosen) {
		SurfaceEntry const & s = Surfaces[index];
		Picture pic;
		pic.Name = Format("s%d_%dx%d", index, s.Width, s.Height);
		auto * adapter = const_cast<Platform::IDirectDrawSurface *>(static_cast<Platform::IDirectDrawSurface const *>(s.Adapter));
		::IDirectDrawSurface * native = Platform::Native::Of(adapter);
		if (native == nullptr) {
			pic.Note = "no real surface";
			Pictures.push_back(std::move(pic));
			continue;
		}
		DDSURFACEDESC desc;
		std::memset(&desc, 0, sizeof(desc));
		desc.dwSize = sizeof(desc);
		native->GetSurfaceDesc(&desc);
		pic.Bits = static_cast<int>(desc.ddpfPixelFormat.dwRGBBitCount);
		pic.Masks[0] = desc.ddpfPixelFormat.dwRBitMask;
		pic.Masks[1] = desc.ddpfPixelFormat.dwGBitMask;
		pic.Masks[2] = desc.ddpfPixelFormat.dwBBitMask;
		pic.Width = static_cast<int>(desc.dwWidth);
		pic.Height = static_cast<int>(desc.dwHeight);
		int const rowBytes = pic.Width * pic.Bits / 8;
		auto copy = [&](void const * pixels, int pitch) {
			if (pixels == nullptr || rowBytes <= 0 || pitch < rowBytes
				|| ::IsBadReadPtr(pixels, static_cast<size_t>(pitch) * static_cast<size_t>(pic.Height - 1) + rowBytes)) {
				pic.Note += " (pixels unreadable)";
				return;
			}
			pic.Pitch = rowBytes;
			pic.Pixels.resize(static_cast<size_t>(rowBytes) * pic.Height);
			for (int y = 0; y < pic.Height; ++y) {
				std::memcpy(pic.Pixels.data() + static_cast<size_t>(y) * rowBytes,
					static_cast<unsigned char const *>(pixels) + static_cast<ptrdiff_t>(y) * pitch, static_cast<size_t>(rowBytes));
			}
		};
		if (s.LockDepth > 0 && s.LockPixels != nullptr) {
			pic.Note = Format("read through the lock %s holds", Thread_Name(s.LockThread).c_str());
			copy(s.LockPixels, s.LockPitch);
		} else {
			DDSURFACEDESC locked;
			std::memset(&locked, 0, sizeof(locked));
			locked.dwSize = sizeof(locked);
			HRESULT const result = native->Lock(nullptr, &locked,
				(onGameThread ? DDLOCK_WAIT : 0) | DDLOCK_READONLY | DDLOCK_NOSYSLOCK, nullptr);
			if (result == DD_OK) {
				copy(locked.lpSurface, static_cast<int>(locked.lPitch));
				native->Unlock(locked.lpSurface);
			} else {
				pic.Note = "lock refused: " + Result_Text(result);
			}
		}
		Pictures.push_back(std::move(pic));
	}
}

// Asks the game's thread for a snapshot; takes it here when it does not
// answer within 2.5 seconds.
std::string Snapshot()
{
	::ResetEvent(SnapshotDone);
	::InterlockedExchange(&SnapshotRequest, 1);
	DWORD const waited = ::WaitForSingleObject(SnapshotDone, 2500);
	if (waited == WAIT_OBJECT_0) {
		::InterlockedExchange(&SnapshotRequest, 0);
		return "taken on the game's thread";
	}
	if (::InterlockedCompareExchange(&SnapshotRequest, 0, 1) == 1) {
		Take_Snapshot(false);
		return "the game's thread did not answer in 2.5 s: taken on the recorder's";
	}
	// The game's thread is taking it.
	::WaitForSingleObject(SnapshotDone, 10000);
	::InterlockedExchange(&SnapshotRequest, 0);
	return "taken on the game's thread (late)";
}

// The snapshot's pictures written beside the report and let go; the
// list of them answered.
std::string Save_Pictures(std::string const & dir, char const * suffix)
{
	std::string list;
	for (Picture const & p : Pictures) {
		list += Format("  %-18s %4dx%-4d %2d bits %s\n", p.Name.c_str(), p.Width, p.Height, p.Bits, p.Note.c_str());
		if (!p.Pixels.empty()) {
			Write_Bmp(dir + p.Name + suffix + ".bmp", p.Width, p.Height, p.Bits, p.Masks, p.Pixels.data(), p.Pitch);
		}
	}
	Pictures.clear();
	Pictures.shrink_to_fit();
	return list;
}

// The desktop as Windows (Wine) has it.
void Write_Desktop(std::string const & path)
{
	HDC const screen = ::GetDC(nullptr);
	if (screen == nullptr) {
		return;
	}
	int const width = ::GetDeviceCaps(screen, HORZRES);
	int const height = ::GetDeviceCaps(screen, VERTRES);
	BITMAPINFO info;
	std::memset(&info, 0, sizeof(info));
	info.bmiHeader.biSize = sizeof(info.bmiHeader);
	info.bmiHeader.biWidth = width;
	info.bmiHeader.biHeight = -height;
	info.bmiHeader.biPlanes = 1;
	info.bmiHeader.biBitCount = 32;
	info.bmiHeader.biCompression = BI_RGB;
	void * bits = nullptr;
	HBITMAP const bitmap = ::CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
	HDC const memory = ::CreateCompatibleDC(screen);
	if (bitmap != nullptr && memory != nullptr) {
		HGDIOBJ const old = ::SelectObject(memory, bitmap);
		::BitBlt(memory, 0, 0, width, height, screen, 0, 0, SRCCOPY);
		::GdiFlush();
		unsigned const masks[3] = {0xFF0000, 0xFF00, 0xFF};
		Write_Bmp(path, width, height, 32, masks, static_cast<unsigned char const *>(bits), width * 4);
		::SelectObject(memory, old);
	}
	if (memory != nullptr) {
		::DeleteDC(memory);
	}
	if (bitmap != nullptr) {
		::DeleteObject(bitmap);
	}
	::ReleaseDC(nullptr, screen);
}

// ---------------------------------------------------------------------
// The game's thread sampled: its EIP and the return addresses on its
// stack, 20 times a second (OPENYR_RECORD_RATE= a second, at most 1,000,
// on a thread of its own), the last 16,384 kept.

struct Sample
{
	int64_t Time;
	int32_t Frame;
	uint32_t Eip;
	uint32_t Addr[14];
};

constexpr uint32_t SampleSize = 16384;
int SampleRate = 20;
Sample * Samples = nullptr;
uint32_t SampleHead = 0;
uintptr_t StackCopy[1024];

void Sample_Game()
{
	if (MainHandle == nullptr || ::SuspendThread(MainHandle) == static_cast<DWORD>(-1)) {
		return;
	}
	CONTEXT c;
	std::memset(&c, 0, sizeof(c));
	c.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
	bool const got = ::GetThreadContext(MainHandle, &c) != 0;
	size_t words = 0;
	if (got && c.Esp != 0 && c.Esp < MainStackBase) {
		words = std::min<size_t>(1024, (MainStackBase - c.Esp) / sizeof(uintptr_t));
		std::memcpy(StackCopy, reinterpret_cast<void const *>(static_cast<uintptr_t>(c.Esp)), words * sizeof(uintptr_t));
	}
	::ResumeThread(MainHandle);
	if (!got) {
		return;
	}
	Sample & s = Samples[SampleHead++ & (SampleSize - 1)];
	s.Time = Now();
	s.Frame = Game_Frame();
	s.Eip = static_cast<uint32_t>(c.Eip);
	int const n = Scan(StackCopy, StackCopy + words, s.Addr, 14);
	for (int i = n; i < 14; ++i) {
		s.Addr[i] = 0;
	}
}

// ---------------------------------------------------------------------
// The watch: counts, the summary, the triggers, the dumps.

struct Seen
{
	LONG BltDestOk = 0, BltDestFail = 0, BltSource = 0, BltSourceFail = 0, LockOk = 0, LockFail = 0, Unlocks = 0,
		 UnlockFail = 0, Lost = 0, Restores = 0;
};

Seen * Previous = nullptr; // each surface's counts at the last summary
uint32_t Printed = 0;      // the ring's events looked at so far
struct FramePoint
{
	int64_t Time;
	int Frame;
};
std::vector<FramePoint> FrameHistory; // every 100 ms, the last 90 seconds
LONG LastPresentOkCount = 0;
LONG LastPresentFailCount = 0;
LONG LastFloods = 0;
LONG LastIsLost = 0;
int LastFrame = 0;
int SehThisSecond = 0;
int ThrowsThisSecond = 0;
int MessagesThisSecond = 0;
int NotableThisSecond = 0;
int Dumps = 0;
int HotkeyDumps = 0;
int64_t FocusMismatchSince = 0;
bool HotkeyDown = false;

enum Reason
{
	RNoPresent,
	RStuckLock,
	RReleasedLocked,
	RCompositeIdle,
	RFocusMismatch,
	RGameSilent,
	RHotkey,
	RTest,
	RCrash,
	RCount
};

char const * const ReasonNames[RCount] = {"no-present", "stuck-lock", "released-locked", "composite-idle",
	"focus-mismatch", "game-silent", "hotkey", "test", "crash"};
int64_t ReasonFired[RCount] = {};

int Frame_At(int64_t time)
{
	int frame = FrameHistory.empty() ? Game_Frame() : FrameHistory.front().Frame;
	for (FramePoint const & p : FrameHistory) {
		if (p.Time > time) {
			break;
		}
		frame = p.Frame;
	}
	return frame;
}

std::string Describe_Event(Event const & e, Symbols * symbols, RoleView const (&roles)[RoleCount], bool chain);

// What the ring holds since the last look: the notable events written
// out as lines (at most 40 a second), the rest counted.
void Look_At_Ring(RoleView const (&roles)[RoleCount])
{
	uint32_t const head = __atomic_load_n(&Head, __ATOMIC_ACQUIRE);
	if (head - Printed > RingSize) {
		Write_Line(Format("%s   (the recorder fell behind: %u events not looked at)", Clock().c_str(), head - Printed - RingSize));
		Printed = head - RingSize;
	}
	for (; Printed != head; ++Printed) {
		Event const & e = Ring[Printed & (RingSize - 1)];
		if (__atomic_load_n(&e.Seq, __ATOMIC_ACQUIRE) != Printed + 1) {
			break; // still being written
		}
		uint8_t const kind = e.Kind & ~HasChain;
		bool notable = false;
		if (kind == KPosted || kind == KSent) {
			++MessagesThisSecond;
			notable = Notable_Message(e.B);
		} else if (kind == KSeh) {
			++SehThisSecond;
			notable = true;
		} else if (kind == KThrow) {
			++ThrowsThisSecond;
			notable = ThrowsThisSecond <= 5;
		} else if (kind == KNote) {
			notable = true;
		} else if (kind == KSurface) {
			Call const call = static_cast<Call>(e.Sub);
			notable = call == Call::MakeSurface || call == Call::ReleaseSurface || call == Call::Restore
				|| call == Call::GetAttached || (e.Result != DD_OK && call != Call::IsLost)
				|| (call == Call::IsLost && e.Result != DD_OK);
		}
		if (notable) {
			if (++NotableThisSecond <= 40) {
				Write_Line("    " + Describe_Event(e, nullptr, roles, false));
			}
		}
	}
}

// What the game's own globals say.
std::string Game_State()
{
	HWND const window = static_cast<HWND>(Game::hWnd);
	RECT client{};
	POINT corner{};
	bool const hasClient = window != nullptr && ::GetClientRect(window, &client) && ::ClientToScreen(window, &corner);
	HWND const foreground = ::GetForegroundWindow();
	return Format("frame=%d act=%d foc=%d windowed=%d dlg=%d inputlocked=%d mouse=%d wnd[fg=%d icon=%d vis=%d cl=%s]",
		Game_Frame(), Game::IsActive ? 1 : 0, DSurface::IsFocused ? 1 : 0, DSurface::WindowedMode ? 1 : 0,
		Unsorted::WSDialogCount, Unsorted::UserInputLocked ? 1 : 0, Game::MouseThread.CallCount,
		window != nullptr && foreground == window ? 1 : 0, window != nullptr && ::IsIconic(window) ? 1 : 0,
		window != nullptr && ::IsWindowVisible(window) ? 1 : 0,
		hasClient ? Format("%ldx%ld@%ld,%ld", client.right, client.bottom, corner.x, corner.y).c_str() : "-");
}

std::string Memory_State()
{
	using Info = BOOL(WINAPI *)(HANDLE, PPROCESS_MEMORY_COUNTERS, DWORD);
	static Info const info = reinterpret_cast<Info>(
		reinterpret_cast<void *>(::GetProcAddress(::GetModuleHandleA("kernel32.dll"), "K32GetProcessMemoryInfo")));
	PROCESS_MEMORY_COUNTERS_EX counters;
	std::memset(&counters, 0, sizeof(counters));
	counters.cb = sizeof(counters);
	unsigned commitMb = 0;
	unsigned workingMb = 0;
	if (info != nullptr
		&& info(::GetCurrentProcess(), reinterpret_cast<PPROCESS_MEMORY_COUNTERS>(&counters), sizeof(counters))) {
		// Wine leaves PrivateUsage 0; the page file use is the commit.
		commitMb = static_cast<unsigned>(std::max(counters.PrivateUsage, counters.PagefileUsage) >> 20);
		workingMb = static_cast<unsigned>(counters.WorkingSetSize >> 20);
	}
	DWORD handles = 0;
	::GetProcessHandleCount(::GetCurrentProcess(), &handles);
	return Format("mem commit=%uM ws=%uM handles=%lu", commitMb, workingMb, handles);
}

std::string Address_Space()
{
	uintptr_t address = 0x10000;
	uintptr_t freeTotal = 0;
	uintptr_t largest = 0;
	MEMORY_BASIC_INFORMATION region;
	while (address < 0xFFFF0000u && ::VirtualQuery(reinterpret_cast<void const *>(address), &region, sizeof(region))) {
		if (region.State == MEM_FREE) {
			freeTotal += region.RegionSize;
			largest = std::max<uintptr_t>(largest, region.RegionSize);
		}
		uintptr_t const next = reinterpret_cast<uintptr_t>(region.BaseAddress) + region.RegionSize;
		if (next <= address) {
			break;
		}
		address = next;
	}
	return Format("address space free %uM, largest block %uM", static_cast<unsigned>(freeTotal >> 20),
		static_cast<unsigned>(largest >> 20));
}

void Summary(RoleView const (&roles)[RoleCount])
{
	int const frame = Game_Frame();
	LONG const presentOk = PresentOk;
	LONG const presentFail = PresentFail;
	LONG const floods = Floods;
	LONG const isLost = IsLostOk;
	int64_t const now = Now();
	std::string line = Format("%s f=+%d pres=%ld/%ld", Clock().c_str(), frame - LastFrame, presentOk - LastPresentOkCount,
		presentFail - LastPresentFailCount);
	if (presentFail != LastPresentFailCount) {
		line += "(" + Result_Text(LastPresentFailResult) + ")";
	}
	line += Format(" lastpres=%.1fs ", LastPresentOk != 0 ? Seconds(now - LastPresentOk) : -1.0);
	line += Game_State();
	line += " |";
	LONG const count = SurfaceCount;
	for (LONG i = 0; i < count; ++i) {
		SurfaceEntry const & s = Surfaces[i];
		Seen & was = Previous[i];
		Seen const is{s.BltDestOk, s.BltDestFail, s.BltSource, s.BltSourceFail, s.LockOk, s.LockFail, s.Unlocks,
			s.UnlockFail, s.Lost, s.Restores};
		bool const active = is.BltDestOk != was.BltDestOk || is.BltDestFail != was.BltDestFail || is.BltSource != was.BltSource
			|| is.BltSourceFail != was.BltSourceFail || is.LockOk != was.LockOk || is.LockFail != was.LockFail
			|| is.Lost != was.Lost || is.Restores != was.Restores || is.UnlockFail != was.UnlockFail;
		if (active && s.Alive) {
			line += " " + Label(static_cast<int>(i), roles) + Format("[b%ld", is.BltDestOk - was.BltDestOk);
			if (is.BltDestFail != was.BltDestFail) {
				line += Format("/x%ld", is.BltDestFail - was.BltDestFail);
			}
			line += Format(" s%ld", is.BltSource - was.BltSource);
			if (is.BltSourceFail != was.BltSourceFail) {
				line += Format("/x%ld", is.BltSourceFail - was.BltSourceFail);
			}
			line += Format(" L%ld", is.LockOk - was.LockOk);
			if (is.LockFail != was.LockFail) {
				line += Format("/x%ld", is.LockFail - was.LockFail);
			}
			if (is.UnlockFail != was.UnlockFail) {
				line += Format(" U/x%ld", is.UnlockFail - was.UnlockFail);
			}
			if (is.Lost != was.Lost) {
				line += Format(" lost%ld", is.Lost - was.Lost);
			}
			if (is.Restores != was.Restores) {
				line += Format(" restore%ld", is.Restores - was.Restores);
			}
			if (s.LastFail != 0 && (is.BltDestFail != was.BltDestFail || is.LockFail != was.LockFail)) {
				line += " " + Result_Text(s.LastFail);
			}
			line += "]";
		}
		if (s.Alive && s.LockDepth > 0 && Seconds(now - s.LockTime) >= 0.25) {
			line += Format(" HELD:%s(by %s %.2fs since frame %d)", Label(static_cast<int>(i), roles).c_str(),
				Thread_Name(s.LockThread).c_str(), Seconds(now - s.LockTime), s.LockFrame);
		}
		was = is;
	}
	line += " | lvl";
	for (RoleView const & r : roles) {
		line += Format(" %c%d", r.Letter, r.Read ? r.LockLevel : -1);
	}
	line += Format(" | msg %d +%ld moves", MessagesThisSecond, floods - LastFloods);
	line += Format(" | seh %d throw %d | islost %ld | ", SehThisSecond, ThrowsThisSecond, isLost - LastIsLost);
	line += Memory_State();
	Write_Line(line);
	LastFrame = frame;
	LastPresentOkCount = presentOk;
	LastPresentFailCount = presentFail;
	LastFloods = floods;
	LastIsLost = isLost;
	SehThisSecond = 0;
	ThrowsThisSecond = 0;
	MessagesThisSecond = 0;
	if (NotableThisSecond > 40) {
		Write_Line(Format("    ... %d more notable events this second (see a dump's events.txt)", NotableThisSecond - 40));
	}
	NotableThisSecond = 0;
}

void Dump(Reason reason, std::string const & detail);

// The triggers, every 100 ms.
void Check(RoleView const (&roles)[RoleCount])
{
	int64_t const now = Now();
	int const frame = Game_Frame();
	auto fire = [&](Reason reason, std::string const & detail) {
		int64_t const cooldown = Ticks(reason == RHotkey ? 5.0 : 120.0);
		if (ReasonFired[reason] != 0 && now - ReasonFired[reason] < cooldown) {
			return;
		}
		if (reason == RHotkey ? HotkeyDumps >= 12 : Dumps >= 8) {
			return;
		}
		ReasonFired[reason] = now;
		if (reason == RHotkey) {
			++HotkeyDumps;
		} else {
			++Dumps;
		}
		Dump(reason, detail);
	};
	bool const focused = DSurface::IsFocused;
	bool primaryAlive = false;
	for (LONG i = 0; i < SurfaceCount; ++i) {
		if (Surfaces[i].Alive && (Surfaces[i].Caps & DDSCAPS_PRIMARYSURFACE) != 0) {
			primaryAlive = true;
		}
	}

	// Ctrl+Shift+F12.
	bool const down = (::GetAsyncKeyState(VK_F12) & 0x8000) != 0 && (::GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0
		&& (::GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
	if ((down && !HotkeyDown) || ::InterlockedExchange(&HotkeyAsked, 0) != 0) {
		Note("hotkey Ctrl+Shift+F12");
		fire(RHotkey, "Ctrl+Shift+F12 pressed");
	}
	HotkeyDown = down;

	if (CrashAsked == 1) {
		::InterlockedExchange(&CrashAsked, 2);
		++Dumps;
		Dump(RCrash, CrashDetail);
		::SetEvent(CrashDone);
	}

	if (ReleasedLocked == 1) {
		int const index = ReleasedEntry;
		SurfaceEntry const & s = Surfaces[index >= 0 ? index : 0];
		fire(RReleasedLocked, Format("surface #%d (%dx%d) released while locked by %s since %.3fs before (frame %d), event %u",
								  index, s.Width, s.Height, Thread_Name(s.LockThread).c_str(), Seconds(s.Gone - s.LockTime),
								  s.LockFrame, ReleasedSeq));
		::InterlockedExchange(&ReleasedLocked, 2); // once a run
	}

	for (LONG i = 0; i < SurfaceCount; ++i) {
		SurfaceEntry const & s = Surfaces[i];
		if (s.Alive && s.LockDepth > 0 && now - s.LockTime > Ticks(2.0) && frame - s.LockFrame >= 10) {
			fire(RStuckLock, Format("%s held locked by %s for %.1fs (since frame %d, now %d), lock event %u",
								 Label(static_cast<int>(i), roles).c_str(), Thread_Name(s.LockThread).c_str(),
								 Seconds(now - s.LockTime), s.LockFrame, frame, s.LockSeq));
			break;
		}
	}

	if (focused && primaryAlive && LastPresentOk != 0 && now - LastPresentOk > Ticks(3.0)
		&& frame - Frame_At(LastPresentOk) >= 10) {
		fire(RNoPresent, Format("no present for %.1fs while frames went %d -> %d; %ld presents failed (last %s)",
							 Seconds(now - LastPresentOk), Frame_At(LastPresentOk), frame, PresentFail,
							 Result_Text(LastPresentFailResult).c_str()));
	}

	for (RoleView const & r : roles) {
		if (r.Letter != 'C' || r.Adapter == nullptr) {
			continue;
		}
		int const index = Find(r.Adapter);
		if (index >= 0) {
			SurfaceEntry const & s = Surfaces[index];
			int64_t const last = s.LastActivity != 0 ? s.LastActivity : s.Made;
			if (focused && now - last > Ticks(3.0) && frame - Frame_At(last) >= 10 && LastPresentOk != 0
				&& now - LastPresentOk < Ticks(1.0)) {
				fire(RCompositeIdle, Format("Composite not drawn for %.1fs while frames went %d -> %d and presents go on",
										 Seconds(now - last), Frame_At(last), frame));
			}
		}
	}

	HWND const window = static_cast<HWND>(Game::hWnd);
	if (!focused && window != nullptr && ::GetForegroundWindow() == window && ::IsWindowVisible(window) && !::IsIconic(window)) {
		if (FocusMismatchSince == 0) {
			FocusMismatchSince = now;
		} else if (now - FocusMismatchSince > Ticks(3.0) && frame - Frame_At(FocusMismatchSince) >= 10) {
			fire(RFocusMismatch, Format("the game says it lost the focus, its window has been in front %.1fs",
									  Seconds(now - FocusMismatchSince)));
		}
	} else {
		FocusMismatchSince = 0;
	}

	int64_t const lastGame = LastMainEvent;
	if (focused && lastGame != 0 && now - lastGame > Ticks(10.0)
		&& Frame_At(lastGame) - Frame_At(lastGame - Ticks(5.0)) >= 5) {
		fire(RGameSilent, Format("the game's thread has made no DirectDraw call for %.1fs (frame %d then, %d now)",
							   Seconds(now - lastGame), Frame_At(lastGame), frame));
	}
}

// ---------------------------------------------------------------------
// Dumps.

std::string Describe_Event(Event const & e, Symbols * symbols, RoleView const (&roles)[RoleCount], bool chain)
{
	uint8_t const kind = e.Kind & ~HasChain;
	std::string text = Format("%10.3f #%u %-8s f%-6d ", Ms(e.Time), e.Seq - 1, Thread_Name(e.Thread).c_str(), e.Frame);
	int const index = static_cast<int>(e.Spare) - 1;
	switch (kind) {
	case KSurface: {
		Call const call = static_cast<Call>(e.Sub);
		text += Format("%-8s %s", Call_Name(e.Sub), Label(index, roles).c_str());
		if (call == Call::Blt) {
			text += Format(" <- %s", e.B == 0 ? "fill" : Label(static_cast<int>(e.P) - 1, roles).c_str());
			if (e.R[0] != -1 || e.R[2] != -1) {
				text += Format(" [%d,%d,%d,%d]", e.R[0], e.R[1], e.R[2], e.R[3]);
			}
			if (e.R[4] != -1 || e.R[6] != -1) {
				text += Format(" from [%d,%d,%d,%d]", e.R[4], e.R[5], e.R[6], e.R[7]);
			}
			text += Format(" flags=0x%x", e.Flags);
		} else if (call == Call::Lock) {
			text += Format(" flags=0x%x pixels=0x%08x pitch=%d", e.Flags, e.P, e.R[4]);
		} else if (call == Call::MakeSurface) {
			text += Format(" %dx%d %d bits caps=0x%x", e.R[0], e.R[1], e.R[2], e.Flags);
		} else if (call == Call::ReleaseSurface) {
			text += Format(" refs left %d", e.Result);
		} else if (call == Call::GetAttached) {
			text += Format(" caps=0x%x -> 0x%08x", e.Flags, e.B);
		}
		if (call != Call::ReleaseSurface) {
			text += " = " + Result_Text(e.Result);
		}
		break;
	}
	case KPosted:
	case KSent: {
		char const * name = Message_Name(e.B);
		text += Format("%s %s(0x%x) wnd=%08x w=0x%x l=0x%x", kind == KSent ? "sent  " : "posted",
			name != nullptr ? name : "WM", e.B, e.A, e.P, static_cast<unsigned>(e.Result));
		break;
	}
	case KSeh:
		text += Format("EXCEPTION 0x%08x at %s (info 0x%x, 0x%08x)", e.A,
			symbols != nullptr ? symbols->Name(e.B).c_str() : Format("0x%08x", e.B).c_str(), e.Flags, e.P);
		break;
	case KThrow: {
		char const * name = reinterpret_cast<char const *>(static_cast<uintptr_t>(e.A));
		std::string type = "?";
		if (name != nullptr) {
			int status = -1;
			char * made = abi::__cxa_demangle(name, nullptr, nullptr, &status);
			type = status == 0 && made != nullptr ? made : name;
			std::free(made);
		}
		text += Format("THROW %s from %s", type.c_str(),
			symbols != nullptr ? symbols->Name(e.B).c_str() : Format("0x%08x", e.B).c_str());
		break;
	}
	case KNote:
		text += Format("NOTE %s", reinterpret_cast<char const *>(static_cast<uintptr_t>(e.A)));
		break;
	default:
		text += "?";
		break;
	}
	if (chain && (e.Kind & HasChain) != 0 && symbols != nullptr) {
		Chain const & c = Chains[(e.Seq - 1) & (ChainSize - 1)];
		if (__atomic_load_n(&c.Seq, __ATOMIC_ACQUIRE) == e.Seq) {
			text += "\n           " + Chain_Text(*symbols, c.Addr, ChainLength, 10);
		}
	}
	return text;
}

void Dump_Threads(FILE * out, Symbols & symbols)
{
	HANDLE const snap = ::CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
	if (snap == INVALID_HANDLE_VALUE) {
		std::fprintf(out, "no thread list\n");
		return;
	}
	THREADENTRY32 entry;
	entry.dwSize = sizeof(entry);
	DWORD const self = ::GetCurrentProcessId();
	std::vector<uintptr_t> stack(4096);
	for (BOOL more = ::Thread32First(snap, &entry); more; more = ::Thread32Next(snap, &entry)) {
		if (entry.th32OwnerProcessID != self || entry.th32ThreadID == WatchThread) {
			continue;
		}
		HANDLE const thread = ::OpenThread(
			THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, entry.th32ThreadID);
		if (thread == nullptr) {
			continue;
		}
		CONTEXT c;
		std::memset(&c, 0, sizeof(c));
		c.ContextFlags = CONTEXT_FULL;
		size_t words = 0;
		bool got = false;
		if (::SuspendThread(thread) != static_cast<DWORD>(-1)) {
			got = ::GetThreadContext(thread, &c) != 0;
			if (got) {
				MEMORY_BASIC_INFORMATION region;
				if (::VirtualQuery(reinterpret_cast<void const *>(static_cast<uintptr_t>(c.Esp)), &region, sizeof(region))
					&& region.State == MEM_COMMIT) {
					uintptr_t const end = reinterpret_cast<uintptr_t>(region.BaseAddress) + region.RegionSize;
					words = std::min<size_t>(stack.size(), (end - c.Esp) / sizeof(uintptr_t));
					std::memcpy(stack.data(), reinterpret_cast<void const *>(static_cast<uintptr_t>(c.Esp)),
						words * sizeof(uintptr_t));
				}
			}
			::ResumeThread(thread);
		}
		FILETIME made, ended, kernel, user;
		double cpu = 0;
		if (::GetThreadTimes(thread, &made, &ended, &kernel, &user)) {
			cpu = (static_cast<double>((static_cast<uint64_t>(kernel.dwHighDateTime) << 32) | kernel.dwLowDateTime)
					  + static_cast<double>((static_cast<uint64_t>(user.dwHighDateTime) << 32) | user.dwLowDateTime))
				/ 1e7;
		}
		std::fprintf(out, "thread %s (id %lu) priority %d cpu %.1fs\n", Thread_Name(entry.th32ThreadID).c_str(),
			entry.th32ThreadID, ::GetThreadPriority(thread), cpu);
		if (got) {
			std::fprintf(out, "  eip %s\n  esp=%08lx ebp=%08lx eax=%08lx ebx=%08lx ecx=%08lx edx=%08lx esi=%08lx edi=%08lx\n",
				symbols.Name(c.Eip).c_str(), c.Esp, c.Ebp, c.Eax, c.Ebx, c.Ecx, c.Edx, c.Esi, c.Edi);
			uint32_t chain[48];
			int const n = Scan(stack.data(), stack.data() + words, chain, 48);
			std::string last;
			for (int i = 0; i < n; ++i) {
				std::string const name = symbols.Name(chain[i]);
				if (name != last && !Own_Frame(Brief(name))) {
					std::fprintf(out, "    < %s\n", name.c_str());
				}
				last = name;
			}
		} else {
			std::fprintf(out, "  (no context)\n");
		}
		::CloseHandle(thread);
	}
	::CloseHandle(snap);
}

void Dump_Samples(FILE * out, Symbols & symbols, std::vector<Sample> const & samples)
{
	int64_t const now = Now();
	auto function = [&](uint32_t address) {
		std::string const name = Brief(symbols.Name(address));
		return name.substr(0, name.rfind('+'));
	};
	for (int byGame = 0; byGame < 2; ++byGame) {
		for (double window : {2.0, 10.0, 60.0}) {
			std::map<std::string, int> places;
			int total = 0;
			for (Sample const & s : samples) {
				if (now - s.Time > Ticks(window)) {
					continue;
				}
				uint32_t where = s.Eip;
				if (byGame != 0 && !(where >= TextBegin && where < TextEnd)) {
					// In Wine or the system: the game's own function that
					// called down there.
					for (uint32_t a : s.Addr) {
						if (a != 0 && !Own_Frame(Brief(symbols.Name(a)))) {
							where = a;
							break;
						}
					}
				}
				++places[function(where)];
				++total;
			}
			std::vector<std::pair<int, std::string>> sorted;
			for (auto const & p : places) {
				sorted.push_back({p.second, p.first});
			}
			std::sort(sorted.rbegin(), sorted.rend());
			std::fprintf(out, "%s, the last %.0f s (%d samples):\n",
				byGame != 0 ? "The game's own function nearest where its thread was (the caller of Wine or the system)"
							: "Where the game's thread was",
				window, total);
			for (size_t i = 0; i < sorted.size() && i < 40; ++i) {
				std::fprintf(out, "  %5.1f%%  %s\n", 100.0 * sorted[i].first / std::max(total, 1), sorted[i].second.c_str());
			}
			std::fprintf(out, "\n");
		}
	}
	// Inclusive: each sample counts once for every function of the game's
	// on its stack (the EIP's and the return addresses found; a few may be
	// stale).
	for (double window : {10.0, 60.0}) {
		std::map<std::string, int> on;
		int total = 0;
		for (Sample const & s : samples) {
			if (now - s.Time > Ticks(window)) {
				continue;
			}
			++total;
			std::set<std::string> seen;
			if (s.Eip >= TextBegin && s.Eip < TextEnd) {
				seen.insert(function(s.Eip));
			}
			for (uint32_t a : s.Addr) {
				if (a != 0 && a >= TextBegin && a < TextEnd) {
					seen.insert(function(a));
				}
			}
			for (std::string const & name : seen) {
				++on[name];
			}
		}
		std::vector<std::pair<int, std::string>> sorted;
		for (auto const & p : on) {
			sorted.push_back({p.second, p.first});
		}
		std::sort(sorted.rbegin(), sorted.rend());
		std::fprintf(out, "On the game's thread's stack (inclusive), the last %.0f s (%d samples):\n", window, total);
		for (size_t i = 0; i < sorted.size() && i < 80; ++i) {
			std::fprintf(out, "  %5.1f%%  %s\n", 100.0 * sorted[i].first / std::max(total, 1), sorted[i].second.c_str());
		}
		std::fprintf(out, "\n");
	}
	std::fprintf(out, "The last 400 samples, newest last:\n");
	size_t const from = samples.size() > 400 ? samples.size() - 400 : 0;
	for (size_t i = from; i < samples.size(); ++i) {
		Sample const & s = samples[i];
		std::fprintf(out, "%10.3f f%-6d %s\n           %s\n", Ms(s.Time), s.Frame, Brief(symbols.Name(s.Eip)).c_str(),
			Chain_Text(symbols, s.Addr, 14, 14).c_str());
	}
}

int DumpNumber = 0;

void Dump(Reason reason, std::string const & detail)
{
	int64_t const started = Now();
	SYSTEMTIME t;
	::GetLocalTime(&t);
	std::string const dir = SessionDir
		+ Format("dump-%02d-%s-%02d%02d%02d\\", ++DumpNumber, ReasonNames[reason], t.wHour, t.wMinute, t.wSecond);
	Make_Folders(dir.substr(0, dir.size() - 1));
	Write_Line(Format("%s *** %s: %s -> %s", Clock().c_str(), ReasonNames[reason], detail.c_str(), dir.c_str()));

	// The memory as it is now, before more comes in.
	uint32_t const head = __atomic_load_n(&Head, __ATOMIC_ACQUIRE);
	std::vector<Event> events;
	uint32_t const first = head > RingSize ? head - RingSize : 0;
	events.reserve(head - first);
	for (uint32_t seq = first; seq != head; ++seq) {
		Event const & e = Ring[seq & (RingSize - 1)];
		if (__atomic_load_n(&e.Seq, __ATOMIC_ACQUIRE) == seq + 1) {
			events.push_back(e);
		}
	}
	std::vector<Sample> samples;
	uint32_t const sampleHead = SampleHead;
	for (uint32_t i = sampleHead > SampleSize ? sampleHead - SampleSize : 0; i != sampleHead; ++i) {
		samples.push_back(Samples[i & (SampleSize - 1)]);
	}
	RoleView roles[RoleCount];
	Read_Roles(roles);
	std::string const gameState = Game_State();

	// The first pictures, then the threads.
	std::string const firstHow = Snapshot();
	std::string const firstList = Save_Pictures(dir, "_a");
	Write_Desktop(dir + "desktop_a.bmp");

	Symbols symbols;
	bool const named = symbols.Load();

	FILE * threads = std::fopen((dir + "threads.txt").c_str(), "w");
	if (threads != nullptr) {
		Dump_Threads(threads, symbols);
		std::fclose(threads);
	}

	FILE * report = std::fopen((dir + "report.txt").c_str(), "w");
	if (report != nullptr) {
		std::fprintf(report, "OpenYR freeze recorder dump %d\nreason: %s\n%s\n\n", DumpNumber, ReasonNames[reason], detail.c_str());
		std::fprintf(report, "time %04d-%02d-%02d %02d:%02d:%02d, %.1f s into the run, tick %lu\n", t.wYear, t.wMonth,
			t.wDay, t.wHour, t.wMinute, t.wSecond, Seconds(started - Origin), ::GetTickCount());
		std::fprintf(report, "symbols: %s\n", named ? "the executable's own" : "none (addresses only)");
		std::fprintf(report, "game: %s\n", gameState.c_str());
		std::fprintf(report, "%s, %s\n", Memory_State().c_str(), Address_Space().c_str());
		std::fprintf(report, "presents ok %ld, failed %ld (last failure %s, %.1fs ago), last ok %.1fs ago\n", PresentOk,
			PresentFail, Result_Text(LastPresentFailResult).c_str(),
			LastPresentFail != 0 ? Seconds(started - LastPresentFail) : -1.0,
			LastPresentOk != 0 ? Seconds(started - LastPresentOk) : -1.0);
		HWND const window = static_cast<HWND>(Game::hWnd);
		std::fprintf(report, "\nWindows:\n  game      %s\n  foreground %s\n", Window_Text(window).c_str(),
			Window_Text(::GetForegroundWindow()).c_str());
		GUITHREADINFO gui;
		std::memset(&gui, 0, sizeof(gui));
		gui.cbSize = sizeof(gui);
		if (::GetGUIThreadInfo(MainThread, &gui)) {
			std::fprintf(report, "  the game thread's active %s\n  focus %s\n  capture %s\n  flags 0x%lx\n",
				Window_Text(gui.hwndActive).c_str(), Window_Text(gui.hwndFocus).c_str(), Window_Text(gui.hwndCapture).c_str(),
				gui.flags);
		}
		if (window != nullptr) {
			RECT r{};
			::GetWindowRect(window, &r);
			std::fprintf(report, "  game window rect %ld,%ld-%ld,%ld style 0x%lx exstyle 0x%lx enabled %d\n", r.left, r.top,
				r.right, r.bottom, static_cast<unsigned long>(::GetWindowLongA(window, GWL_STYLE)),
				static_cast<unsigned long>(::GetWindowLongA(window, GWL_EXSTYLE)), ::IsWindowEnabled(window) ? 1 : 0);
		}
		DEVMODEA mode;
		std::memset(&mode, 0, sizeof(mode));
		mode.dmSize = sizeof(mode);
		if (::EnumDisplaySettingsA(nullptr, ENUM_CURRENT_SETTINGS, &mode)) {
			std::fprintf(report, "  display %lux%lu %lu bits %lu Hz\n", mode.dmPelsWidth, mode.dmPelsHeight,
				mode.dmBitsPerPel, mode.dmDisplayFrequency);
		}
		std::fprintf(report, "\nThe game's surfaces:\n");
		for (RoleView const & r : roles) {
			int const index = Find(r.Adapter);
			std::fprintf(report, "  %-9s %p adapter %p (%s) LockLevel %d Buffer %p\n", r.Name, r.Surface, r.Adapter,
				index >= 0 ? Label(index, roles).c_str() : "not known", r.LockLevel, r.Buffer);
		}
		std::fprintf(report, "\nEvery surface made (alive, and the last 40 gone):\n");
		LONG const count = SurfaceCount;
		int gone = 0;
		for (LONG i = count - 1; i >= 0; --i) {
			SurfaceEntry const & s = Surfaces[i];
			if (!s.Alive && ++gone > 40) {
				continue;
			}
			std::fprintf(report,
				"  %-22s %s %dx%d %d bits caps 0x%x made %.1fs (frame %d)%s blt %ld/x%ld src %ld/x%ld lock %ld/x%ld "
				"unlock %ld/x%ld lost %ld restore %ld last fail %s\n",
				Label(static_cast<int>(i), roles).c_str(), s.Alive ? "alive" : "GONE ", s.Width, s.Height, s.Bits, s.Caps,
				Seconds(s.Made - Origin), s.MadeFrame,
				s.Alive ? "" : Format(", gone %.1fs", Seconds(s.Gone - Origin)).c_str(), s.BltDestOk, s.BltDestFail,
				s.BltSource, s.BltSourceFail, s.LockOk, s.LockFail, s.Unlocks, s.UnlockFail, s.Lost, s.Restores,
				Result_Text(s.LastFail).c_str());
			if (s.LockDepth > 0) {
				std::fprintf(report, "      HELD LOCKED (depth %ld) by %s for %.2fs, since frame %d, pixels %p; the lock:\n",
					s.LockDepth, Thread_Name(s.LockThread).c_str(), Seconds(started - s.LockTime), s.LockFrame, s.LockPixels);
				Chain const & c = Chains[s.LockSeq & (ChainSize - 1)];
				if (c.Seq == s.LockSeq + 1) {
					for (uint32_t a : c.Addr) {
						if (a != 0 && !Own_Frame(Brief(symbols.Name(a)))) {
							std::fprintf(report, "        < %s\n", symbols.Name(a).c_str());
						}
					}
				} else {
					std::fprintf(report, "        (its chain was overwritten)\n");
				}
			}
		}
		std::fprintf(report, "\nPictures a (%s):\n%s", firstHow.c_str(), firstList.c_str());
		std::fflush(report);
	}

	FILE * events_ = std::fopen((dir + "events.txt").c_str(), "w");
	if (events_ != nullptr) {
		std::fprintf(events_, "The last %zu events (ms since the start, sequence, thread, frame), newest last; '<' lines are the\n"
							  "caller's return addresses found on its stack, nearest first (a few may be stale).\n\n",
			events.size());
		for (Event const & e : events) {
			std::string const line = Describe_Event(e, &symbols, roles, true);
			std::fputs(line.c_str(), events_);
			std::fputc('\n', events_);
		}
		std::fclose(events_);
	}

	FILE * sampled = std::fopen((dir + "samples.txt").c_str(), "w");
	if (sampled != nullptr) {
		Dump_Samples(sampled, symbols, samples);
		std::fclose(sampled);
	}
	symbols.Free();

	// Two seconds on: the second pictures.
	int64_t const wait = Ticks(2.0) - (Now() - started);
	if (wait > 0) {
		::Sleep(static_cast<DWORD>(Seconds(wait) * 1000.0));
	}
	std::string const secondHow = Snapshot();
	std::string const secondList = Save_Pictures(dir, "_b");
	Write_Desktop(dir + "desktop_b.bmp");
	if (report != nullptr) {
		std::fprintf(report, "\nPictures b, %.1fs after the first (%s), frame %d:\n%s", Seconds(Now() - started),
			secondHow.c_str(), Game_Frame(), secondList.c_str());
		std::fprintf(report, "\nThe last summary lines:\n");
		::EnterCriticalSection(&FileGuard);
		std::vector<std::string> const lines = RecentLines;
		::LeaveCriticalSection(&FileGuard);
		size_t const from = lines.size() > 60 ? lines.size() - 60 : 0;
		for (size_t i = from; i < lines.size(); ++i) {
			std::fprintf(report, "%s\n", lines[i].c_str());
		}
		std::fprintf(report, "\nWine's log (wine.log here) was %s at the dump.\n", [] {
			WIN32_FILE_ATTRIBUTE_DATA data;
			return ::GetFileAttributesExA("wine.log", GetFileExInfoStandard, &data)
				? Format("%lu bytes", data.nFileSizeLow)
				: std::string("not found");
		}().c_str());
		std::fclose(report);
	}
	Write_Line(Format("%s *** dump %d written in %.1fs", Clock().c_str(), DumpNumber, Seconds(Now() - started)));
}

DWORD WINAPI Watch(void *)
{
	int tick = 0;
	int64_t lastSummary = Now();
	int64_t lastSpace = 0;
	double testDump = 0;
	if (char const * test = std::getenv("OPENYR_RECORD_TEST_DUMP")) {
		testDump = std::atof(test);
	}
	while (Running) {
		::Sleep(50);
		if (SampleRate == 20) {
			Sample_Game();
		}
		if (++tick % 2 != 0) {
			continue;
		}
		int64_t const now = Now();
		FrameHistory.push_back({now, Game_Frame()});
		if (FrameHistory.size() > 900) {
			FrameHistory.erase(FrameHistory.begin(), FrameHistory.begin() + 100);
		}
		RoleView roles[RoleCount];
		Read_Roles(roles);
		Look_At_Ring(roles);
		Check(roles);
		if (testDump > 0 && Seconds(now - Origin) >= testDump) {
			testDump = 0;
			Note("test dump (OPENYR_RECORD_TEST_DUMP)");
			Dump(RTest, "OPENYR_RECORD_TEST_DUMP");
		}
		if (now - lastSummary >= Ticks(1.0)) {
			lastSummary = now;
			Summary(roles);
			if (now - lastSpace >= Ticks(60.0)) {
				lastSpace = now;
				Write_Line(Format("%s   %s", Clock().c_str(), Address_Space().c_str()));
			}
		}
	}
	return 0;
}

// Sessions without a dump beyond the newest 40 are let go.
void Prune()
{
	WIN32_FIND_DATAA found;
	HANDLE const find = ::FindFirstFileA((Folder + "*").c_str(), &found);
	if (find == INVALID_HANDLE_VALUE) {
		return;
	}
	std::vector<std::string> sessions;
	do {
		if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0 && found.cFileName[0] != '.') {
			sessions.push_back(found.cFileName);
		}
	} while (::FindNextFileA(find, &found));
	::FindClose(find);
	std::sort(sessions.begin(), sessions.end());
	if (sessions.size() <= 40) {
		return;
	}
	for (size_t i = 0; i + 40 < sessions.size(); ++i) {
		std::string const dir = Folder + sessions[i] + "\\";
		WIN32_FIND_DATAA inner;
		HANDLE const look = ::FindFirstFileA((dir + "dump-*").c_str(), &inner);
		if (look != INVALID_HANDLE_VALUE) {
			::FindClose(look);
			continue;
		}
		::DeleteFileA((dir + "summary.log").c_str());
		::DeleteFileA((dir + "session.txt").c_str());
		::RemoveDirectoryA(dir.c_str());
	}
}

void Write_Session()
{
	FILE * f = std::fopen((SessionDir + "session.txt").c_str(), "w");
	if (f == nullptr) {
		return;
	}
	char path[MAX_PATH] = "";
	::GetModuleFileNameA(nullptr, path, sizeof(path));
	std::fprintf(f, "OpenYR freeze recorder\nexecutable %s\n", path);
	WIN32_FILE_ATTRIBUTE_DATA data;
	if (::GetFileAttributesExA(path, GetFileExInfoStandard, &data)) {
		SYSTEMTIME written;
		FILETIME local;
		::FileTimeToLocalFileTime(&data.ftLastWriteTime, &local);
		::FileTimeToSystemTime(&local, &written);
		std::fprintf(f, "  %lu bytes, written %04d-%02d-%02d %02d:%02d:%02d\n", data.nFileSizeLow, written.wYear,
			written.wMonth, written.wDay, written.wHour, written.wMinute, written.wSecond);
	}
	auto const * dos = reinterpret_cast<IMAGE_DOS_HEADER const *>(ImageBase);
	auto const * nt = reinterpret_cast<IMAGE_NT_HEADERS32 const *>(ImageBase + dos->e_lfanew);
	std::fprintf(f, "  linked 0x%08lx, loaded at 0x%08x, code 0x%08x-0x%08x\n", nt->FileHeader.TimeDateStamp,
		static_cast<unsigned>(ImageBase), static_cast<unsigned>(TextBegin), static_cast<unsigned>(TextEnd));
	std::fprintf(f, "command line %s\n", ::GetCommandLineA());
	char cwd[MAX_PATH] = "";
	::GetCurrentDirectoryA(sizeof(cwd), cwd);
	std::fprintf(f, "folder %s\n", cwd);
	for (char const * name : {"OPENYR_VERSION", "OPENYR_LOG", "OPENYR_SEED", "OPENYR_RECORD", "WINEDEBUG"}) {
		char const * value = std::getenv(name);
		std::fprintf(f, "%s=%s\n", name, value != nullptr ? value : "");
	}
	using Version = char const *(__cdecl *)();
	auto const version = reinterpret_cast<Version>(
		reinterpret_cast<void *>(::GetProcAddress(::GetModuleHandleA("ntdll.dll"), "wine_get_version")));
	std::fprintf(f, "wine %s\n", version != nullptr ? version() : "(not Wine)");
	SYSTEM_INFO system;
	::GetSystemInfo(&system);
	std::fprintf(f, "processors %lu\n", system.dwNumberOfProcessors);
	char section[4096] = "";
	DWORD const got = ::GetPrivateProfileSectionA("Video", section, sizeof(section), ".\\RA2MD.ini");
	std::fprintf(f, "RA2MD.ini [Video]:\n");
	for (DWORD i = 0; i < got; i += static_cast<DWORD>(std::strlen(section + i)) + 1) {
		std::fprintf(f, "  %s\n", section + i);
	}
	std::fclose(f);
}

// The faster sampler (OPENYR_RECORD_RATE above 20).
DWORD WINAPI Sampler(void *)
{
	int const wait = std::max(1, 1000 / SampleRate);
	while (Running) {
		::Sleep(static_cast<DWORD>(wait));
		Sample_Game();
	}
	return 0;
}

LPTOP_LEVEL_EXCEPTION_FILTER PreviousFilter = nullptr;

// An exception nothing handled: the watch writes a dump (the exception's
// event and the threads) before the process ends; up to 2 minutes.
LONG WINAPI Crash_Filter(EXCEPTION_POINTERS * info)
{
	if (Running && ::GetCurrentThreadId() != WatchThread && CrashDone != nullptr && CrashAsked == 0) {
		EXCEPTION_RECORD const * const x = info != nullptr ? info->ExceptionRecord : nullptr;
		// An access violation's parameters: what it did (0 read, 1 write, 8
		// execute) and where.
		bool const access = x != nullptr && x->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && x->NumberParameters >= 2;
		char const * const did = !access ? "-"
			: x->ExceptionInformation[0] == 1 ? "writing"
			: x->ExceptionInformation[0] == 8 ? "executing"
											   : "reading";
		std::snprintf(CrashDetail, sizeof(CrashDetail), "unhandled exception 0x%08lX at 0x%08X (%s 0x%08X) on thread %lu",
			x != nullptr ? static_cast<unsigned long>(x->ExceptionCode) : 0ul,
			x != nullptr ? static_cast<unsigned>(reinterpret_cast<uintptr_t>(x->ExceptionAddress)) : 0u, did,
			access ? static_cast<unsigned>(x->ExceptionInformation[1]) : 0u, static_cast<unsigned long>(::GetCurrentThreadId()));
		::InterlockedExchange(&CrashAsked, 1);
		::WaitForSingleObject(CrashDone, 120000);
	}
	return PreviousFilter != nullptr ? PreviousFilter(info) : EXCEPTION_CONTINUE_SEARCH;
}

} // namespace

namespace Recorder {

void Start(char const * folder)
{
	if (folder == nullptr || folder[0] == 0 || std::strcmp(folder, "0") == 0 || Running) {
		return;
	}
	::QueryPerformanceFrequency(&Frequency);
	Origin = Now();
	MainThread = ::GetCurrentThreadId();
	MainStackBase = reinterpret_cast<uintptr_t>(This_Stack_End());
	::DuplicateHandle(::GetCurrentProcess(), ::GetCurrentThread(), ::GetCurrentProcess(), &MainHandle,
		THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, 0);
	ImageBase = reinterpret_cast<uintptr_t>(::GetModuleHandleA(nullptr));
	auto const * dos = reinterpret_cast<IMAGE_DOS_HEADER const *>(ImageBase);
	auto const * nt = reinterpret_cast<IMAGE_NT_HEADERS32 const *>(ImageBase + dos->e_lfanew);
	auto const * sections = IMAGE_FIRST_SECTION(nt);
	for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
		if ((sections[i].Characteristics & IMAGE_SCN_CNT_CODE) != 0) {
			uintptr_t const begin = ImageBase + sections[i].VirtualAddress;
			uintptr_t const end = begin + sections[i].Misc.VirtualSize;
			TextBegin = TextBegin == 0 ? begin : std::min(TextBegin, begin);
			TextEnd = std::max(TextEnd, end);
		}
	}

	Folder = folder;
	if (std::strcmp(folder, "1") == 0) {
		Folder = "Records";
	}
	if (Folder.back() != '\\' && Folder.back() != '/') {
		Folder += '\\';
	}
	SYSTEMTIME t;
	::GetLocalTime(&t);
	SessionDir = Folder + Format("%04d-%02d-%02d_%02d-%02d-%02d\\", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
	Make_Folders(SessionDir.substr(0, SessionDir.size() - 1));
	Prune();

	Ring = static_cast<Event *>(::VirtualAlloc(nullptr, sizeof(Event) * RingSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
	Chains = static_cast<Chain *>(::VirtualAlloc(nullptr, sizeof(Chain) * ChainSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
	Samples = static_cast<Sample *>(::VirtualAlloc(nullptr, sizeof(Sample) * SampleSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
	Surfaces = new (std::nothrow) SurfaceEntry[SurfaceCapacity];
	Previous = new (std::nothrow) Seen[SurfaceCapacity];
	if (Ring == nullptr || Chains == nullptr || Samples == nullptr || Surfaces == nullptr || Previous == nullptr) {
		return;
	}
	::InitializeCriticalSection(&SurfaceGuard);
	::InitializeCriticalSection(&FileGuard);
	SnapshotDone = ::CreateEventA(nullptr, TRUE, FALSE, nullptr);
	CrashDone = ::CreateEventA(nullptr, TRUE, FALSE, nullptr);
	if (char const * rate = std::getenv("OPENYR_RECORD_RATE")) {
		SampleRate = std::clamp(std::atoi(rate), 20, 1000);
	}
	SummaryFile = std::fopen((SessionDir + "summary.log").c_str(), "a");
	Write_Session();
	Write_Line(Format("%s recorder started: one line a second (f=+frames, pres=presents ok/failed, the game's flags and "
					  "window, then each surface that was used: b=Blts onto it, s=Blts from it, L=locks, /x=failures; "
					  "HELD=a lock kept 0.25 s or more; lvl=the game surfaces' lock counts); Ctrl+Shift+F12 writes a dump",
		Clock().c_str()));

	Running = true;
	Platform::SurfaceTrace::Sink = Surface_Sink;
	::AddVectoredExceptionHandler(1, Exception_Hook);
	SentHook = ::SetWindowsHookExA(WH_CALLWNDPROC, Sent_Hook, nullptr, MainThread);
	PostedHook = ::SetWindowsHookExA(WH_GETMESSAGE, Posted_Hook, nullptr, MainThread);
	HANDLE const watch = ::CreateThread(nullptr, 256 * 1024, Watch, nullptr, 0, &WatchThread);
	if (watch != nullptr) {
		::SetThreadPriority(watch, THREAD_PRIORITY_ABOVE_NORMAL);
		::CloseHandle(watch);
	}
	if (SampleRate != 20) {
		HANDLE const sampler = ::CreateThread(nullptr, 64 * 1024, Sampler, nullptr, 0, nullptr);
		if (sampler != nullptr) {
			::SetThreadPriority(sampler, THREAD_PRIORITY_HIGHEST);
			::CloseHandle(sampler);
		}
	}
	PreviousFilter = ::SetUnhandledExceptionFilter(Crash_Filter);
}

} // namespace Recorder
