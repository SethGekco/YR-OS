// Four functions without a caller that go through Windows (wave 25a, fork
// 1 second batch), through the shims a test answers:
// CDVolumeLock::Unlock_Logical_Volume (DeviceIoControl, a DOS IOCTL),
// Math::Clear_Sin_Code (VirtualQuery, VirtualProtect, the code store,
// FlushInstructionCache), Game::ReleaseOrCaptureMouse (the mouse's slots 5
// and 6, RedrawWindow) and Game::ProcessorScaled (the processor family,
// QueryPerformanceFrequency). Expected values by hand from the
// disassembly; ProcessorScaled's by hand with Python's exact fractions for
// the chopped products (a 1,000,000 Hz counter times 1e-06 is just under
// 1, so it chops to 0 MHz).
// VERIFIES 0x47A920
// VERIFIES 0x4CB4C0
// VERIFIES 0x776E70
// VERIFIES 0x68B8A0
#include "cddrive/cdvolumelock.h"
#include "game/processorscale.h"
#include "platform/cpu.h"
#include "platform/deviceio.h"
#include "platform/redrawwindow.h"
#include "platform/virtualmemory.h"
#include "runtime/math.h"
#include "runtime/mathpatch.h"
#include "runtime/millisecondtimerclass.h"
#include "shell/gamewindow.h"
#include "ui/wwmouseclass.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

// --- DeviceIoControl -------------------------------------------------------

char vwin32 = 0; // the device handle (a tag)

struct IoCall
{
	void * Device;
	unsigned Code;
	bool SameBlock;
	unsigned InSize;
	unsigned OutSize;
	bool HasCount;
	bool Overlapped;
	Platform::DiocRegisters In;
};

std::vector<IoCall> ioCalls;
// What each call answers and writes back: the answer, then EDX, EDI, ESI
// and Flags.
struct IoAnswer
{
	int Result;
	unsigned EDX;
	unsigned EDI;
	unsigned ESI;
	unsigned Flags;
};
std::vector<IoAnswer> ioAnswers;

int Io(void * device, unsigned code, void * in, unsigned inSize, void * out, unsigned outSize, unsigned * returned,
	void * overlapped)
{
	auto * const registers = static_cast<Platform::DiocRegisters *>(in);
	ioCalls.push_back(IoCall{device, code, in == out, inSize, outSize, returned != nullptr, overlapped != nullptr, *registers});
	IoAnswer const answer = ioAnswers.at(ioCalls.size() - 1);
	auto * const back = static_cast<Platform::DiocRegisters *>(out);
	back->EDX = answer.EDX;
	back->EDI = answer.EDI;
	back->ESI = answer.ESI;
	back->Flags = answer.Flags;
	*returned = 0x1C;
	return answer.Result;
}

bool IsUnlock(IoCall const & call, unsigned drive, unsigned category)
{
	return call.Device == &vwin32 && call.Code == 1 && call.SameBlock && call.InSize == 0x1C && call.OutSize == 0x1C
		&& call.HasCount && !call.Overlapped && call.In.EBX == drive && call.In.ECX == ((category << 8) | 0x6A)
		&& call.In.EAX == 0x440D;
}

bool Unlock(char drive, std::vector<IoAnswer> answers)
{
	ioCalls.clear();
	ioAnswers = std::move(answers);
	return CDVolumeLock::Unlock_Logical_Volume(nullptr, &vwin32, drive);
}

void TestUnlock()
{
	Platform::DeviceIoControlHandler = nullptr;
	Check("unlock: no device, false", !CDVolumeLock::Unlock_Logical_Volume(nullptr, &vwin32, 4));
	Platform::DeviceIoControlHandler = &Io;

	// The first category works: one call, the rest of the block cleared.
	Check("unlock: FAT32 works", Unlock(4, {{1, 0, 0, 0, 0}}));
	Check("unlock: one call", ioCalls.size() == 1 && IsUnlock(ioCalls[0], 4, 0x48));
	Check("unlock: cleared", ioCalls[0].In.EDX == 0 && ioCalls[0].In.EDI == 0 && ioCalls[0].In.ESI == 0
		&& ioCalls[0].In.Flags == 0);
	// The drive sign extended.
	Check("unlock: a high drive", Unlock(static_cast<char>(0x90), {{1, 0, 0, 0, 0}})
		&& IsUnlock(ioCalls[0], 0xFFFFFF90u, 0x48));
	// The carry set: the disk category next, from what came back.
	Check("unlock: carry, then the disk", Unlock(5, {{1, 0x11, 0x22, 0x33, 1}, {1, 0, 0, 0, 0}}));
	Check("unlock: two calls", ioCalls.size() == 2 && IsUnlock(ioCalls[0], 5, 0x48) && IsUnlock(ioCalls[1], 5, 0x08));
	Check("unlock: the second from the first's answer", ioCalls[1].In.EDX == 0x11 && ioCalls[1].In.EDI == 0x22
		&& ioCalls[1].In.ESI == 0x33 && ioCalls[1].In.Flags == 1);
	// A failed call: the next category; both failing: false.
	Check("unlock: failed, then the disk", Unlock(6, {{0, 0, 0, 0, 0}, {1, 0, 0, 0, 0}}) && ioCalls.size() == 2);
	Check("unlock: both failed", !Unlock(6, {{0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}}) && ioCalls.size() == 2);
	Check("unlock: both carry", !Unlock(6, {{1, 0, 0, 0, 1}, {1, 0, 0, 0, 1}}) && ioCalls.size() == 2);
	// Only the carry bit counts.
	Check("unlock: other flags", Unlock(6, {{1, 0, 0, 0, 0xFFFFFFFEu}}) && ioCalls.size() == 1);
	Platform::DeviceIoControlHandler = nullptr;
}

