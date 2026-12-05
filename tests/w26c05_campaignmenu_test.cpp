// The campaign menu's procedure (wave 26, w26c05): Game::Campaign_Menu_Proc,
// converted in wave 24a (tests/w24a_campaignmenu_test.cpp runs it message by
// message), checked against the disassembly of 0x52EC00 and pinned here.
// VERIFIES 0x52EC00 (Game::Campaign_Menu_Proc)
//
// The recording stand-ins of the wave 24a test (copied): the dialog's corner
// is (100, 50) on the screen, controls are 0x10000 + their id, LB_GETCURSEL
// answers 2, TBM_GETPOS 1, the audio clock 4000. Expected values by hand
// from the disassembly.
#include "campaign/campaignclass.h"
#include "game/globals.h"
#include "game/init.h"
#include "house/houseclass.h"
#include "platform/dialogcontrol.h"
#include "platform/mouse.h"
#include "platform/postmessage.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "text/stringtable.h"
#include "ui/dialogshims.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>

namespace {

int failures = 0;

using V = std::vector<std::string>;
V Log;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		for (std::string const & line : Log) {
			std::printf("  log: %s\n", line.c_str());
		}
		++failures;
	}
}

char DialogObject = 0;
void * const Dialog = &DialogObject;
char OtherWindow = 0;

// The controls the dialog has.
std::set<int> Present;
// What ChildWindowFromPointEx answers.
void * PointControl = nullptr;
// What GetWindowLongA(DWL_USER) answers.
Game::CampaignChoice * Choice = nullptr;

void * Item(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
}

int Id_Of(void const * control)
{
	return static_cast<int>(reinterpret_cast<std::uintptr_t>(control)) - 0x10000;
}

std::string Hex(unsigned long long value)
{
	char text[32];
	std::snprintf(text, sizeof(text), "%llX", value);
	return text;
}

// A window as the log names it: D the dialog, 0 none, else the control id.
std::string Name(void const * window)
{
	if (window == Dialog) {
		return "D";
	}
	if (window == nullptr) {
		return "0";
	}
	return Hex(static_cast<unsigned>(Id_Of(window)));
}

