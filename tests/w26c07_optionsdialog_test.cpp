// Wave 26 (w26c07): the options dialog's procedure (dialog 0xD5,
// Options_Dialog_Procedure in game/optionsdialog.cpp, 0x55FDB0 with the
// two pieces of it the ledger lists, 0x560000 and 0x560020). The dialog is
// one of the W23dStage windows (its controls Item(id), SendMessage logged
// and answered by this test: the combo box's choice and item data, the
// sliders' WM_USER position, the 0x4BC rows); it is called directly. The
// display modes come from a stand-in DirectDraw whose EnumDisplayModes
// lists the test's modes (Get_Display_Modes sorts and filters them). The
// sound device is a bare stand-in pointer while the dialog is filled
// (only its presence is read). Expected values by hand from the
// disassembly; the slider positions of the volumes by hand (a float x 10
// + 0.5, truncated; a position x 0.1 stored to a float toward zero).
// VERIFIES 0x55FDB0
// VERIFIES 0x560000
// VERIFIES 0x560020
#include "w12a_typerules.h"
#include "w13s_ddraw.h"
#include "w23d_stage.h"
#include "w24m_g1_standins.h"
#include "w24u_b_standins.h"

#include "audio/audiocontroller.h"
#include "audio/voxclass.h"
#include "drawing/videomodeset.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/init.h"
#include "game/optionsdialog.h"
#include "game/videomode.h"
#include "graphics/surface.h"
#include "platform/ddraw.h"
#include "platform/ddrawmode.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "sidebar/sidebarclass.h"
#include "text/stringtable.h"
#include "theme/themeclass.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <new>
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

