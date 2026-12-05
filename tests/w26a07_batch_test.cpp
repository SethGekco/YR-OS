// Wave 26, batch w26a07 (lower range): the small functions of the batch.
// Expected values by hand from the pseudocode and the disassembly; the
// atan step from the float the executable holds at 0x85E088 (93.124794,
// the tan table's entry 1017), read from the image.
// VERIFIES 0x4CB360
// VERIFIES 0x4E23C0
// VERIFIES 0x4E2480
// VERIFIES 0x4E8270
// VERIFIES 0x4F4D30
// VERIFIES 0x4F4DA0
// VERIFIES 0x4F4DC0
// VERIFIES 0x4F4DF0
// VERIFIES 0x4F4E40
// VERIFIES 0x4F4EB0
// VERIFIES 0x517360
// VERIFIES 0x5173F0
// VERIFIES 0x517560
// VERIFIES 0x5175E0
// VERIFIES 0x522C30
// VERIFIES 0x522C60
// VERIFIES 0x52D5B0
// VERIFIES 0x52F610
// VERIFIES 0x5318C0
#include "fakes.h"

#include "color/hsvequal.h"
#include "event/eventclass.h"
#include "file/ccfileclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/game.h"
#include "wol/options.h"
#include "game/init.h"
#include "game/mainloop.h"
#include "game/versionclass.h"
#include "graphics/pixelpack.h"
#include "infantry/infantryclass.h"
#include "movie/vqaclass.h"
#include "platform/crashprobe.h"
#include "platform/time.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "runtime/hashstring.h"
#include "runtime/math.h"
#include "runtime/structures.h"
#include "runtime/tickclock.h"
#include "scenario/scenarioclass.h"
#include "ui/gamecontrolsdialog.h"

#include <cstdio>
#include <cstring>
#include <utility>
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

void TestPixels()
{
	unsigned char rgb[6] = {0xFF, 0x07, 0x88, 0x0F, 0xF1, 0x10};
	Pixels::Mask_Rgb24(rgb, 2);
	Check("mask 24", rgb[0] == 0xF8 && rgb[1] == 0 && rgb[2] == 0x88 && rgb[3] == 0x08 && rgb[4] == 0xF0 && rgb[5] == 0x10);
	unsigned char rgbx[8] = {0xFF, 0xFF, 0xFF, 0xFF, 0x07, 0x0F, 0x17, 0x07};
	Pixels::Mask_Rgb32(rgbx, 2);
	Check("mask 32", rgbx[0] == 0xF8 && rgbx[2] == 0xF8 && rgbx[3] == 0xFF && rgbx[4] == 0 && rgbx[5] == 8 && rgbx[6] == 0x10
		&& rgbx[7] == 0x07);
	Pixels::Mask_Rgb32(rgbx, 0);
	Check("mask 32 none", rgbx[7] == 0x07);
	// Two pixels (1 x 2 x 1): (0xFF, 0x80, 0x1F) -> 0x7C00 | 0x200 | 3 =
	// 0x7E03; (0x08, 0x10, 0xFF) -> 0x400 | 0x40 | 0x1F = 0x45F.
	unsigned char packed[6] = {0xFF, 0x80, 0x1F, 0x08, 0x10, 0xFF};
	Pixels::Pack_Rgb24_To_555(packed, 1, 2, 1);
	Check("555", packed[0] == 0x03 && packed[1] == 0x7E && packed[2] == 0x5F && packed[3] == 0x04);
	// (0, 0xFF, 0, 0xFF) -> 0x8000 | 0x7C00 | 0x1F = 0xFC1F; (1, 0, 0xFF, 0)
	// -> 0x3E0; with `opaque` the first has no 0x8000.
	unsigned char argb[8] = {0, 0xFF, 0, 0xFF, 1, 0, 0xFF, 0};
	Pixels::Pack_Rgb32_To_1555(argb, 2, 1, 1, 0);
	Check("1555", argb[0] == 0x1F && argb[1] == 0xFC && argb[2] == 0xE0 && argb[3] == 0x03);
	unsigned char argb2[4] = {0, 0xFF, 0, 0xFF};
	Pixels::Pack_Rgb32_To_1555(argb2, 1, 1, 1, 1);
	Check("1555 opaque", argb2[0] == 0x1F && argb2[1] == 0x7C);
	unsigned char xrgb[8] = {9, 1, 2, 3, 9, 4, 5, 6};
	Pixels::Pack_Rgb32_To_Rgb24(xrgb, 1, 1, 2);
	Check("24 from 32", xrgb[0] == 1 && xrgb[1] == 2 && xrgb[2] == 3 && xrgb[3] == 4 && xrgb[4] == 5 && xrgb[5] == 6);
}

