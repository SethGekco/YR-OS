// The campaign menu's procedure (wave 24a, foundation): Game::
// Campaign_Menu_Proc (0x52EC00, not in the ledger: not pinned by address), run
// message by message over recording stand-ins of the dialog calls: its
// start (0x497), the hover through WM_NCHITTEST (the hit-test), the press
// and release of the campaign buttons (the mouse captured and released),
// WM_COMMAND, the difficulty slider's WM_HSCROLL and 0x4D8. Expected values
// by hand from the disassembly: the dialog's corner is (100, 50) on the
// screen, so a point (x, y) is looked up at (x - 100, y - 50); controls are
// 0x10000 + their id (none for id 0 or the tooltip 0x695); LB_GETCURSEL
// answers 2, TBM_GETPOS 1.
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

void TestStart()
{
	// The sounds asked for by name (none known: -1 each); the list hidden
	// (CampaignMenuShowsList is never set), OK hidden and disabled; the two
	// labels; the slider posted its setup; each button reset and put out;
	// the allied and soviet buttons posted 0x4D7 with the dialog.
	// StandardWndProc's 0x4A9 to the dialog itself comes first.
	Game::CampaignMenuSovietSound = 7;
	Game::CampaignMenuAlliedSound = 7;
	Game::CampaignMenuBootCampSound = 7;
	Campaign::Difficulty = 2;
	Check("start: 0", Run(0x497) == 0);
	Check("start: no sounds", Game::CampaignMenuSovietSound == -1 && Game::CampaignMenuAlliedSound == -1
		&& Game::CampaignMenuBootCampSound == -1);
	Check("start: the calls", Same({
		"send D 4A9 D 1",
		"show 455 0", "show 40E 0", "enable 40E 0",
		"send 7A7 4B2 0 Allied", "send 7A8 4B2 0 Soviet",
		"post 50F 4AC 0 0", "post 50F 406 1 20000", "post 50F 405 1 2",
		"send 6EA 4D5 0 0", "send 6EA 4D4 0 0", "send 6EC 4D5 0 0", "send 6EC 4D4 0 0",
		"send 6EB 4D5 0 0", "send 6EB 4D4 0 0",
		"post 6EA 4D7 0 D", "post 6EC 4D7 0 D"}));

	// With the list shown: each campaign's description, the first
	// selected; OK left alone.
	Game::CampaignMenuShowsList = true;
	Check("start, list: 0", Run(0x497) == 0);
	Check("start, list: the campaigns", Log.size() == 18 && Log[1] == "send 455 4CD 0 Training"
		&& Log[2] == "send 455 4CD 0 Allies" && Log[3] == "send 455 4CD 0 Soviets" && Log[4] == "send 455 186 0 0"
		&& Log[5] == "send 7A7 4B2 0 Allied");
	// Without the list (and without the labels and the slider): nothing
	// for them; the buttons as before.
	Present = {0x40E, 0x6EA, 0x6EB, 0x6EC};
	Check("start, no list: 0", Run(0x497) == 0);
	Check("start, no list: the buttons only", Same({
		"send D 4A9 D 1",
		"send 6EA 4D5 0 0", "send 6EA 4D4 0 0", "send 6EC 4D5 0 0", "send 6EC 4D4 0 0",
		"send 6EB 4D5 0 0", "send 6EB 4D4 0 0",
		"post 6EA 4D7 0 D", "post 6EC 4D7 0 D"}));
	Game::CampaignMenuShowsList = false;
	// Hidden, the list is asked to hide even when there is none.
	Present = {};
	Run(0x497);
	Check("start, nothing: the list and OK still hidden", Log.size() == 10 && Log[1] == "show 0 0"
		&& Log[2] == "show 0 0" && Log[3] == "enable 0 0" && Log[4] == "send 0 4D5 0 0");
	Present = {0x455, 0x40E, 0x50F, 0x670, 0x686, 0x7A7, 0x7A8, 0x6EA, 0x6EB, 0x6EC};
}