// --- Virtual memory ----------------------------------------------------------

std::string memoryLog;
char pages[16];
bool regionWasClear = false;
void const * queried = nullptr;
unsigned queriedSize = 0;
std::size_t queryAnswer = 0x1C;
int protectAnswers[2] = {1, 1};
int protects = 0;
unsigned oldSeen[2] = {};

std::size_t Query(void const * address, Platform::MemoryRegion * region, unsigned size)
{
	memoryLog += 'q';
	queried = address;
	queriedSize = size;
	regionWasClear = region->BaseAddress == nullptr && region->AllocationBase == nullptr && region->AllocationProtect == 0
		&& region->RegionSize == 0 && region->State == 0 && region->Protect == 0 && region->Type == 0;
	region->BaseAddress = pages;
	region->RegionSize = 0x1000;
	return queryAnswer;
}

int Protect(void * address, std::size_t size, unsigned protect, unsigned * oldProtect)
{
	memoryLog += protect == 8 ? 'w' : protect == 0x10 ? 'x' : '?';
	if (address != pages || size != 0x1000) {
		memoryLog += '!';
	}
	oldSeen[protects & 1] = *oldProtect;
	*oldProtect = protect == 8 ? 0x20 : 8;
	return protectAnswers[protects++ & 1];
}

void const * written = nullptr;
unsigned writtenValue = 99;

void Write(void const * address, unsigned value)
{
	memoryLog += 's';
	written = address;
	writtenValue = value;
}

void * flushedProcess = nullptr;
void const * flushedBase = &pages;
std::size_t flushedSize = 99;

int Flush(void * process, void const * base, std::size_t size)
{
	memoryLog += 'f';
	flushedProcess = process;
	flushedBase = base;
	flushedSize = size;
	return 1;
}

void Patch(std::size_t answer, int first, int second)
{
	memoryLog.clear();
	queryAnswer = answer;
	protectAnswers[0] = first;
	protectAnswers[1] = second;
	protects = 0;
	oldSeen[0] = oldSeen[1] = 77;
	Math::Clear_Sin_Code();
}

void TestClearSin()
{
	Platform::VirtualQueryHandler = nullptr;
	Platform::VirtualProtectHandler = &Protect;
	Platform::WriteCodeWordHandler = &Write;
	Platform::FlushInstructionCacheHandler = &Flush;
	Patch(0x1C, 1, 1);
#ifdef _WIN32
	// Windows' own VirtualQuery finds Math::sin's pages: the rest goes on
	// through the handlers (nothing is written); each protect gets the real
	// region, not this fixture's pages, so Protect marks both with '!'.
	Check("sin: the real query, the rest goes on", memoryLog == "w!sx!f"
		&& written == reinterpret_cast<void const *>(&Math::sin));
#else
	Check("sin: no query, nothing", memoryLog.empty());
#endif

	Platform::VirtualQueryHandler = &Query;
	Patch(0, 1, 1);
	Check("sin: nothing found, nothing more", memoryLog == "q");

	Patch(0x1C, 1, 1);
	Check("sin: the order", memoryLog == "qwsxf");
	Check("sin: Math::sin asked for, 0x1C bytes, the description clear", queried
		== reinterpret_cast<void const *>(&Math::sin) && queriedSize == 0x1C && regionWasClear);
	Check("sin: the old protection 0 first, then the first change's", oldSeen[0] == 0 && oldSeen[1] == 0x20);
	Check("sin: 0 stored at Math::sin", written == reinterpret_cast<void const *>(&Math::sin) && writtenValue == 0);
	Check("sin: the whole cache of this process", flushedProcess == reinterpret_cast<void *>(static_cast<std::intptr_t>(-1))
		&& flushedBase == nullptr && flushedSize == 0);

	Patch(0x1C, 0, 1);
	Check("sin: not made writable, nothing more", memoryLog == "qw");
	Patch(0x1C, 1, 0);
	Check("sin: not made executable, flushed all the same", memoryLog == "qwsxf");

	Platform::VirtualQueryHandler = nullptr;
	Platform::VirtualProtectHandler = nullptr;
	Platform::WriteCodeWordHandler = nullptr;
	Platform::FlushInstructionCacheHandler = nullptr;
}