void TestColors()
{
	// Ratio 0x180: its low byte 0x80. Green: (99 - 200) * 128 / 256 is
	// -50.5, toward zero -50.
	ColorStruct color{10, 200, 100};
	Blend_Color(color, 0x180, ColorStruct{20, 99, 100});
	Check("blend", color.R == 15 && color.G == 150 && color.B == 100);
	Check("distance", Color_Distance_Squared(ColorStruct{10, 200, 100}, ColorStruct{13, 196, 100}) == 25);
	Check("same", Same_Color(ColorStruct{1, 2, 3}, ColorStruct{1, 2, 3}) && !Same_Color(ColorStruct{1, 2, 3}, ColorStruct{1, 2, 4}));
	if constexpr (Fixes::Enabled) {
		// The default build hangs in HSV_Is_Equal (0x5175D0).
		Check("hsv different", HSV_Is_Different(HSVColor{1, 2, 3}, HSVColor{1, 2, 4})
			&& !HSV_Is_Different(HSVColor{1, 2, 3}, HSVColor{1, 2, 3}));
	}
}

void TestSmall()
{
	HashString const a("ABC");
	HashString const b("ABD");
	Check("hash !=", (a != b) && !(a != a));

	Check("idle", InfantryClass::Is_Idle_Sequence(Sequence::Idle1) && InfantryClass::Is_Idle_Sequence(Sequence::Cheer)
		&& InfantryClass::Is_Idle_Sequence(Sequence::Hover) && !InfantryClass::Is_Idle_Sequence(Sequence::Ready));
	Check("death", InfantryClass::Is_Death_Sequence(Sequence::Die5) && InfantryClass::Is_Death_Sequence(Sequence::WetDie2)
		&& InfantryClass::Is_Death_Sequence(Sequence::AirDeathFinish) && !InfantryClass::Is_Death_Sequence(Sequence::Idle1));

	// The base ahead of the clock: one less than the (negative) difference.
	unsigned const now = Platform_TimeGetTime();
	unsigned const savedBase = TickClock::Base;
	TickClock::Base = now + 1000u;
	int const early = TickClock::Milliseconds();
	Check("ms before the base", early <= -1001 && early > -2000);
	TickClock::Base = now - 50u;
	Check("ms after the base", TickClock::Milliseconds() >= 50);
	TickClock::Base = savedBase;

	delete new VersionClass; // the deleting destructor

	VQAClass::Options[0] = 0xFF;
	VQAClass::Options[1] = 0xFF;
	VQAClass::Options[2] = 0xFF;
	Game::Reset_Movie_Options();
	unsigned char expected[3] = {0, 0, 0};
	VQAClass::ClearOptions();
	VQAClass::SetOption(0);
	std::memcpy(expected, VQAClass::Options, 3);
	VQAClass::Options[0] = 0xFF;
	Game::Reset_Movie_Options();
	Check("movie options", std::memcmp(expected, VQAClass::Options, 3) == 0 && (VQAClass::Options[0] & 1) != 0);
}

int answerValue = 0;
int ended = -100;

std::intptr_t WindowLong(void * window, int index)
{
	(void)window;
	return index == 8 ? reinterpret_cast<std::intptr_t>(&answerValue) : 0;
}

int EndDialog(void * dialog, std::intptr_t result)
{
	(void)dialog;
	ended = static_cast<int>(result);
	return 1;
}

