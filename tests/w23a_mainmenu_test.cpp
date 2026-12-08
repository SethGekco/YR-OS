// VERIFIES 0x531CC0
// VERIFIES 0x531F60
//
// Wave 23a (foundation): the main menu (Game::Main_Menu) and its dialog
// procedure (0x531F60, not in the ledger) through the platform handlers:
// the template found, one dialog made, its value (index 8) kept, the
// messages sent to its controls and the window moves recorded. The game
// window is set so that the message pump runs; each pump asks the peek
// handler, which feeds the keys of a case into the input manager once the
// menu has focused its dialog (FocusOnWindow and EndDialog flush the
// queue) and presses the case's button once the queue is empty. The
// dialog frame is set up as in tests/w17s_dialogframe_test.cpp (empty, no
// shapes; the hidden surface logs its clears; the client area is refused,
// which ends each UpdatePrimarySurface). Voices are off, so the cheats'
// sound plays nothing. Expected values by hand from the disassembly.
#include "cddrive/cddrivemanagerclass.h"
#include "drawing/drawing.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/init.h"
#include "graphics/surface.h"
#include "platform/datetime.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/randomstraw.h"
#include "scenario/scenarioclass.h"
#include "shell/msengine.h"
#include "ui/inputmanagerclass.h"
#include "ui/ownerdraw.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"

#include <cstdint>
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

// A hidden surface that logs its clears.
struct Target : BSurface
{
	Target(int width, int height)
		: BSurface(width, height)
	{
	}

	bool Fill(unsigned) override
	{
		++Fills;
		return true;
	}

	bool CopyFromWhole(Surface *, bool, bool) override { return true; }

	int Fills = 0;
};

char Template = 0;
char Dialog = 0;
char GameWindow = 0;
bool HaveTemplate = true;
std::intptr_t Value = 0;
int Made = 0;
int Destroyed = 0;
int TemplateId = 0;
bool Armed = false;
bool Pressed = false;
std::vector<unsigned short> Keys;
unsigned Button = 0;
unsigned short Milliseconds = 0;
std::vector<void *> Focus;

struct Move
{
	void * Window;
	int X, Y, Width, Height;
	unsigned Flags;
};
std::vector<Move> Moves;

struct Sent
{
	void * Window;
	unsigned Message;
	std::uintptr_t WParam;
	std::string Text;
};
std::vector<Sent> Messages;

InputManagerClass Input;

void * Item(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x30000 + id));
}