void TestHover()
{
	Game::CampaignMenuPressed = nullptr;
	Game::CampaignMenuHover = 0;
	Game::CampaignMenuAlliedSound = 11;
	Game::CampaignMenuSovietSound = 12;
	Game::CampaignMenuBootCampSound = 13;
	Game::CampaignMenuSoundIndex = -1;
	Game::CampaignMenuSoundTime = 0;

	// Onto the allied button from nothing: the old hover (none: id 0) put
	// out, the clock half a second on, the button lit, its sound asked for.
	PointControl = Item(0x6EA);
	Check("hover allied: 0", Run(0x84, 0, Point(300, 200)) == 0);
	Check("hover allied: the calls", Same({"child D 200 150 1", "send 0 4D5 0 0", "send 0 4D4 0 0",
		"send 6EA 4D3 0 0"}));
	Check("hover allied: hovered, the sound", Game::CampaignMenuHover == 0x6EA && Game::CampaignMenuSoundIndex == 11
		&& Game::CampaignMenuSoundTime == 4500);
	// Again: nothing changes (the clock not read).
	Game::AudioGetTimeCallback = []() -> unsigned long long { return 9000; };
	Run(0x84, 0, Point(301, 200));
	Check("hover allied again: nothing", Same({"child D 201 150 1"}) && Game::CampaignMenuHover == 0x6EA
		&& Game::CampaignMenuSoundIndex == 11 && Game::CampaignMenuSoundTime == 4500);
	// Onto the boot camp button.
	PointControl = Item(0x6EB);
	Run(0x84, 0, Point(100, 50));
	Check("hover boot camp: the calls", Same({"child D 0 0 1", "send 6EA 4D5 0 0", "send 6EA 4D4 0 0",
		"send 6EB 4D3 0 0"}));
	Check("hover boot camp: hovered, the sound", Game::CampaignMenuHover == 0x6EB
		&& Game::CampaignMenuSoundIndex == 13 && Game::CampaignMenuSoundTime == 9500);
	// Again: lit again (quirk), the sound not asked for again.
	Game::CampaignMenuSoundIndex = 99;
	Run(0x84, 0, Point(100, 50));
	Check("hover boot camp again: lit again", Same({"child D 0 0 1", "send 6EB 4D3 0 0"})
		&& Game::CampaignMenuSoundIndex == 99 && Game::CampaignMenuHover == 0x6EB);
	// Over nothing: put out, but still hovered (quirk).
	PointControl = nullptr;
	Run(0x84, 0, Point(50, 20));
	Check("hover nothing: put out", Same({"child D -50 -30 1", "send 6EB 4D5 0 0", "send 6EB 4D4 0 0"})
		&& Game::CampaignMenuHover == 0x6EB && Game::CampaignMenuSoundIndex == 99);
	// Over the label: put out, nothing hovered, the sound forgotten.
	PointControl = Item(0x670);
	Run(0x84, 0, Point(150, 60));
	Check("hover label: put out, forgotten", Same({"child D 50 10 1", "send 6EB 4D5 0 0", "send 6EB 4D4 0 0"})
		&& Game::CampaignMenuHover == 0 && Game::CampaignMenuSoundIndex == -1);
	// Over nothing with nothing hovered: nothing sent.
	PointControl = nullptr;
	Run(0x84, 0, Point(150, 60));
	Check("hover nothing, none hovered: nothing", Same({"child D 50 10 1"}));
	// The soviet button.
	PointControl = Item(0x6EC);
	Run(0x84, 0, Point(150, 60));
	Check("hover soviet", Same({"child D 50 10 1", "send 0 4D5 0 0", "send 0 4D4 0 0", "send 6EC 4D3 0 0"})
		&& Game::CampaignMenuHover == 0x6EC && Game::CampaignMenuSoundIndex == 12);
	// While a button is pressed: no hit-test at all.
	Game::CampaignMenuPressed = Item(0x6EA);
	PointControl = Item(0x6EA);
	Run(0x84, 0, Point(150, 60));
	Check("hover while pressed: nothing", Log.empty() && Game::CampaignMenuHover == 0x6EC);
	Game::CampaignMenuPressed = nullptr;
}

void TestPress()
{
	// Down on a button: pressed, the mouse captured by the dialog (the
	// click sound, Rules' GUIMainButtonSound, plays nothing here).
	Platform::Mouse_CaptureWindow = nullptr;
	int const takes = Platform::Mouse_CaptureTakes;
	PointControl = Item(0x6EB);
	Check("press: 0", Run(0x201, 1, Point(150, 60)) == 0);
	Check("press: the hit-test", Same({"child D 50 10 1"}));
	Check("press: pressed, captured", Game::CampaignMenuPressed == Item(0x6EB)
		&& Platform::Mouse_CaptureWindow == Dialog && Platform::Mouse_CaptureTakes == takes + 1);
	// Down elsewhere: nothing.
	Game::CampaignMenuPressed = nullptr;
	Platform::Mouse_CaptureWindow = nullptr;
	PointControl = Item(0x670);
	Run(0x201, 1, Point(150, 60));
	Check("press label: nothing", Game::CampaignMenuPressed == nullptr && Platform::Mouse_CaptureWindow == nullptr
		&& Platform::Mouse_CaptureTakes == takes + 1);
	PointControl = nullptr;
	Run(0x201, 1, Point(150, 60));
	Check("press nothing: nothing", Game::CampaignMenuPressed == nullptr && Platform::Mouse_CaptureTakes == takes + 1);
}