// --- The mouse ---------------------------------------------------------------

std::string mouseLog;

struct Mouse : WWMouseClass
{
	void ReleaseMouse() override { mouseLog += 'r'; }
	void CaptureMouse() override { mouseLog += 'c'; }
};

char gameWindow = 0;

int Redraw(void * window, void const * rect, void * region, unsigned flags)
{
	mouseLog += window == &gameWindow && rect == nullptr && region == nullptr && flags == 0x587 ? 'd' : '?';
	return 1;
}

void TestMouse()
{
	WWMouseClass * const saved = WWMouseClass::Instance;
	Platform::RedrawWindowHandler = &Redraw;
	WWMouseClass::Instance = nullptr;
	Game::ReleaseOrCaptureMouse(&gameWindow, 1);
	Game::ReleaseOrCaptureMouse(&gameWindow, 0);
	Check("mouse: none, nothing", mouseLog.empty());
	Mouse mouse;
	WWMouseClass::Instance = &mouse;
	Game::ReleaseOrCaptureMouse(&gameWindow, 0);
	Check("mouse: 0 captures", mouseLog == "c");
	mouseLog.clear();
	Game::ReleaseOrCaptureMouse(&gameWindow, 1);
	Check("mouse: 1 releases and redraws", mouseLog == "rd");
	mouseLog.clear();
	Game::ReleaseOrCaptureMouse(&gameWindow, 0x8000);
	Check("mouse: any other releases and redraws", mouseLog == "rd");
	WWMouseClass::Instance = saved;
	Platform::RedrawWindowHandler = nullptr;
}

// --- The processor scale ------------------------------------------------------

unsigned family = 6;
unsigned long long frequency = 0;
bool hasCounter = true;

unsigned AllFlags(unsigned mask)
{
	return mask;
}

void Cpuid(unsigned leaf, Platform::CpuidRegisters * out)
{
	*out = Platform::CpuidRegisters{};
	if (leaf == 0) {
		out->eax = 1;
		out->ebx = 0x756E6547; // "GenuineIntel"
		out->edx = 0x49656E69;
		out->ecx = 0x6C65746E;
	} else if (leaf == 1) {
		out->eax = family << 8;
	}
}

unsigned long long Stamp()
{
	return 0;
}

bool Frequency(unsigned long long * value)
{
	*value = hasCounter ? frequency : 0;
	return hasCounter;
}

int Scaled(unsigned processorFamily, unsigned long long counter, int value)
{
	family = processorFamily;
	frequency = counter;
	hasCounter = true;
	return Game::ProcessorScaled(value);
}

void TestProcessorScale()
{
	Platform::ProcessorShim const saved = Platform::Processor;
	auto * const savedFrequency = Platform::PerformanceFrequency;
	Platform::Processor = Platform::ProcessorShim{&AllFlags, &Cpuid, &Stamp};
	Platform::PerformanceFrequency = &Frequency;

	// The ACPI timer's 3,579,545 Hz: 3 MHz (chopped).
	CheckIs("scale: family 5", Scaled(5, 3579545, 1000), 66666);       // 200000 / 3
	CheckIs("scale: family 6, times 0.8", Scaled(6, 3579545, 1000), 53333); // 800 * 200 / 3
	CheckIs("scale: family 15", Scaled(15, 3579545, 7), 333);          // 7 * 0.8 chops to 5; 1000 / 3
	CheckIs("scale: family 4", Scaled(4, 3579545, 7), 466);            // 1400 / 3
	CheckIs("scale: negative, toward zero", Scaled(5, 3579545, -1000), -66666);
	// The high half joined in: 3 * 2^32 + 5,000,000 Hz is 12,889 MHz.
	CheckIs("scale: the high half", Scaled(5, 3ULL * 4294967296ULL + 5000000ULL, 1000), 15);
	// 1,000,000 Hz times 1e-06 chops to just under 1: 0 MHz, and the
	// division by zero gives _ftol's 0 (no fault: a float division).
	CheckIs("scale: 1 MHz chops to 0", Scaled(5, 1000000, 1000), 0);
	CheckIs("scale: 2 MHz", Scaled(5, 2000001, 1000), 100000);
	// No counter: 0 for any value, 0 / 0 included.
	hasCounter = false;
	CheckIs("scale: no counter", Game::ProcessorScaled(1000), 0);
	CheckIs("scale: no counter, 0", Game::ProcessorScaled(0), 0);
	// A counter answering 0 ticks: the same.
	CheckIs("scale: a counter of 0", Scaled(5, 0, 1000), 0);

	Platform::Processor = saved;
	Platform::PerformanceFrequency = savedFrequency;
	family = 6;
}

} // namespace

int main()
{
	TestUnlock();
	TestClearSin();
	TestMouse();
	TestProcessorScale();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