std::string Narrow(WideChar const * text)
{
	std::string out;
	for (; text != nullptr && *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

// A message as the log has it: the window, the message, wParam and lParam
// (a text for 0x4B2 and 0x4CD, a window for 0x4D7 and 0x4A9).
std::string Entry(char const * kind, void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	std::string text = std::string(kind) + " " + Name(window) + " " + Hex(message) + " ";
	if (message == 0x4A9) {
		text += Name(reinterpret_cast<void *>(wParam));
	} else {
		text += Hex(wParam);
	}
	text += " ";
	if (message == 0x4B2 || message == 0x4CD) {
		text += Narrow(reinterpret_cast<WideChar const *>(lParam));
	} else if (message == 0x4D7) {
		text += Name(reinterpret_cast<void *>(lParam));
	} else {
		text += Hex(static_cast<unsigned long long>(lParam));
	}
	return text;
}

bool Same(V const & want)
{
	return Log == want;
}

// The string table's labels the menu reads, sorted without case.
WideChar Allied[] = u"Allied";
WideChar Soviet[] = u"Soviet";
WideChar Easy[] = u"Easy";
WideChar Hard[] = u"Hard";
WideChar Normal[] = u"Normal";

void Load_Labels()
{
	static CSFLabel labels[5] = {};
	char const * const names[5] = {"STT:AlliedCampaignIcon", "STT:SovietCampaignIcon", "TXT_EASY", "TXT_HARD",
		"TXT_NORMAL"};
	for (int i = 0; i < 5; ++i) {
		std::strcpy(labels[i].Name, names[i]);
		labels[i].NumValues = 1;
		labels[i].FirstValueIndex = i;
	}
	static WideChar * values[5] = {Allied, Soviet, Easy, Hard, Normal};
	static char * extras[5] = {};
	StringTable::Labels = labels;
	StringTable::LabelCount = 5;
	StringTable::Values = values;
	StringTable::ExtraValues = extras;
	StringTable::IsLoaded = true;
}

void Unload_Labels()
{
	StringTable::Labels = nullptr;
	StringTable::LabelCount = 0;
	StringTable::Values = nullptr;
	StringTable::ExtraValues = nullptr;
	StringTable::IsLoaded = false;
}

void Install()
{
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		return dialog == Dialog && Present.count(id) != 0 ? Item(id) : nullptr;
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam,
									  std::intptr_t lParam) -> std::intptr_t {
		Log.push_back(Entry("send", window, message, wParam, lParam));
		if (message == 0x188) { // LB_GETCURSEL
			return 2;
		}
		if (message == 0x400) { // TBM_GETPOS
			return 1;
		}
		return 0;
	};
	Platform::PostMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam) {
		Log.push_back(Entry("post", window, message, wParam, lParam));
		return 1;
	};
	Platform::ShowWindowHandler = [](void * window, int command) {
		Log.push_back("show " + Name(window) + " " + std::to_string(command));
		return 1;
	};
	Platform::EnableWindowHandler = [](void * window, int enable) {
		Log.push_back("enable " + Name(window) + " " + std::to_string(enable));
		return 0;
	};
	Platform::WindowLongHandler = [](void * window, int index) -> std::intptr_t {
		return window == Dialog && index == 8 ? reinterpret_cast<std::intptr_t>(Choice) : 0;
	};
	Platform::WindowRectHandler = [](void * window, LTRBStruct * rect) {
		if (window != Dialog) {
			return 0;
		}
		*rect = LTRBStruct{100, 50, 740, 530};
		return 1;
	};
	Platform::ChildWindowFromPointHandler = [](void * parent, Point2D point, unsigned flags) {
		Log.push_back("child " + Name(parent) + " " + std::to_string(point.X) + " " + std::to_string(point.Y) + " "
			+ std::to_string(flags));
		return PointControl;
	};
	Platform::DialogControlIdHandler = [](void * window) { return window == nullptr ? 0 : Id_Of(window); };
	Game::AudioGetTimeCallback = []() -> unsigned long long { return 4000; };
}

std::intptr_t Run(unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	Log.clear();
	return Game::Campaign_Menu_Proc(Dialog, message, wParam, lParam);
}

std::intptr_t Point(int x, int y)
{
	return static_cast<std::intptr_t>(static_cast<std::uint32_t>(y) << 16 | static_cast<std::uint32_t>(x));
}

void TestSlider()
{
	// The slider's thumb at 2 (the high word): its label TXT_HARD; another
	// window's scroll: nothing.
	Check("slider: 0", Run(0x114, 2u << 16 | 5u, reinterpret_cast<std::intptr_t>(Item(0x50F))) == 0);
	Check("slider: the label", Same({"send 670 4B2 0 Hard"}));
	Run(0x114, 1u << 16, reinterpret_cast<std::intptr_t>(Item(0x455)));
	Check("slider, another window: nothing", Log.empty());
}

void TestCommand()
{
	Game::CampaignChoice choice;
	Choice = &choice;
	Campaign::Difficulty = 0;
	// OK with a notification other than 0: nothing.
	Run(0x111, 1u << 16 | 0x40Eu);
	Check("ok, notification 1: nothing", Log.empty() && choice.Selection == -1 && !choice.Done);
	// OK: the list's selection, done, then the difficulty.
	Check("ok: 0", Run(0x111, 0x40E) == 0);
	Check("ok: the calls", Same({"send 455 188 0 0", "send 50F 400 0 0"}));
	Check("ok: chosen, the difficulty", choice.Selection == 2 && choice.Done && Campaign::Difficulty == 1);
	// No choice to write: the difficulty still read.
	Choice = nullptr;
	Campaign::Difficulty = 0;
	Run(0x111, 0x40E);
	Check("ok, no choice: the difficulty", Same({"send 50F 400 0 0"}) && Campaign::Difficulty == 1);
	// Back, whatever the notification: none chosen, done.
	choice = Game::CampaignChoice{};
	choice.Selection = 4;
	Choice = &choice;
	Run(0x111, 3u << 16 | 0x686u);
	Check("back: none, done", Log.empty() && choice.Selection == -1 && choice.Done);
	Choice = nullptr;
}