std::string Narrow(WideChar const * text)
{
	std::string out;
	for (; text != nullptr && *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

std::string Text(char const * label)
{
	return Narrow(StringTable::LoadString(label, nullptr, "D:\\ra2mdpost\\MainOpt.cpp", 0x229));
}

int Id(void * window)
{
	std::uintptr_t const value = reinterpret_cast<std::uintptr_t>(window);
	return value >= 0x10000 && value < 0x20000 ? static_cast<int>(value - 0x10000) : -1;
}

std::uintptr_t const Minus1 = static_cast<std::uintptr_t>(-1);

// What the controls answer.
int Choice = 0;         // the combo box's CB_GETCURSEL
int ItemData = 0;       // its CB_GETITEMDATA
int Position = 0;       // a slider's WM_USER
int Added = 0;          // the next row 0x4BC answers
std::vector<std::string> Texts; // "id text" of 0x4B2 (wide) and 0x4BC (narrow)

std::intptr_t Answer(void * window, unsigned message, std::uintptr_t, std::intptr_t lParam)
{
	int const id = Id(window);
	switch (message) {
	case 0x147:
		return Choice;
	case 0x150:
		return ItemData;
	case 0x400:
		return Position;
	case 0x4B2:
		Texts.push_back(std::to_string(id) + " " + Narrow(reinterpret_cast<WideChar const *>(lParam)));
		return 0;
	case 0x4BC:
		Texts.push_back(std::to_string(id) + " " + std::string(reinterpret_cast<char const *>(lParam)));
		return Added++;
	default:
		return 0;
	}
}

void * const Dialog = &W23dStage::Windows[0];
int AnswerWord = -1;

void Fresh()
{
	W23dStage::Install();
	W23dStage::Answer = &Answer;
	W23dStage::Values[0] = reinterpret_cast<std::intptr_t>(&AnswerWord);
	AnswerWord = -1;
	Choice = 0;
	ItemData = 0;
	Position = 0;
	Added = 10;
	Texts.clear();
}

std::intptr_t Send(unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	return Options_Dialog_Procedure(Dialog, message, wParam, lParam);
}

std::intptr_t Item(int id)
{
	return reinterpret_cast<std::intptr_t>(W23dStage::Item(id));
}

// A logged call: the control's id (-2 the dialog), the kind and message,
// wParam and lParam.
struct Seen
{
	int Id;
	char Kind;
	unsigned Message;
	std::uintptr_t WParam;
	std::intptr_t LParam;
	bool operator==(Seen const & other) const
	{
		return Id == other.Id && Kind == other.Kind && Message == other.Message && WParam == other.WParam
			&& LParam == other.LParam;
	}
};

std::vector<Seen> Logged()
{
	std::vector<Seen> out;
	for (W23dStage::Call const & call : W23dStage::Log) {
		int const id = call.Window == Dialog ? -2 : Id(call.Window);
		out.push_back(Seen{id, call.Kind, call.Message, call.WParam, call.LParam});
	}
	return out;
}

void Print(std::vector<Seen> const & calls)
{
	for (Seen const & call : calls) {
		std::printf("  %d %c 0x%X %llu %lld\n", call.Id, call.Kind, call.Message,
			static_cast<unsigned long long>(call.WParam), static_cast<long long>(call.LParam));
	}
}

void Print(std::vector<std::string> const & lines)
{
	for (std::string const & line : lines) {
		std::printf("  %s\n", line.c_str());
	}
}

// ---- The display modes the stand-in DirectDraw lists.

std::vector<Platform::DDSurfaceDesc> Modes;

int Enumerate(Platform::IDirectDraw *, unsigned, Platform::DDSurfaceDesc *, void * context,
	Platform::EnumModesCallback callback)
{
	for (Platform::DDSurfaceDesc & mode : Modes) {
		if (callback(&mode, context) == 0) {
			break;
		}
	}
	return Platform::DD_OK;
}

Platform::DDSurfaceDesc Mode(unsigned width, unsigned height, unsigned bits = 16)
{
	Platform::DDSurfaceDesc desc;
	desc.Size = 0x6C;
	desc.Width = width;
	desc.Height = height;
	desc.PixelFormat.RGBBitCount = bits;
	return desc;
}

void Set_Options()
{
	GameOptionsClass & options = GameOptionsClass::Instance;
	options.DetailLevel = 2;
	options.Difficulty = 1;
	options.UnitActionLines = true;
	options.ShowHidden = false;
	options.Tooltips = true;
	options.ScrollRate = 2;
	options.MovieVolume = 0.35f; // 3.4999999403953552 + 0.5 truncates to 3
	options.SoundVolume = 0.25f; // 3.0: 3
	options.VoiceVolume = 1.0f;  // 10.5: 10
}

// The calls of a fill after the list's, with `sound` for the volume
// sliders' EnableWindow.
std::vector<Seen> After_List(int sound)
{
	std::vector<Seen> out{
		{0x50F, 'S', 0x4AC, 0, 0}, {0x50F, 'S', 0x406, 1, 0x20000}, {0x50F, 'S', 0x405, 1, 1},
		{0x601, 'S', 0xF1, 1, 0}, {0x604, 'S', 0xF1, 0, 0}, {0x602, 'S', 0xF1, 1, 0},
		{0x52A, 'S', 0x4AC, 0, 0}, {0x52A, 'S', 0x406, 1, 0x60000}, {0x52A, 'S', 0x405, 1, 4}};
	int const ids[3] = {0x52F, 0x532, 0x536};
	int const positions[3] = {3, 3, 10};
	for (int i = 0; i < 3; ++i) {
		out.push_back(Seen{ids[i], 'S', 0x4AE, 0, 0});
		out.push_back(Seen{ids[i], 'S', 0x406, 1, 0xA0000});
		out.push_back(Seen{ids[i], 'S', 0x405, 1, positions[i]});
		out.push_back(Seen{ids[i], 'E', 0, static_cast<std::uintptr_t>(sound), 0});
	}
	return out;
}

void TestFillNoModes()
{
	// No DirectDraw: no modes (null), the list's choice -1. With a sound
	// device the volume sliders are enabled.
	Fresh();
	Set_Options();
	Platform::DirectDraw = nullptr;
	OptionsSlidersReady = false;
	OptionsModeSelection = 7;
	alignas(16) static unsigned char device[64] = {};
	Audio::Device = reinterpret_cast<AudioDeviceTag *>(device);
	Check("fill, no modes: 0", Send(0x497) == 0);
	Audio::Device = nullptr;
	std::vector<Seen> expected{{-2, 'S', 0x4A9, reinterpret_cast<std::uintptr_t>(Dialog), 1}, // the standard procedure's
		{0x52B, 'S', 0x4AC, 0, 0}, {0x52B, 'S', 0x406, 1, 0x10000}, {0x52B, 'S', 0x405, 1, 1},
		{0x6ED, 'S', 0x14E, Minus1, 0}};
	for (Seen const & call : After_List(1)) {
		expected.push_back(call);
	}
	std::vector<Seen> const calls = Logged();
	Check("fill, no modes: the calls", calls == expected);
	if (calls != expected) {
		Print(calls);
	}
	Check("fill, no modes: ready, no list, choice -1", OptionsSlidersReady && OptionsModeList == nullptr
		&& OptionsModeSelection == -1 && Texts.empty());

	// Detail level 0; the controls missing: nothing sent to them (the list
	// is not checked: CB_SETCURSEL goes to null).
	Fresh();
	GameOptionsClass::Instance.DetailLevel = 0;
	Platform::DialogItemHandler = [](void *, int id) { return id == 0x52B ? W23dStage::Item(id) : nullptr; };
	OptionsSlidersReady = false;
	Send(0x497);
	std::vector<Seen> const bare = Logged();
	std::vector<Seen> const expectedBare{{-2, 'S', 0x4A9, reinterpret_cast<std::uintptr_t>(Dialog), 1},
		{0x52B, 'S', 0x4AC, 0, 0}, {0x52B, 'S', 0x406, 1, 0x10000}, {0x52B, 'S', 0x405, 1, 0},
		{-1, 'S', 0x14E, Minus1, 0}};
	Check("fill, no controls: only the detail slider and the list", bare == expectedBare);
	if (bare != expectedBare) {
		Print(bare);
	}
	Check("fill, no controls: ready", OptionsSlidersReady);
	W23dStage::Remove();
}

void TestFillModes()
{
	FakeDirectDraw ddraw;
	Platform::DirectDraw = &ddraw;
	auto const oldEnum = Platform::EnumDisplayModes;
	Platform::EnumDisplayModes = &Enumerate;
	Modes = {Mode(1024, 768), Mode(720, 480), Mode(640, 480), Mode(1280, 1024), Mode(800, 600), Mode(1024, 600),
		Mode(800, 600, 32)};

	// Without the cheat: 640 x 480 .. 1024 x 768 of 16 bits, sorted:
	// 640x480 (block entry 0), 720x480 (1, not 640, 800 or 1024 wide: not
	// listed), 800x600 (2), 1024x600 (3), 1024x768 (4). The chosen mode
	// 1024 x 600 is row 2.
	Fresh();
	Set_Options();
	Game::HiResCheat = false;
	Game::ChosenModeWidth = 1024;
	Game::ChosenModeHeight = 600;
	Send(0x497);
	std::vector<Seen> expected{{-2, 'S', 0x4A9, reinterpret_cast<std::uintptr_t>(Dialog), 1},
		{0x52B, 'S', 0x4AC, 0, 0}, {0x52B, 'S', 0x406, 1, 0x10000}, {0x52B, 'S', 0x405, 1, 1}};
	std::vector<std::string> rows;
	int const listed[4][3] = {{640, 480, 0}, {800, 600, 2}, {1024, 600, 3}, {1024, 768, 4}};
	std::intptr_t row = 10;
	for (auto const & mode : listed) {
		char text[32];
		std::snprintf(text, sizeof text, "%d x %d x 16", mode[0], mode[1]);
		expected.push_back(Seen{0x6ED, 'S', 0x4BC, 0, 0}); // lParam the text, compared apart
		expected.push_back(Seen{0x6ED, 'S', 0x151, static_cast<std::uintptr_t>(row++), mode[2]});
		rows.push_back("1773 " + std::string(text));
	}
	expected.push_back(Seen{0x6ED, 'S', 0x14E, 2, 0});
	for (Seen const & call : After_List(0)) {
		expected.push_back(call);
	}
	std::vector<Seen> calls = Logged();
	for (Seen & call : calls) {
		if (call.Message == 0x4BC) {
			call.LParam = 0;
		}
	}
	Check("fill, modes: the calls", calls == expected);
	if (calls != expected) {
		Print(calls);
	}
	Check("fill, modes: the rows", Texts == rows);
	if (Texts != rows) {
		Print(Texts);
	}
	Check("fill, modes: the block kept, the choice noted", OptionsModeList != nullptr && OptionsModeList[6] == 1024
		&& OptionsModeList[7] == 600 && OptionsModeList[10] == 0 && OptionsModeSelection == 2);

	// The dialog closed: the block freed (the standard procedure first).
	int const dialogs = Unsorted::WSDialogCount;
	Check("destroy: 0", Send(0x2) == 0);
	Check("destroy: the list freed", OptionsModeList == nullptr);
	Send(0x2);
	Check("destroy again: nothing", OptionsModeList == nullptr);
	Unsorted::WSDialogCount = dialogs;

	// With the cheat: up to 4096 x 4096 and any width; the chosen mode
	// not among them: -1.
	Fresh();
	Set_Options();
	Game::HiResCheat = true;
	Game::ChosenModeWidth = 1024;
	Game::ChosenModeHeight = 700;
	Send(0x497);
	std::vector<std::string> const cheat{"1773 640 x 480 x 16", "1773 720 x 480 x 16", "1773 800 x 600 x 16",
		"1773 1024 x 600 x 16", "1773 1024 x 768 x 16", "1773 1280 x 1024 x 16"};
	Check("fill, cheat: every mode", Texts == cheat);
	if (Texts != cheat) {
		Print(Texts);
	}
	std::vector<Seen> const cheatCalls = Logged();
	bool data = true;
	int entry = 0;
	for (Seen const & call : cheatCalls) {
		if (call.Message == 0x151) {
			data = data && call.WParam == static_cast<std::uintptr_t>(10 + entry) && call.LParam == entry;
			++entry;
		}
		if (call.Message == 0x14E) {
			data = data && call.WParam == Minus1;
		}
	}
	Check("fill, cheat: each row its block entry, no choice", data && entry == 6 && OptionsModeSelection == -1);
	Game::HiResCheat = false;
	::operator delete(OptionsModeList);
	OptionsModeList = nullptr;

	Platform::EnumDisplayModes = oldEnum;
	Platform::DirectDraw = nullptr;
	W23dStage::Remove();
}

void TestTrack()
{
	// The detail, difficulty and scroll sliders name their position
	// (SB_THUMBTRACK, 5, the position in the high word).
	Fresh();
	auto const track = [](int id, unsigned position, unsigned code = 5) {
		Texts.clear();
		W23dStage::Log.clear();
		return Send(0x114, code | (position << 16), Item(id));
	};
	Check("track: 0", track(0x52B, 1) == 0);
	Check("track: detail 1 is TXT_HIGH", Texts == (std::vector<std::string>{"1651 " + Text("TXT_HIGH")}));
	track(0x52B, 0);
	Check("track: detail 0 is TXT_LOW", Texts == (std::vector<std::string>{"1651 " + Text("TXT_LOW")}));
	track(0x52B, 7);
	Check("track: detail 7 is TXT_HIGH", Texts == (std::vector<std::string>{"1651 " + Text("TXT_HIGH")}));
	track(0x50F, 2);
	Check("track: difficulty 2 is TXT_HARD", Texts == (std::vector<std::string>{"1648 " + Text("TXT_HARD")}));
	track(0x50F, 0);
	Check("track: difficulty 0 is TXT_EASY", Texts == (std::vector<std::string>{"1648 " + Text("TXT_EASY")}));
	track(0x52A, 0);
	Check("track: scroll 0 is TXT_SLOWEST (0x560000)",
		Texts == (std::vector<std::string>{"1650 " + Text("TXT_SLOWEST")}));
	track(0x52A, 6);
	Check("track: scroll 6 is TXT_FASTEST", Texts == (std::vector<std::string>{"1650 " + Text("TXT_FASTEST")}));
	track(0x52A, 3);
	Check("track: scroll 3 is TXT_MEDIUM", Texts == (std::vector<std::string>{"1650 " + Text("TXT_MEDIUM")}));
	// Past the difficulty's names: the executable reads the scroll rate's
	// (quirk kept); FIX OptionsSliderNameBound shows nothing.
	track(0x50F, 4);
	if constexpr (Fixes::Enabled) {
		Check("track: difficulty 4 shows nothing (fix)", Texts.empty());
	} else {
		Check("track: difficulty 4 is the scroll table's TXT_SLOWER",
			Texts == (std::vector<std::string>{"1648 " + Text("TXT_SLOWER")}));
	}
	// Another scroll code: nothing.
	track(0x52B, 1, 4);
	Check("track: SB_THUMBPOSITION does nothing", Texts.empty() && W23dStage::Log.empty());
	// Another control: nothing.
	track(0x5CD, 1);
	Check("track: another control does nothing", Texts.empty() && W23dStage::Log.empty());
	// The label missing: nothing.
	Platform::DialogItemHandler = [](void *, int id) { return id == 0x673 ? nullptr : W23dStage::Item(id); };
	track(0x52B, 1);
	Check("track: no label, nothing", Texts.empty() && W23dStage::Log.empty());
	W23dStage::Remove();

	// The volume sliders: before the dialog is filled nothing.
	Fresh();
	GameOptionsClass & options = GameOptionsClass::Instance;
	options.MovieVolume = 0.9f;
	options.SoundVolume = 0.9f;
	options.VoiceVolume = 0.9f;
	OptionsSlidersReady = false;
	Position = 5;
	for (int id : {0x52F, 0x532, 0x536}) {
		track(id, 5);
		Check("volumes, not filled: nothing", W23dStage::Log.empty());
	}
	Check("volumes, not filled: unchanged", options.MovieVolume == 0.9f && options.SoundVolume == 0.9f
		&& options.VoiceVolume == 0.9f);
	// Filled: the slider's own position (WM_USER) x 0.1. 5: the music at
	// 0.5 (0x560020); 10: the sound at 1.0; 2: 0.2 stored toward zero, the
	// float below 0.2 (0.19999998..), the announcer's level 50 (not 51).
	OptionsSlidersReady = true;
	track(0x52F, 9);
	Check("volumes: the music's position asked from the slider",
		W23dStage::Log.size() == 1 && Logged()[0] == (Seen{0x52F, 'S', 0x400, 0, 0}));
	Check("volumes: the music 0.5 (the thumb's word not read)", options.MovieVolume == 0.5f
		&& ThemeClass::Instance.Volume == 127);
	Position = 10;
	track(0x532, 1);
	Check("volumes: the sound 1.0", options.SoundVolume == 1.0f
		&& W23dStage::Log.size() == 1 && Logged()[0] == (Seen{0x532, 'S', 0x400, 0, 0}));
	Position = 2;
	track(0x536, 1);
	Check("volumes: the voice 0.2 chopped", options.VoiceVolume == std::nextafter(0.2f, 0.0f)
		&& VoxClass::VolumeLevel == 50);
	Check("volumes: the voice's position asked", W23dStage::Log.size() == 1
		&& Logged()[0] == (Seen{0x536, 'S', 0x400, 0, 0}));
	OptionsSlidersReady = false;
	W23dStage::Remove();
}

// The game window's and the dialog's client areas: the dialog 200 x 100,
// the game window the display mode's size; the corners as they are.
std::vector<std::vector<int>> Moves;

void Install_Window_Rects()
{
	Platform::ClientRectHandler = [](void * window, LTRBStruct * rect) {
		*rect = window == Dialog ? LTRBStruct{0, 0, 200, 100} : LTRBStruct{0, 0, 0, 0};
		return 1;
	};
	Platform::ClientToScreenHandler = [](void *, Point2D *) { return 1; };
	Platform::WindowPosHandler = [](void * window, void *, int x, int y, int width, int height, unsigned flags) {
		Moves.push_back({window == Dialog ? 1 : 0, x, y, width, height, static_cast<int>(flags)});
		return 1;
	};
}

void Remove_Window_Rects()
{
	Platform::ClientRectHandler = nullptr;
	Platform::ClientToScreenHandler = nullptr;
	Platform::WindowPosHandler = nullptr;
}

void TestCommands()
{
	GameOptionsClass & options = GameOptionsClass::Instance;
	auto const block = [] {
		int * const modes = static_cast<int *>(::operator new(9 * sizeof(int)));
		int const values[9] = {640, 480, 720, 480, 800, 600, 1024, 768, 0};
		for (int i = 0; i < 9; ++i) {
			modes[i] = values[i];
		}
		return modes;
	};

	// The network and keyboard buttons: the list freed, the answer the id.
	for (unsigned const id : {0x5CDu, 0x5CEu}) {
		Fresh();
		OptionsModeList = block();
		Check("button: 0", Send(0x111, id | (3u << 16)) == 0); // the notification not read
		Check("button: the answer the id, the list freed", AnswerWord == static_cast<int>(id) && OptionsModeList == nullptr);
	}
	// 0x686 clicked: the answer 0x5CB; another notification: nothing.
	Fresh();
	OptionsModeList = block();
	Send(0x111, 0x686 | (1u << 16));
	Check("0x686, notification 1: nothing", AnswerWord == -1 && OptionsModeList != nullptr);
	Check("0x686: 0", Send(0x111, 0x686) == 0);
	Check("0x686: the answer 0x5CB, the list freed", AnswerWord == 0x5CB && OptionsModeList == nullptr);
	// Others: nothing.
	OptionsModeList = block();
	for (unsigned const id : {0x5CCu, 0x5CFu, 0x685u, 0x687u, 0x6ECu}) {
		AnswerWord = -1;
		Send(0x111, id);
		Check("other commands: nothing", AnswerWord == -1 && OptionsModeList != nullptr);
	}
	W23dStage::Remove();

	// The mode list's choice (CBN_SELCHANGE): the dialog centred in the
	// game window (640 x 480: (640 - 200 + 1) / 2, (480 - 100 + 1) / 2),
	// the mode of the item's data taken.
	int const oldWidth = Drawing::RenderWidth;
	int const oldHeight = Drawing::RenderHeight;
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	Fresh();
	Install_Window_Rects();
	Moves.clear();
	options.ScreenWidth = 800;
	options.ScreenHeight = 600;
	Choice = 2;
	ItemData = 3;
	Send(0x111, 0x6ED | (1u << 16));
	Check("choice: centred", Moves == (std::vector<std::vector<int>>{{1, 220, 190, -1, -1, 5}}));
	std::vector<Seen> const asked = Logged();
	Check("choice: CB_GETCURSEL, then CB_GETITEMDATA of it", asked.size() == 2
		&& asked[0] == (Seen{0x6ED, 'S', 0x147, 0, 0}) && asked[1] == (Seen{0x6ED, 'S', 0x150, 2, 0}));
	Check("choice: the mode 1024 x 768 chosen and the screen's", Game::ChosenModeWidth == 1024
		&& Game::ChosenModeHeight == 768 && options.ScreenWidth == 1024 && options.ScreenHeight == 768);
	Check("choice: the list kept", OptionsModeList != nullptr && AnswerWord == -1);
	// The same mode again: nothing changes.
	ItemData = 3;
	Send(0x111, 0x6ED | (1u << 16));
	Check("choice: the same mode", options.ScreenWidth == 1024 && options.ScreenHeight == 768);
	// Data 0: 640 x 480.
	ItemData = 0;
	Send(0x111, 0x6ED | (1u << 16));
	Check("choice: 640 x 480", Game::ChosenModeWidth == 640 && options.ScreenWidth == 640
		&& options.ScreenHeight == 480);
	// Another notification: nothing.
	Moves.clear();
	W23dStage::Log.clear();
	ItemData = 3;
	Send(0x111, 0x6ED);
	Check("choice, notification 0: nothing", Moves.empty() && W23dStage::Log.empty() && options.ScreenWidth == 640);
	// No list: centred, nothing more.
	Platform::DialogItemHandler = [](void *, int id) { return id == 0x6ED ? nullptr : W23dStage::Item(id); };
	Send(0x111, 0x6ED | (1u << 16));
	Check("choice, no list: centred only", Moves.size() == 1 && W23dStage::Log.empty() && options.ScreenWidth == 640);
	::operator delete(OptionsModeList);
	OptionsModeList = nullptr;
	Remove_Window_Rects();
	W23dStage::Remove();
	Drawing::RenderWidth = oldWidth;
	Drawing::RenderHeight = oldHeight;

	// The standard procedure's answer passes through (WM_ERASEBKGND: 1).
	Fresh();
	Check("standard: its answer", Send(0x14) == 1);
	Check("others: 0", Send(0x113) == 0 && Send(0x498) == 0 && Send(0x115) == 0);
	W23dStage::Remove();
}

} // namespace

int main()
{
	RulesToTheEnd(); // the beep of SetSoundVolume / SetVoiceVolume reads the rules
	TestFillNoModes();
	TestFillModes();
	TestTrack();
	TestCommands();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w26c07_optionsdialog: all passed\n");
	return 0;
}