void TestDialogs()
{
	Platform::WindowLongHandler = WindowLong;
	int dialog = 0;
	bool const wasActive = Game::IsActive;
	int const savedSpecial = Game::SpecialDialog;
	Game::IsActive = true;
	GameControlsDialog::On_Command(&dialog, 0x52C, nullptr, 0);
	Check("keyboard", answerValue == 1 && Game::SpecialDialog == 4);
	answerValue = 0;
	GameControlsDialog::On_Command(&dialog, 0x52D, nullptr, 1);
	Check("sound, other notification", answerValue == 0 && Game::SpecialDialog == 4);
	GameControlsDialog::On_Command(&dialog, 0x52D, nullptr, 0);
	Check("sound", answerValue == 1 && Game::SpecialDialog == 6);
	answerValue = 0;
	Game::IsActive = false;
	GameControlsDialog::On_Command(&dialog, 0x52C, nullptr, 0);
	Check("keyboard outside a game", answerValue == 0);
	GameControlsDialog::On_Command(&dialog, 0x686, nullptr, 5);
	Check("back", answerValue == 1);
	Game::IsActive = wasActive;
	Game::SpecialDialog = savedSpecial;
	Platform::WindowLongHandler = nullptr;

	Platform::EndModalDialogHandler = EndDialog;
	Check("three: other message", Game::Three_Button_Proc(&dialog, 0x110, 2, 0) == 0 && ended == -100);
	Game::Three_Button_Proc(&dialog, 0x111, 0x53B, 0);
	Check("three: 0x53B", ended == 2);
	Game::Three_Button_Proc(&dialog, 0x111, 0x53A, 0);
	Check("three: 0x53A", ended == 1);
	Game::Three_Button_Proc(&dialog, 0x111, 2, 0);
	Check("three: cancel", ended == 0);
	ended = -100;
	Game::Three_Button_Proc(&dialog, 0x111, 0x1000002, 0);
	Check("three: whole wParam", ended == -100);
	Platform::EndModalDialogHandler = nullptr;
}

struct SinkFile : CCFileClass
{
	int WriteBytes(void const * buffer, int count) override
	{
		Writes.push_back({buffer, count});
		return count;
	}
	std::vector<std::pair<void const *, int>> Writes;
};

void TestRecordingValues()
{
	ScenarioClass & scenario = *new ScenarioClass;
	ScenarioClass::Instance = &scenario;
	std::strcpy(scenario.FileName, "REC.MAP");
	SinkFile file;
	bool const answer = Game::Save_Recording_Values(file);
	Check("save: true and seven writes", answer && file.Writes.size() == 7);
	if (file.Writes.size() == 7) {
		Check("save: order", file.Writes[0] == std::make_pair<void const *, int>(&Unsorted::TechLevel, 4)
			&& file.Writes[1] == std::make_pair<void const *, int>(&Unsorted::Seed, 4)
			&& file.Writes[2] == std::make_pair<void const *, int>(&scenario.TechLevel, 4)
			&& file.Writes[3] == std::make_pair<void const *, int>(scenario.FileName, 0x104)
			&& file.Writes[4] == std::make_pair<void const *, int>(&Game::Unknown_A8EC90, 4)
			&& file.Writes[5] == std::make_pair<void const *, int>(&EventClass::SpecialFlags, 4)
			&& file.Writes[6] == std::make_pair<void const *, int>(&GameOptionsClass::Instance, 0xB8));
	}
	ScenarioClass::Instance = nullptr;
}

void TestAtanTable()
{
	Check("atan step before", Math::Atan_Step() == 0.024413354694843292f);
	Math::Build_Atan_Table();
	// 93.12479400634766 / 4096, exact.
	Check("atan step after", Math::Atan_Step() == 0.022735545411705971f);
	Check("atan zero", Math::atanf(0.0f) == 0.0f);
	Check("atan beyond", Math::atanf(1.0e6f) == 1.5707963705062866f);
}

} // namespace

int main()
{
	TestPixels();
	TestColors();
	TestSmall();
	TestDialogs();
	TestRecordingValues();
	TestAtanTable(); // last: it rewrites the atan table and step
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
