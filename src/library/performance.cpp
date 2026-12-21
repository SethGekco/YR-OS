// Library Performance (YR OS's own plugin, from Udo's Revenge); performance.h.

#include "library/performance.h"

#include "game/globals.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "library/performancegpu.h"
#include "platform/sleep.h"
#include "session/sessionclass.h"
#include "ui/gadgetclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"

#include <chrono>
#include <cstring>

#if defined(__i386__) || defined(__x86_64__)
#include <immintrin.h>
#define OPENYR_PERFORMANCE_X86 1
#endif

namespace Library {
namespace Performance {

long long (*ClockHandler)() = nullptr;

namespace {

// Ticks a second for speeds 1 to 21 (0: no wait).
int const Rates[21] = {4, 6, 8, 10, 12, 15, 20, 24, 30, 40, 45, 60, 75, 90, 120, 150, 200, 300, 450, 600, 0};

// The original's speed setting (0 fastest to 6 slowest) nearest to each
// speed, for the original's code.
int const Original[21] = {6, 6, 6, 6, 5, 4, 3, 3, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0};

// The speed each original setting is.
int const FromOriginal[7] = {21, 12, 9, 7, 6, 5, 4};

constexpr int DefaultLevel = 9;
constexpr int DefaultRenderFPS = 120;
constexpr int DefaultBusyRenderFPS = 60;
constexpr int BusyObjects = 1500;

int level = DefaultLevel;
int renderFPS = DefaultRenderFPS;
int busyRenderFPS = DefaultBusyRenderFPS;

long long Now()
{
	if (ClockHandler != nullptr) {
		return ClockHandler();
	}
	return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

int Clamp(int value, int low, int high)
{
	return value < low ? low : value > high ? high : value;
}

// A rate's next slot: `hz` slots a second from `next` on, the remainder
// of the division carried so that no time is lost.
struct Schedule
{
	long long Next = 0;
	int LastRate = 0;
	int Remainder = 0;

	void Advance(long long now, int hz)
	{
		if (hz <= 0) {
			*this = Schedule{};
			return;
		}
		// A new rate, a slot 0.1 s behind or 1 s ahead: start again here.
		if (hz != LastRate || now - Next > 100000000LL || Next - now > 1000000000LL) {
			Next = now;
			Remainder = 0;
		}
		LastRate = hz;
		Next += 1000000000LL / hz;
		Remainder += static_cast<int>(1000000000LL % hz);
		if (Remainder >= hz) {
			++Next;
			Remainder -= hz;
		}
	}
};

Schedule ticks;

// The draws: paced only when the ticks come faster than the cap.
struct DrawClock
{
	Schedule Deadline;
	int LastFrame = -1;

	bool Due(long long now, int frame, int simulationHz, int limit, bool force)
	{
		if (limit <= 0 || (simulationHz > 0 && simulationHz <= limit)) {
			*this = DrawClock{};
			return true;
		}
		if (frame != LastFrame + 1 || limit != Deadline.LastRate) {
			Deadline = Schedule{};
		}
		LastFrame = frame;
		if (!force && now < Deadline.Next) {
			return false;
		}
		// No backlog of draws after a slow tick.
		if (force || now - Deadline.Next >= 1000000000LL / limit) {
			Deadline = Schedule{};
		}
		if (Deadline.LastRate == 0) {
			Deadline.Next = now;
		}
		Deadline.Advance(now, limit);
		return true;
	}
};

DrawClock draws;
int lastX = -1;
int lastY = -1;

using FillRows = void (*)(char *, int, int, int, unsigned short);

void Plain_Fill(char * row, int width, int height, int pitch, unsigned short color)
{
	for (int y = 0; y < height; ++y, row += pitch) {
		for (int x = 0; x < width; ++x) {
			std::memcpy(row + 2 * x, &color, 2);
		}
	}
}

#if defined(OPENYR_PERFORMANCE_X86)
__attribute__((target("sse2"))) void SSE2_Fill(char * row, int width, int height, int pitch, unsigned short color)
{
	__m128i const value = _mm_set1_epi16(static_cast<short>(color));
	for (int y = 0; y < height; ++y, row += pitch) {
		int x = 0;
		for (; x <= width - 8; x += 8) {
			_mm_storeu_si128(reinterpret_cast<__m128i *>(row + x * 2), value);
		}
		for (; x < width; ++x) {
			std::memcpy(row + x * 2, &color, 2);
		}
	}
}

__attribute__((target("avx2"))) void AVX2_Fill(char * row, int width, int height, int pitch, unsigned short color)
{
	__m256i const value = _mm256_set1_epi16(static_cast<short>(color));
	for (int y = 0; y < height; ++y, row += pitch) {
		int x = 0;
		for (; x <= width - 16; x += 16) {
			_mm256_storeu_si256(reinterpret_cast<__m256i *>(row + x * 2), value);
		}
		for (; x < width; ++x) {
			std::memcpy(row + x * 2, &color, 2);
		}
	}
}
#endif

FillRows Choose_Fill()
{
#if defined(OPENYR_PERFORMANCE_X86)
	__builtin_cpu_init();
	if (__builtin_cpu_supports("avx2")) {
		return AVX2_Fill;
	}
	if (__builtin_cpu_supports("sse2")) {
		return SSE2_Fill;
	}
#endif
	return Plain_Fill;
}

FillRows Fill_Rows()
{
	static FillRows const chosen = Choose_Fill();
	return chosen;
}

} // namespace

void Reset()
{
	level = DefaultLevel;
	renderFPS = DefaultRenderFPS;
	busyRenderFPS = DefaultBusyRenderFPS;
	ticks = Schedule{};
	draws = DrawClock{};
	lastX = -1;
	lastY = -1;
	// The renderer and the helper threads (performancegpu.cpp).
	Gpu_Shutdown();
	Reset_Units(); // performanceunits.cpp
}

bool Chosen()
{
	return Active(Id::Performance);
}

bool Local()
{
	int const mode = SessionClass::Instance.GameMode;
	return Chosen() && (mode == static_cast<int>(GameMode::Campaign) || mode == static_cast<int>(GameMode::Skirmish));
}

bool Slider()
{
	return Chosen() && (!Game::IsActive || Local());
}

int Level()
{
	return level;
}

int Select(int wanted)
{
	level = Clamp(wanted, 1, 21);
	return Original[level - 1];
}

int From_Original(int speed)
{
	return FromOriginal[Clamp(speed, 0, 6)];
}

int Rate()
{
	return Rates[level - 1];
}

int Draw_Limit(int objects)
{
	// The cap counts only when the ticks are faster than 120 a second.
	if (objects < BusyObjects || busyRenderFPS == 0 || (Rate() != 0 && Rate() <= 120)) {
		return renderFPS;
	}
	return renderFPS < busyRenderFPS ? renderFPS : busyRenderFPS; // 0 (no cap) wins, as Udo's std::min
}

void Load_Settings(INIClass & ini, int speed)
{
	if (!Chosen()) {
		return;
	}
	Select(ini.ReadInteger("Performance", "SpeedLevel", From_Original(speed)));
	int const render = ini.ReadInteger("Performance", "RenderFPS", DefaultRenderFPS);
	renderFPS = render == 0 ? 0 : Clamp(render, 30, 1000);
	int const busy = ini.ReadInteger("Performance", "BusyRenderFPS", DefaultBusyRenderFPS);
	busyRenderFPS = busy == 0 ? 0 : Clamp(busy, 30, 1000);
	Read_Unit_Limit(ini); // performanceunits.cpp
}

void Save_Settings(INIClass & ini)
{
	if (!Chosen()) {
		return;
	}
	ini.WriteInteger("Performance", "SpeedLevel", level, false);
	ini.WriteInteger("Performance", "RenderFPS", renderFPS, false);
	ini.WriteInteger("Performance", "BusyRenderFPS", busyRenderFPS, false);
}

int Anim_Column(int speed)
{
	return Local() ? 2 : speed;
}

void Start_Frame()
{
	ticks.Advance(Now(), Local() ? Rate() : 0);
}

bool Draw_Due(int frame, int objects, bool force)
{
	if (!Local()) {
		return true;
	}
	return draws.Due(Now(), frame, Rate(), Draw_Limit(objects), force);
}

bool Interface_Due(bool draw)
{
	if (draw || !Local()) {
		return true;
	}
	InputManagerClass * const input = InputManagerClass::Instance;
	WWMouseClass * const mouse = WWMouseClass::Instance;
	return (input != nullptr && input->Check() != 0)
		|| (mouse != nullptr && (mouse->GetX() != lastX || mouse->GetY() != lastY))
		|| GadgetClass::StuckOn != nullptr || GadgetClass::Focused != nullptr
		|| InputManagerClass::IsKeyPressed(1) || InputManagerClass::IsKeyPressed(2);
}

void Interface_Done(int x, int y)
{
	lastX = x;
	lastY = y;
}

bool Pending()
{
	return ticks.Next != 0 && Now() < ticks.Next;
}

void Finish_Frame()
{
	if (ticks.Next == 0) {
		return;
	}
	for (;;) {
		long long const left = ticks.Next - Now();
		if (left <= 0) {
			break;
		}
		// Sleep while more than 1.5 ms are left, then give the time slice
		// away until the slot.
		if (left > 1500000LL) {
			Platform::Sleep_For(static_cast<unsigned>((left - 500000LL) / 1000000LL));
		} else {
			Platform::Sleep_For(0);
		}
	}
}

bool Fill16(char * row, int width, int height, int pitch, unsigned color)
{
	if (!Chosen() || color > 0xFFFF || width < 32 || row == nullptr) {
		return false;
	}
	Fill_Rows()(row, width, height, pitch, static_cast<unsigned short>(color));
	return true;
}

char const * Fill_Kind()
{
	FillRows const chosen = Fill_Rows();
#if defined(OPENYR_PERFORMANCE_X86)
	if (chosen == AVX2_Fill) {
		return "AVX2";
	}
	if (chosen == SSE2_Fill) {
		return "SSE2";
	}
#endif
	(void)chosen;
	return "portable";
}

char16_t const * Level_Label(int position)
{
	static char16_t const * const labels[21] = {u"1", u"2", u"3", u"4", u"5", u"6", u"7", u"8", u"9", u"10", u"11",
		u"12", u"13", u"14", u"15", u"16", u"17", u"18", u"19", u"20", u"21 MAX"};
	return labels[Clamp(position, 0, 20)];
}

} // namespace Performance
} // namespace Library