void TestRelease()
{
	// Up over the pressed soviet button: sov1 chosen (the third campaign),
	// done; the game no longer saved, the hover put out, the difficulty
	// read, the sound asked for played and forgotten; the capture
	// released, nothing pressed.
	Game::CampaignChoice choice;
	Choice = &choice;
	ScenarioClass::WasGameSaved = true;
	Campaign::Difficulty = 0;
	Game::CampaignMenuHover = 0x6EC;
	Game::CampaignMenuSoundIndex = 12;
	Game::CampaignMenuPressed = Item(0x6EC);
	Platform::Mouse_CaptureWindow = Dialog;
	int const releases = Platform::Mouse_CaptureReleases;
	PointControl = Item(0x6EC);
	Check("release soviet: 0", Run(0x202, 0, Point(150, 60)) == 0);
	Check("release soviet: chosen", choice.Selection == 2 && choice.Done);
	Check("release soviet: the calls", Same({"child D 50 10 1", "send 6EC 4D5 0 0", "send 6EC 4D4 0 0",
		"send 50F 400 0 0"}));
	Check("release soviet: not saved, the difficulty, the sound", !ScenarioClass::WasGameSaved
		&& Campaign::Difficulty == 1 && Game::CampaignMenuSoundIndex == -1);
	Check("release soviet: released", Platform::Mouse_CaptureWindow == nullptr
		&& Platform::Mouse_CaptureReleases == releases + 1 && Game::CampaignMenuPressed == nullptr);

	// The allied and boot camp buttons choose all1 and tut1.
	choice = Game::CampaignChoice{};
	Game::CampaignMenuPressed = Item(0x6EA);
	PointControl = Item(0x6EA);
	Run(0x202, 0, Point(150, 60));
	Check("release allied: all1", choice.Selection == 1 && choice.Done);
	choice = Game::CampaignChoice{};
	Game::CampaignMenuPressed = Item(0x6EB);
	PointControl = Item(0x6EB);
	Run(0x202, 0, Point(150, 60));
	Check("release boot camp: tut1", choice.Selection == 0 && choice.Done);

	// Pressed on the allied button, up over the boot camp one: the hover
	// moves there; nothing chosen; the dialog's capture released.
	choice = Game::CampaignChoice{};
	ScenarioClass::WasGameSaved = true;
	Game::CampaignMenuHover = 0x6EA;
	Game::CampaignMenuPressed = Item(0x6EA);
	Platform::Mouse_CaptureWindow = Dialog;
	PointControl = Item(0x6EB);
	Run(0x202, 0, Point(150, 60));
	Check("release elsewhere: the hover moves", Same({"child D 50 10 1", "send 6EA 4D5 0 0", "send 6EA 4D4 0 0",
		"send 6EB 4D5 0 0", "send 6EB 4D3 0 0"}) && Game::CampaignMenuHover == 0x6EB);
	Check("release elsewhere: nothing chosen", choice.Selection == -1 && !choice.Done && ScenarioClass::WasGameSaved);
	Check("release elsewhere: released", Platform::Mouse_CaptureWindow == nullptr
		&& Game::CampaignMenuPressed == nullptr);

	// Up over nothing: the hover put out and forgotten. Another window
	// has the mouse: it keeps it.
	Game::CampaignMenuPressed = Item(0x6EB);
	Platform::Mouse_CaptureWindow = &OtherWindow;
	int const before = Platform::Mouse_CaptureReleases;
	PointControl = nullptr;
	Run(0x202, 0, Point(150, 60));
	Check("release nothing: put out", Same({"child D 50 10 1", "send 6EB 4D5 0 0", "send 6EB 4D4 0 0"})
		&& Game::CampaignMenuHover == 0);
	Check("release nothing: the other window keeps the mouse", Platform::Mouse_CaptureWindow == &OtherWindow
		&& Platform::Mouse_CaptureReleases == before && Game::CampaignMenuPressed == nullptr);
	// Up over the label with nothing hovered: nothing sent.
	PointControl = Item(0x670);
	Run(0x202, 0, Point(150, 60));
	Check("release label: nothing", Same({"child D 50 10 1"}));
	Platform::Mouse_CaptureWindow = nullptr;

	// The pressed control is not a campaign button but the menu is done
	// already: the done steps run again (WasGameSaved, the hover, the
	// difficulty); no sound to play.
	choice = Game::CampaignChoice{5, true};
	ScenarioClass::WasGameSaved = true;
	Game::CampaignMenuHover = 0x6EB;
	Game::CampaignMenuPressed = Item(0x670);
	PointControl = Item(0x670);
	Run(0x202, 0, Point(150, 60));
	Check("release done: the done steps", choice.Selection == 5 && !ScenarioClass::WasGameSaved
		&& Same({"child D 50 10 1", "send 6EB 4D5 0 0", "send 6EB 4D4 0 0", "send 50F 400 0 0"}));
	// No answer pointer: nothing but the release.
	Choice = nullptr;
	Game::CampaignMenuPressed = Item(0x6EA);
	PointControl = Item(0x6EA);
	Run(0x202, 0, Point(150, 60));
	Check("release, no answer: nothing", Same({"child D 50 10 1"}) && Game::CampaignMenuPressed == nullptr);
}

