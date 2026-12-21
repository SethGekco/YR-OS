// Library Performance (YR OS's own plugin, from Udo's Revenge): the 21
// speeds and their rates, the settings in RA2MD.INI, the animation
// column, the draw cap with a fake clock, the tick slot, the 16-bit fill
// against a plain loop, and nothing of it unchosen or in a network game.
// The hooks: GameOptionsClass's settings and GetAnimSpeed, and
// XSurface::FillRectEx (the same pixels with the plugin as without). The
// main loop's (Game::MainLoop: the frame timer, the draws, Frame_Wait)
// and the speed sliders' (GameControlsDialog, the skirmish dialog) are
// checked by reading the code, not run.
#include "event/eventclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "library/performance.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"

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

// VERIFIES 0x5FB2E0 (LIBRARY Performance hook)
// VERIFIES 0x5FA620 (LIBRARY Performance hook)
// VERIFIES 0x7BB050 (LIBRARY Performance hook)
void TestHooks()
{
	GameOptionsClass & options = GameOptionsClass::Instance;
	int const savedSpeed = options.GameSpeed;
	bool const savedActive = Game::IsActive;
	Game::IsActive = false;

	// GetAnimSpeed: the 30-a-second column (2) in a local game.
	options.GameSpeed = 6;
	Library::Clear();
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Skirmish);
	Check("anim: unchosen, the game's column", options.GetAnimSpeed(4) == 3 && options.GetAnimSpeed(8) == 9);
	Library::Select(Library::Id::Performance);
	Check("anim: chosen, a skirmish: the 30-a-second column", options.GetAnimSpeed(4) == 5 && options.GetAnimSpeed(8) == 21);
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::LAN);
	Check("anim: chosen, LAN: the game's column", options.GetAnimSpeed(4) == 3);
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Skirmish);

	// The settings through the game's own load and save.
	CCINIClass & ini = CCINIClass::INI_RA2MD;
	ini.Clear(nullptr, nullptr);
	ini.WriteInteger("Options", "GameSpeed", 3, 0);
	ini.WriteInteger("Performance", "SpeedLevel", 15, 0);
	ini.WriteInteger("Performance", "RenderFPS", 200, 0);
	options.Load_Settings();
	Check("load: the original's speed", options.GameSpeed == 3);
	Check("load: the plugin's speed", P::Level() == 15 && P::Draw_Limit(0) == 200);
	{
		CCINIClass out;
		options.Save_Settings_To(out);
		Check("save: beside the original's", out.ReadInteger("Options", "GameSpeed", -1) == 3
			&& out.ReadInteger("Performance", "SpeedLevel", 0) == 15 && out.ReadInteger("Performance", "RenderFPS", 0) == 200);
	}
	Library::Clear();
	{
		CCINIClass out;
		options.Save_Settings_To(out);
		Check("save: unchosen, none", out.ReadInteger("Performance", "SpeedLevel", -1) == -1);
	}
	ini.Clear(nullptr, nullptr);

	// FillRectEx: the same pixels either way (wide rows, an odd start).
	std::vector<unsigned short> plain(70 * 5, 0x1111);
	std::vector<unsigned short> fast(70 * 5, 0x1111);
	{
		BSurface surface(70, 5, 2, plain.data());
		Check("fill: unchosen", surface.FillRectEx(RectangleStruct{0, 0, 70, 5}, RectangleStruct{3, 1, 60, 3}, 0xBEEF));
	}
	Library::Select(Library::Id::Performance);
	{
		BSurface surface(70, 5, 2, fast.data());
		Check("fill: chosen", surface.FillRectEx(RectangleStruct{0, 0, 70, 5}, RectangleStruct{3, 1, 60, 3}, 0xBEEF)
			&& surface.LockLevel == 0);
	}
	Check("fill: the same pixels", plain == fast && fast[70 + 3] == 0xBEEF && fast[70 + 2] == 0x1111
		&& fast[3 * 70 + 62] == 0xBEEF && fast[3 * 70 + 63] == 0x1111 && fast[4 * 70 + 3] == 0x1111);

	Library::Clear();
	options.GameSpeed = savedSpeed;
	Game::IsActive = savedActive;
}

