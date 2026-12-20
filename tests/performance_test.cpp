// Library Performance (YR OS's own plugin, from Udo's Revenge): the 21
// speeds and their rates, the settings in RA2MD.INI, the animation
// column, the draw cap with a fake clock, the tick slot, the 16-bit fill
// against a plain loop, and nothing of it unchosen or in a network game.
#include "game/globals.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "library/performance.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <cstring>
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

long long now = 0;
long long Clock()
{
	return now;
}

namespace P = Library::Performance;

void TestSpeeds()
{
	Library::Clear();
	Check("unchosen: not local", !P::Local() && !P::Slider());
	Library::Select(Library::Id::Performance);
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Skirmish);
	Check("skirmish: local", P::Local());
	Check("default: speed 9, 30 a second", P::Level() == 9 && P::Rate() == 30);
	Check("speed 1: 4 a second, the original's slowest", P::Select(1) == 6 && P::Rate() == 4);
	Check("speed 12: 60 a second, the original's 1", P::Select(12) == 1 && P::Rate() == 60);
	Check("speed 20: 600 a second", P::Select(20) == 1 && P::Rate() == 600);
	Check("speed 21: no wait, the original's fastest", P::Select(21) == 0 && P::Rate() == 0);
	Check("clamped", P::Select(40) == 0 && P::Level() == 21 && P::Select(-3) == 6 && P::Level() == 1);
	int const originals[7] = {21, 12, 9, 7, 6, 5, 4};
	bool same = true;
	for (int speed = 0; speed <= 6; ++speed) {
		same = same && P::From_Original(speed) == originals[speed];
	}
	Check("the original's seven speeds", same);
	Check("labels", std::u16string(P::Level_Label(0)) == u"1" && std::u16string(P::Level_Label(20)) == u"21 MAX");

	Check("animations: the 30-a-second column locally", P::Anim_Column(5) == 2);
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::LAN);
	Check("LAN: not local, the game's column", !P::Local() && P::Anim_Column(5) == 5);
	Check("LAN in a game: no 21-speed slider", (Game::IsActive = true, !P::Slider()));
	Game::IsActive = false;
	Check("menus: the 21-speed slider", P::Slider());
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Campaign);
	Check("campaign: local", P::Local());
}

void TestSettings()
{
	Library::Clear();
	Library::Select(Library::Id::Performance);
	INIClass ini;
	P::Load_Settings(ini, 3);
	Check("settings: from the original's speed 3", P::Level() == 7);
	ini.WriteInteger("Performance", "SpeedLevel", 15, false);
	ini.WriteInteger("Performance", "RenderFPS", 5000, false);
	ini.WriteInteger("Performance", "BusyRenderFPS", 0, false);
	P::Load_Settings(ini, 3);
	Check("settings: read and clamped", P::Level() == 15 && P::Draw_Limit(0) == 1000 && P::Draw_Limit(2000) == 1000);
	INIClass out;
	P::Save_Settings(out);
	Check("settings: written", out.ReadInteger("Performance", "SpeedLevel", 0) == 15
		&& out.ReadInteger("Performance", "RenderFPS", 0) == 1000 && out.ReadInteger("Performance", "BusyRenderFPS", -1) == 0);
	Library::Clear();
	INIClass none;
	P::Save_Settings(none);
	Check("unchosen: nothing written", none.ReadInteger("Performance", "SpeedLevel", -1) == -1);
	Check("unchosen: back to the defaults", P::Level() == 9);
}

void TestDraws()
{
	Library::Clear();
	Library::Select(Library::Id::Performance);
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Skirmish);
	P::ClockHandler = Clock;
	now = 1000000000LL;
	P::Select(9); // 30 a second: under the cap, every tick drawn
	bool all = true;
	for (int frame = 0; frame < 10; ++frame, now += 33333333LL) {
		all = all && P::Draw_Due(frame, 100, false);
	}
	Check("30 a second: every tick drawn", all);
	Check("the busy cap only above 120 a second", P::Draw_Limit(5000) == 120);
	P::Select(20); // 600 a second, a draw cap of 120: one tick in five
	int drawn = 0;
	for (int frame = 0; frame < 600; ++frame, now += 1666667LL) {
		drawn += P::Draw_Due(frame, 100, false) ? 1 : 0;
	}
	Check("600 a second: about 120 draws", drawn >= 118 && drawn <= 122);
	Check("busy: 60", P::Draw_Limit(1500) == 60 && P::Draw_Limit(1499) == 120);
	Check("a key draws at once", P::Draw_Due(600, 100, true));
	Check("drawn: the interface too", P::Interface_Due(true));
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::LAN);
	Check("LAN: always drawn", P::Draw_Due(601, 100, false) && P::Interface_Due(false));
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Skirmish);

	// The tick's slot: 30 a second is 33.3 ms.
	P::Select(9);
	P::Start_Frame();
	Check("slot: time left after starting", P::Pending());
	now += 34000000LL;
	Check("slot: none after 34 ms", !P::Pending());
	P::Finish_Frame(); // nothing left: back at once
	P::Select(21);
	P::Start_Frame();
	Check("speed 21: never a wait", !P::Pending());
	P::ClockHandler = nullptr;
}

void TestFill()
{
	Library::Clear();
	std::vector<unsigned short> pixels(64 * 4 + 3, 0x1111);
	char * const row = reinterpret_cast<char *>(pixels.data()) + 2; // not 4-byte aligned
	Check("unchosen: not filled", !P::Fill16(row, 40, 3, 64 * 2, 0xABCD) && pixels[1] == 0x1111);
	Library::Select(Library::Id::Performance);
	Check("narrow: left to the game", !P::Fill16(row, 31, 3, 64 * 2, 0xABCD));
	Check("above 16 bits: left to the game", !P::Fill16(row, 40, 3, 64 * 2, 0x1ABCD));
	Check("filled", P::Fill16(row, 41, 3, 64 * 2, 0xABCD));
	bool right = true;
	for (int y = 0; y < 4; ++y) {
		for (int x = 0; x < 64; ++x) {
			unsigned short const want = y < 3 && x < 41 ? 0xABCD : 0x1111;
			right = right && pixels[1 + y * 64 + x] == want;
		}
	}
	Check("fill: the rectangle exactly, padding untouched", right && pixels[0] == 0x1111);
	char const * const kind = P::Fill_Kind();
	Check("fill: a known kind", std::strcmp(kind, "AVX2") == 0 || std::strcmp(kind, "SSE2") == 0
		|| std::strcmp(kind, "portable") == 0);
	std::printf("fill: %s\n", kind);
	Library::Clear();
}

} // namespace

int main()
{
	TestSpeeds();
	TestSettings();
	TestDraws();
	TestFill();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