void TestHoverAndRelease()
{
	Game::CampaignMenuPressed = nullptr;
	Game::CampaignMenuHover = 0x6EA;
	Game::CampaignMenuSoundIndex = 11;
	Game::CampaignMenuSoundTime = 0;
	// Over the label from the allied button: put out, the sound forgotten,
	// its clock 4000 + 500, nothing hovered.
	PointControl = Item(0x670);
	Run(0x84, 0, Point(160, 70));
	Check("hover label: put out", Same({"child D 60 20 1", "send 6EA 4D5 0 0", "send 6EA 4D4 0 0"})
		&& Game::CampaignMenuHover == 0 && Game::CampaignMenuSoundIndex == -1
		&& Game::CampaignMenuSoundTime == 4500);
	// 0x4D8 with wParam 0: the hovered (none: id 0) put out; with 1:
	// nothing.
	Run(0x4D8, 0, 0);
	Check("4D8: put out", Same({"send 0 4D4 0 0"}));
	Run(0x4D8, 1, 0);
	Check("4D8, wParam 1: nothing", Log.empty());

	// Up over the pressed allied button (no sound asked for): all1 (the
	// second campaign), done, not saved, put out, the difficulty read; the
	// dialog's capture released, nothing pressed.
	Game::CampaignChoice choice;
	Choice = &choice;
	ScenarioClass::WasGameSaved = true;
	Campaign::Difficulty = 0;
	Game::CampaignMenuHover = 0x6EA;
	Game::CampaignMenuSoundIndex = -1;
	Game::CampaignMenuPressed = Item(0x6EA);
	Platform::Mouse_CaptureWindow = Dialog;
	int const releases = Platform::Mouse_CaptureReleases;
	PointControl = Item(0x6EA);
	Check("release allied: 0", Run(0x202, 0, Point(150, 60)) == 0);
	Check("release allied: all1", choice.Selection == 1 && choice.Done && !ScenarioClass::WasGameSaved
		&& Campaign::Difficulty == 1);
	Check("release allied: the calls", Same({"child D 50 10 1", "send 6EA 4D5 0 0", "send 6EA 4D4 0 0",
		"send 50F 400 0 0"}));
	Check("release allied: released", Platform::Mouse_CaptureWindow == nullptr
		&& Platform::Mouse_CaptureReleases == releases + 1 && Game::CampaignMenuPressed == nullptr);
	// Up over another button with nothing hovered: the hover moves there.
	Game::CampaignMenuHover = 0;
	Game::CampaignMenuPressed = Item(0x6EA);
	PointControl = Item(0x6EC);
	Run(0x202, 0, Point(150, 60));
	Check("release soviet, not pressed: hovered", Same({"child D 50 10 1", "send 6EC 4D5 0 0", "send 6EC 4D3 0 0"})
		&& Game::CampaignMenuHover == 0x6EC && Game::CampaignMenuPressed == nullptr);
	Choice = nullptr;
	PointControl = nullptr;
}

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass;
	RulesClass::Instance->GUIMainButtonSound = 5;
	// The campaigns, in order: tut1, all1, sov1.
	new CampaignClass("TUT1");
	new CampaignClass("ALL1");
	new CampaignClass("SOV1");
	Present = {0x455, 0x40E, 0x50F, 0x670, 0x686, 0x7A7, 0x7A8, 0x6EA, 0x6EB, 0x6EC};
	Load_Labels();
	Install();

	TestSlider();
	TestCommand();
	TestHoverAndRelease();

	Unload_Labels();
	Game::AudioGetTimeCallback = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w26c05_campaignmenu: all passed\n");
	return 0;
}