void TestCommand()
{
	Game::CampaignChoice choice{3, false};
	Choice = &choice;
	// Back, whatever the notification: -1, done.
	Check("back: 0", Run(0x111, 0x50686) == 0);
	Check("back: -1, done", choice.Selection == -1 && choice.Done && Log.empty());
	// OK with a notification other than BN_CLICKED: nothing.
	choice = Game::CampaignChoice{3, false};
	Run(0x111, 0x1040E);
	Check("ok, notification 1: nothing", choice.Selection == 3 && !choice.Done && Log.empty());
	// OK: the list's selection, done, the difficulty read.
	Campaign::Difficulty = 0;
	Run(0x111, 0x40E);
	Check("ok: the selection", choice.Selection == 2 && choice.Done && Campaign::Difficulty == 1
		&& Same({"send 455 188 0 0", "send 50F 400 0 0"}));
	// Without the list: not done, the difficulty still read.
	choice = Game::CampaignChoice{3, false};
	Present.erase(0x455);
	Campaign::Difficulty = 0;
	Run(0x111, 0x40E);
	Check("ok, no list: the difficulty only", choice.Selection == 3 && !choice.Done && Campaign::Difficulty == 1
		&& Same({"send 50F 400 0 0"}));
	Present.insert(0x455);
	// No answer pointer: the difficulty still read.
	Choice = nullptr;
	Run(0x111, 0x40E);
	Check("ok, no answer: the difficulty", Same({"send 50F 400 0 0"}));
	Run(0x111, 0x686);
	Check("back, no answer: nothing", Log.empty());
	// Any other control: nothing.
	Choice = &choice;
	choice = Game::CampaignChoice{3, false};
	Run(0x111, 0x6EA);
	Check("other command: nothing", choice.Selection == 3 && !choice.Done && Log.empty());
	Choice = nullptr;
}

void TestSlider()
{
	// The thumb at 2 (SB_THUMBTRACK): TXT_HARD on the label.
	Check("slider: 0", Run(0x114, 0x20005, reinterpret_cast<std::intptr_t>(Item(0x50F))) == 0);
	Check("slider: hard", Same({"send 670 4B2 0 Hard"}));
	Run(0x114, 0x10004, reinterpret_cast<std::intptr_t>(Item(0x50F)));
	Check("slider: normal", Same({"send 670 4B2 0 Normal"}));
	// SB_LINEDOWN: the high word 0, TXT_EASY (quirk).
	Run(0x114, 0x1, reinterpret_cast<std::intptr_t>(Item(0x50F)));
	Check("slider, a key: easy", Same({"send 670 4B2 0 Easy"}));
	// From another control: nothing.
	Run(0x114, 0x20005, reinterpret_cast<std::intptr_t>(Item(0x670)));
	Check("other scroll: nothing", Log.empty());
}

void TestOthers()
{
	// 0x4D8 with wParam 0: the hovered button put out (0x4D4 only).
	Game::CampaignMenuHover = 0x6EA;
	Check("4D8: 0", Run(0x4D8) == 0);
	Check("4D8: put out", Same({"send 6EA 4D4 0 0"}));
	Run(0x4D8, 1);
	Check("4D8, wParam 1: nothing", Log.empty());
	// StandardWndProc's answer goes back: WM_ERASEBKGND 1.
	Check("erase: StandardWndProc's 1", Run(0x14) == 1 && Log.empty());
	// Anything else: 0, nothing.
	Check("mouse move: 0", Run(0x200, 0, Point(150, 60)) == 0 && Log.empty());
}

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass;
	RulesClass::Instance->GUIMainButtonSound = 5;
	// The campaigns, in order: tut1, all1, sov1.
	auto * const training = new CampaignClass("TUT1");
	auto * const allies = new CampaignClass("ALL1");
	auto * const soviets = new CampaignClass("SOV1");
	std::memcpy(training->Description, u"Training", sizeof(u"Training"));
	std::memcpy(allies->Description, u"Allies", sizeof(u"Allies"));
	std::memcpy(soviets->Description, u"Soviets", sizeof(u"Soviets"));
	Present = {0x455, 0x40E, 0x50F, 0x670, 0x686, 0x7A7, 0x7A8, 0x6EA, 0x6EB, 0x6EC};
	Load_Labels();
	Install();

	TestStart();
	TestHover();
	TestPress();
	TestRelease();
	TestCommand();
	TestSlider();
	TestOthers();

	Unload_Labels();
	Game::AudioGetTimeCallback = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w24a_campaignmenu: all passed\n");
	return 0;
}