std::string Narrow(WideChar const * text)
{
	std::string out;
	for (; text != nullptr && *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

void Install()
{
	Game::hWnd = &GameWindow;
	InputManagerClass::Instance = &Input;
	Platform::FindResourceHandler = [](void *, char const * name, char const *) -> void * {
		TemplateId = static_cast<int>(reinterpret_cast<std::uintptr_t>(name));
		return HaveTemplate ? &Template : nullptr;
	};
	Platform::LoadResourceHandler = [](void *, void * resource) -> void * { return resource; };
	Platform::LockResourceHandler = [](void * loaded) -> void * { return loaded; };
	Platform::CreateDialogIndirectHandler = [](void *, void const *, void *, Platform::DialogProc,
												std::intptr_t) -> void * {
		++Made;
		return &Dialog;
	};
	Platform::SetWindowLongHandler = [](void * window, int index, std::intptr_t value) -> std::intptr_t {
		if (window == &Dialog && index == 8) {
			Value = value;
		}
		return 0;
	};
	Platform::WindowLongHandler = [](void * window, int index) -> std::intptr_t {
		return window == &Dialog && index == 8 ? Value : 0;
	};
	Platform::DialogItemHandler = [](void *, int id) { return Item(id); };
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
		-> std::intptr_t {
		std::string text;
		if (message == 0x4E4) {
			text = reinterpret_cast<char const *>(lParam);
		} else if (message == 0x4B2) {
			text = Narrow(reinterpret_cast<WideChar const *>(lParam));
		}
		Messages.push_back(Sent{window, message, wParam, text});
		return 0;
	};
	Platform::WindowPosHandler = [](void * window, void *, int x, int y, int width, int height, unsigned flags) {
		Moves.push_back(Move{window, x, y, width, height, flags});
		return 1;
	};
	Platform::ShowWindowHandler = [](void *, int) { return 0; };
	Platform::ForegroundWindowHandler = [](void *) { return 1; };
	Platform::DestroyWindowHandler = [](void * gone) {
		if (gone == &Dialog) {
			++Destroyed;
		}
		return 1;
	};
	Platform::FocusHandler = [](void * window) -> void * {
		Focus.push_back(window);
		// The menu gives the game window the focus right after focusing
		// its dialog: from then on the keys stay in the queue.
		if (window == &GameWindow && Made > 0 && Destroyed == 0) {
			Armed = true;
		}
		return nullptr;
	};
	Platform::ClientRectHandler = [](void *, LTRBStruct *) { return 0; };
	Platform::SystemTimeHandler = [](Platform::SystemTime * time) {
		*time = Platform::SystemTime{};
		time->Milliseconds = Milliseconds;
	};
	Platform::PeekWindowMessageHandler = [](Platform::Message *, void *, unsigned, unsigned, unsigned) -> int {
		if (!Armed || Input.field_314 != Input.field_318) {
			return 0;
		}
		if (!Keys.empty()) {
			for (unsigned short key : Keys) {
				Input.Put_Element(key);
			}
			Keys.clear();
		} else if (!Pressed && Button != 0) {
			Pressed = true;
			Game::MainMenuProc(&Dialog, 0x111, Button, 0); // WM_COMMAND
		}
		return 0;
	};
}

// One run of the menu: `keys` typed, then `button` pressed.
int Run(std::vector<unsigned short> keys, unsigned button, unsigned short milliseconds)
{
	Made = 0;
	Destroyed = 0;
	Value = 0;
	Armed = false;
	Pressed = false;
	Keys = std::move(keys);
	Button = button;
	Milliseconds = milliseconds;
	Focus.clear();
	Moves.clear();
	Messages.clear();
	return Game::Main_Menu();
}

std::vector<unsigned short> Typed(char const * text)
{
	std::vector<unsigned short> keys;
	for (; *text != 0; ++text) {
		keys.push_back(static_cast<unsigned char>(*text));
	}
	return keys;
}

void TestMenu(Target & hidden)
{
	// No template: no dialog, the answer 7, the disc forgotten, the game
	// window focused; the straw untouched.
	HaveTemplate = false;
	Game::RequiredCD = 3;
	int const bitsBefore = RandomStraw::CryptRandom.SeedBits;
	Check("no dialog: 7", Run({}, 0x684, 0) == 7);
	Check("no dialog: template 0xE2 asked", TemplateId == 0xE2 && Made == 0);
	Check("no dialog: the disc forgotten", Game::RequiredCD == -1);
	Check("no dialog: the game window focused", Focus.size() == 1 && Focus[0] == &GameWindow);
	Check("no dialog: no seed", RandomStraw::CryptRandom.SeedBits == bitsBefore);
	HaveTemplate = true;

	// 1024 by 768, the frame wanted: the title at (112, 84), started, the
	// large art; one redraw; button 0x684 answers 2; the dialog ended and
	// the straw seeded with 0x34 (the low byte of 0x1234 ms).
	Drawing::RenderWidth = 1024;
	Drawing::RenderHeight = 768;
	MSEngine::RedrawPending = true;
	hidden.Fills = 0;
	Check("1024: 2", Run({}, 0x684, 0x1234) == 2);
	Check("1024: one dialog, ended", Made == 1 && Destroyed == 1 && UI::DialogCount == 0);
	Move const * title = nullptr;
	for (Move const & move : Moves) {
		if (move.Window == Item(0x71A)) {
			title = &move;
		}
	}
	Check("1024: the title centred", title != nullptr && title->X == 112 && title->Y == 84 && title->Width == -1
		&& title->Height == -1 && title->Flags == 0xD);
	Check("1024: the title started, then its art", Messages.size() >= 2 && Messages[0].Window == Item(0x71A)
		&& Messages[0].Message == 0x4E3 && Messages[0].WParam == 1 && Messages[1].Message == 0x4E4
		&& Messages[1].Text == "Ra2ts_l");
	Check("1024: the frame redrawn once", hidden.Fills == 1 && !MSEngine::RedrawPending && !DialogFrameDirty);
	Check("1024: the game window focused after the dialog, and last", Focus.size() >= 2
		&& Focus.back() == &GameWindow && Focus.front() == &GameWindow);
	Check("1024: seeded", RandomStraw::CryptRandom.SeedBits == 8
		&& reinterpret_cast<unsigned char const *>(RandomStraw::CryptRandom.Random)[0] == 0x34);

	// 640 by 480: the title at (0, 0) with the small art. The cheats:
	// "XTOGGLE" flips TOGGLE; "HI", Enter (clears), "RES": no HIRES; a
	// released P does nothing; "theteam" (upper-cased) after "RES" flips
	// THETEAM; then "qz" stays as "QZ". Two forced redraws. The straw's
	// second byte takes 0x7F.
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	hidden.Fills = 0;
	Game::AllowModeToggle = false;
	ScenarioClass::ReadSkirmishRules = false;
	std::vector<unsigned short> keys = Typed("XTOGGLEHI");
	keys.push_back(0x0D);
	for (unsigned short key : Typed("RES")) {
		keys.push_back(key);
	}
	keys.push_back(0x850); // 'P' released
	for (unsigned short key : Typed("theteamqz")) {
		keys.push_back(key);
	}
	Check("640: 6", Run(keys, 0x3EE, 0x17F) == 6);
	title = nullptr;
	for (Move const & move : Moves) {
		if (move.Window == Item(0x71A)) {
			title = &move;
		}
	}
	Check("640: the title at the corner", title != nullptr && title->X == 0 && title->Y == 0);
	Check("640: the small art", Messages.size() >= 2 && Messages[1].Text == "Ra2ts_s");
	Check("640: TOGGLE flipped", Game::AllowModeToggle);
	Check("640: THETEAM flipped", ScenarioClass::ReadSkirmishRules);
	Check("640: no HIRES, no PENGO", !Game::HiResCheat && !Game::PengoCheat);
	Check("640: the keys left", std::strcmp(Game::CheatKeys, "QZ") == 0);
	Check("640: two forced redraws", hidden.Fills == 2);
	Check("640: seeded", RandomStraw::CryptRandom.SeedBits == 16
		&& reinterpret_cast<unsigned char const *>(RandomStraw::CryptRandom.Random)[1] == 0x7F);

	// A second TOGGLE flips it back. '~' empties the keys first.
	keys = {0x7E};
	for (unsigned short key : Typed("TOGGLE")) {
		keys.push_back(key);
	}
	Check("toggle again: 1", Run(keys, 0x683, 0) == 1);
	Check("toggle again: flipped back", !Game::AllowModeToggle && Game::CheatKeys[0] == 0);

	// The full buffer (quirk kept): 31 letters, then each key replaces only
	// the first one, so "PENGO" typed after them never matches.
	keys = Typed("AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA");
	for (unsigned short key : Typed("PENGO")) {
		keys.push_back(key);
	}
	Check("full: 3", Run(keys, 0x578, 0) == 3);
	Check("full: no PENGO", !Game::PengoCheat);
	Check("full: only the first byte replaced", std::strlen(Game::CheatKeys) == 31 && Game::CheatKeys[0] == 'O'
		&& Game::CheatKeys[1] == 'A' && Game::CheatKeys[30] == 'A');

	// Escape empties them; then PENGO and HIRES flip their flags.
	keys = {0x1B};
	for (unsigned short key : Typed("PENGOHIRES")) {
		keys.push_back(key);
	}
	Check("pengo, hires: 4", Run(keys, 0x686, 0) == 4);
	Check("pengo, hires: flipped", Game::PengoCheat && Game::HiResCheat && Game::CheatKeys[0] == 0);
	Game::PengoCheat = false;
	Game::HiResCheat = false;
	Game::AllowModeToggle = false;
	ScenarioClass::ReadSkirmishRules = false;

	// The two other buttons.
	Check("button 0x55C: 5", Run({}, 0x55C, 0) == 5);
	Check("button 0x3EE with a notification: 6", Run({}, 0x10003EE, 0) == 6);
}

void TestProc()
{
	int answer = 0x12;
	Value = reinterpret_cast<std::intptr_t>(&answer);
	Messages.clear();
	// Other buttons and messages leave the answer alone.
	Game::MainMenuProc(&Dialog, 0x111, 0x685, 0);
	Game::MainMenuProc(&Dialog, 0x111, 0x3EF, 0);
	Check("proc: another message", Game::MainMenuProc(&Dialog, 0x100, 0x683, 0) == 0);
	Check("proc: other buttons", answer == 0x12);
	// WM_PAINT asks the title to draw.
	Check("proc: paint", Game::MainMenuProc(&Dialog, 0x0F, 0, 0) == 0 && Messages.size() == 1
		&& Messages[0].Window == Item(0x71A) && Messages[0].Message == 0x4F0 && Messages[0].WParam == 0);
	// 0x497: StandardWndProc's own handling first (0x4A9 to the dialog with
	// it and 1), then the version line: the label (no table loaded: the
	// table's fatal text), a space and the version (1.001 before anything
	// sets one).
	Messages.clear();
	Check("proc: version", Game::MainMenuProc(&Dialog, 0x497, 0, 0) == 0 && Messages.size() == 2
		&& Messages[0].Window == &Dialog && Messages[0].Message == 0x4A9 && Messages[1].Window == Item(0x71D)
		&& Messages[1].Message == 0x4B2
		&& Messages[1].Text == "***FATAL*** String Manager failed to initilaized properly 1.001");
	// StandardWndProc's own answer comes first: WM_ERASEBKGND answers 1.
	Check("proc: the standard procedure first", Game::MainMenuProc(&Dialog, 0x14, 0, 0) == 1);
	if constexpr (Fixes::Enabled) {
		// No value, nothing stored (the executable stores through null).
		Value = 0;
		Check("proc: no value (fix)", Game::MainMenuProc(&Dialog, 0x111, 0x683, 0) == 0);
	}
}

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass;
	static RectangleStruct none{0, 0, 0, 0};
	OwnerDraw::MainScreenRect = &none;
	OwnerDraw::SideTopRect = &none;
	OwnerDraw::ButtonBackgroundRect = &none;
	OwnerDraw::SmallButtonAnimRect = &none;
	OwnerDraw::SideBottomRect = &none;
	OwnerDraw::LowerScreenRect = &none;
	OwnerDraw::ButtonBackgroundCount = 0;
	OwnerDraw::FrameLoaded = true;
	Target hidden(32, 20);
	DSurface::Hidden = &hidden;

	// The cheat table as in the image.
	Check("cheats: PENGO", Game::OriginalCheats[0].Destination == &Game::PengoCheat
		&& std::strcmp(Game::OriginalCheats[0].TriggerString, "PENGO") == 0);
	Check("cheats: THETEAM", Game::OriginalCheats[1].Destination == &ScenarioClass::ReadSkirmishRules
		&& std::strcmp(Game::OriginalCheats[1].TriggerString, "THETEAM") == 0);
	Check("cheats: HIRES", Game::OriginalCheats[2].Destination == &Game::HiResCheat
		&& std::strcmp(Game::OriginalCheats[2].TriggerString, "HIRES") == 0);
	Check("cheats: TOGGLE", Game::OriginalCheats[3].Destination == &Game::AllowModeToggle
		&& std::strcmp(Game::OriginalCheats[3].TriggerString, "TOGGLE") == 0
		&& Game::OriginalCheats[3].unknown2 == 1);
	Check("one frame flag", &DialogFrameDirty == &MSEngine::RedrawPending);

	Install();
	TestMenu(hidden);
	TestProc();

	if (failures == 0) {
		std::printf("w23a_mainmenu: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