// UnitLimit= (performanceunits.cpp): the three limits raised in a
// skirmish or campaign, the original's in a network game, without the
// plugin and with UnitLimit=0.
void TestUnits()
{
	Library::Clear();
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Skirmish);
	Check("units unchosen: the original's", P::Selectable_Limit() == 500 && P::Mega_Mission_Limit() == 256);
	Library::Select(Library::Id::Performance);
	INIClass ini;
	P::Load_Settings(ini, 3);
	Check("units: 4,096 by default", P::Unit_Limit() == 4096 && P::Selectable_Limit() == 4096
		&& P::Mega_Mission_Limit() == 4096);
	ini.WriteInteger("Performance", "UnitLimit", 100, false);
	P::Load_Settings(ini, 3);
	Check("units: at least 500", P::Unit_Limit() == 500 && P::Selectable_Limit() == 500 && P::Mega_Mission_Limit() == 500);
	ini.WriteInteger("Performance", "UnitLimit", 20000, false);
	P::Load_Settings(ini, 3);
	Check("units: at most 8,192", P::Unit_Limit() == 8192 && P::Selectable_Limit() == 8192
		&& P::Mega_Mission_Limit() == 8192);
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::LAN);
	Check("units, a network game: the original's", P::Selectable_Limit() == 500 && P::Mega_Mission_Limit() == 256);
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Campaign);
	Check("units, a campaign: raised", P::Selectable_Limit() == 8192);
	ini.WriteInteger("Performance", "UnitLimit", 0, false);
	P::Load_Settings(ini, 3);
	Check("units: 0 is the original's", P::Unit_Limit() == 0 && P::Selectable_Limit() == 500
		&& P::Mega_Mission_Limit() == 256);
	ini.WriteInteger("Performance", "UnitLimit", 1000, false);
	P::Load_Settings(ini, 3);

	// The objects on screen: 1,000 kept, then none; 500 in a network game.
	static TacticalClass tactical{};
	alignas(16) static unsigned char dummy[64] = {};
	ObjectClass * const object = reinterpret_cast<ObjectClass *>(dummy);
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Skirmish);
	tactical.SelectableCount = 0;
	int kept = 0;
	for (int i = 0; i < 1200; ++i) {
		kept += tactical.AddSelectable(object, 0, 0) ? 1 : 0;
	}
	Check("selectable: 1,000 on screen", kept == 1000 && tactical.SelectableCount == 1000);
	// Its death clears every entry in use, past the 500th too.
	tactical.PointerExpired(reinterpret_cast<AbstractClass *>(dummy), true);
	bool cleared = true;
	for (int i = 0; i < 1000; ++i) {
		cleared = cleared && TacticalClass::TacticalSelectables[i].Object == nullptr;
	}
	Check("selectable: a death clears all 1,000", cleared);
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::LAN);
	tactical.SelectableCount = 0;
	kept = 0;
	for (int i = 0; i < 600; ++i) {
		kept += tactical.AddSelectable(object, 0, 0) ? 1 : 0;
	}
	Check("selectable, a network game: 500", kept == 500 && tactical.SelectableCount == 500);
	tactical.SelectableCount = 0;

	// Orders: OutList hands its events to DoList when full (the executed
	// bit cleared), none dropped; in a network game, or while a recording
	// plays back, the 128 and no more.
	auto empty = [] {
		EventClass::OutList.Count = EventClass::OutList.Head = EventClass::OutList.Tail = 0;
		EventClass::DoList.Count = EventClass::DoList.Head = EventClass::DoList.Tail = 0;
	};
	EventClass order(0, EventType::MegaMission);
	std::memset(order.DataBuffer, 0, sizeof(order.DataBuffer));
	reinterpret_cast<unsigned char *>(&order)[1] |= 1; // marked executed
	auto send = [&order](int count) {
		int queued = 0;
		for (int i = 0; i < count; ++i) {
			queued += EventClass::OutList.Add(order) ? 1 : 0;
		}
		return queued;
	};
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Skirmish);
	empty();
	Check("orders: 300 queued", send(300) == 300);
	Check("orders: 256 handed to DoList, 44 left", EventClass::DoList.Count == 256 && EventClass::OutList.Count == 44
		&& (EventClass::DoList[0].DataBuffer[0] == order.DataBuffer[0])
		&& (reinterpret_cast<unsigned char const *>(&EventClass::DoList[0])[1] & 1) == 0);
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::LAN);
	empty();
	Check("orders, a network game: 128", send(300) == 128 && EventClass::DoList.Count == 0);
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Skirmish);
	Unsorted::RecordingFlag = 2;
	empty();
	Check("orders, a recording played back: 128", send(300) == 128 && EventClass::DoList.Count == 0);
	Unsorted::RecordingFlag = 0;
	Library::Clear();
	empty();
	Check("orders unchosen: 128", send(300) == 128 && EventClass::DoList.Count == 0);
	empty();
	SessionClass::Instance.GameMode = 0;
}

} // namespace

int main()
{
	TestSpeeds();
	TestSettings();
	TestDraws();
	TestFill();
	TestHooks();
	TestUnits();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
