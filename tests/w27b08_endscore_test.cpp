// CampaignEndScoreClass::Dialog_Proc (?) (0x470D30; wave 27b, batch 08):
// the campaign's closing score dialog (0xBC7), called directly. Expected
// values by hand from the disassembly; the control table at 0x81B1EC (six
// words a line: 0x781 0x783 0x785 0x787 0x789 for line 0, 0x782 .. 0x78A
// for line 1, zeros for lines 2 to 7) and "%d" (0x81B3D0) read from the
// executable's image.
// UI::StandardWndProc (0x622B50) first, its answer when not 0; then
// GetWindowLongA (dialog, 8) for the answer word, and by message:
// - WM_INITDIALOG: SendMessageA 0x4B2 of Text (0x89E0A4) to control 0x733;
//   swprintf of GUI:CampaignLabel with 0x89DFC0 to 0x735; for 0x89E008 0,
//   1, 2 the name TXT_DIFFICULTY_EASY, _MEDIUM, _BRUTAL looked up, then
//   GUI:DifficultyString formatted with it, for any other GUI:Blank alone,
//   to 0x732; the time, 0x89DFD4 / 60 seconds (signed), as h:mm:ss through
//   TXT_TIME_FORMAT_HOURS (hours above 99 make it 359,999 seconds), to
//   0x3EA; then for each of the ListCount (0x89E020) lines: the colour of
//   its scheme (ColorScheme::Array[+0x28], BaseColor +0x308 through
//   HsvColor::ToRgb 0x517440) as R | G << 8 | B << 16; the name, then
//   "%d" of Kills (+0x40), Lost (+0x30), Built (+0x50) and Score (+0x60),
//   each to its control (0x4B2) and then the colour to the same control
//   (0x498); line 0 adds Lines[0]'s name to 0x73A and its score to 0x73B,
//   line 1 Lines[1]'s to 0x739 and 0x738 (each text, then colour);
// - WM_COMMAND: the low word 0x6D1 stores 1 through the answer word;
// - 0x497: PostMessageA (GetDlgItem 0x72B, 0x4D7, 0, the dialog);
// - 0x4D8 with wParam 0: SendDlgItemMessageA (0x72B, 0x4D5, 0, 0x1D);
// - 0x4EC: SendDlgItemMessageA (0x72B, 0x4D3, 0, 0);
// - 0x4ED: Draw_Dialog_Frame (null surface, shown), ShowWindow (SW_HIDE),
//   OwnerDraw::SetNeedsControlImage (the dialog, 1);
// - WM_PAINT: OwnerDraw::Paint and RunPendingFadeOut (nothing to do for a
//   dialog without an owner-draw element);
// anything else 0. Every case answers 0.
// VERIFIES 0x470D30
#include "w24m_g1_standins.h"
#include "w24u_b_standins.h"
#include "coopcamp/campscore.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "platform/com.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/color.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "w20w_strings.h"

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

char dialogWindow = 0;
char gameWindow = 0;

void * Item(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
}

int Id(void * window)
{
	if (window == &dialogWindow) {
		return -1;
	}
	return static_cast<int>(reinterpret_cast<std::uintptr_t>(window)) - 0x10000;
}

// What the dialog was told, in order: "<id> 4B2 <text>", "<id> 498 <colour>",
// "<id> <message> <wParam> <lParam>" for the rest, "frame", "show <id> <n>".
std::vector<std::string> Log;

void Note(std::string text)
{
	Log.push_back(std::move(text));
}

std::string Narrow(char16_t const * text)
{
	std::string out;
	for (; text != nullptr && *text != 0; ++text) {
		out.push_back(static_cast<char>(*text));
	}
	return out;
}

std::string Hex(long long value)
{
	char buffer[32];
	std::snprintf(buffer, sizeof buffer, "%llX", value);
	return buffer;
}

std::intptr_t Answer = 0;

// The hidden surface: logs the dialog frame's clear.
struct Target : BSurface
{
	Target() : BSurface(32, 20) {}
	bool Fill(unsigned) override
	{
		Note("frame");
		return true;
	}
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
};

void Install()
{
	Platform::DialogItemHandler = [](void *, int id) -> void * { return Item(id); };
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam) -> std::intptr_t {
		if (window == &dialogWindow) {
			return 0; // StandardWndProc's own (0x4A9 for 0x497)
		}
		std::string const id = Hex(Id(window));
		if (message == 0x4B2) {
			Note(id + " 4B2 " + Narrow(reinterpret_cast<char16_t const *>(lParam)));
		} else if (message == 0x498) {
			Note(id + " 498 " + Hex(lParam));
		} else {
			Note(id + " " + Hex(message) + " " + Hex(static_cast<long long>(wParam)) + " " + Hex(lParam));
		}
		return 0;
	};
	Platform::WindowLongHandler = [](void * window, int index) -> std::intptr_t {
		return window == &dialogWindow && index == 8 ? Answer : 0;
	};
	Platform::ShowWindowHandler = [](void * window, int command) {
		Note("show " + std::to_string(Id(window)) + " " + std::to_string(command));
		return 0;
	};
}

// The colour a scheme's BaseColor (hue, saturation, value) gives a line.
long long Colour(ColorScheme const & scheme)
{
	HsvColor const hsv{scheme.BaseColor.R, scheme.BaseColor.G, scheme.BaseColor.B};
	ColorStruct rgb{};
	hsv.ToRgb(&rgb);
	return static_cast<long long>(rgb.R) | static_cast<long long>(rgb.G) << 8 | static_cast<long long>(rgb.B) << 16;
}

CampaignScoreType Lines[3] = {};

void Fill(CampaignScoreType & line, char16_t const * name, int color, int kills, int lost, int built, int score)
{
	int i = 0;
	for (; name[i] != 0; ++i) {
		line.Name[i] = name[i];
	}
	line.Name[i] = 0;
	line.Color = color;
	line.Kills[0] = kills;
	line.Lost[0] = lost;
	line.Built[0] = built;
	line.Score[0] = score;
}

std::vector<std::string> Line(int first, int kills, int lost, int built, int score, CampaignScoreType const & line,
	long long colour)
{
	std::string const c = Hex(colour);
	auto const told = [&](int id, std::string const & text) {
		return std::vector<std::string>{Hex(id) + " 4B2 " + text, Hex(id) + " 498 " + c};
	};
	std::vector<std::string> out;
	for (auto const & part : {told(first, Narrow(line.Name)), told(kills, std::to_string(line.Kills[0])),
			 told(lost, std::to_string(line.Lost[0])), told(built, std::to_string(line.Built[0])),
			 told(score, std::to_string(line.Score[0]))}) {
		out.insert(out.end(), part.begin(), part.end());
	}
	return out;
}

std::vector<std::string> Head(char const * level, char const * time)
{
	return {"733 4B2 Operation Dawn", "735 4B2 Campaign 7", std::string("732 4B2 ") + level, std::string("3EA 4B2 ") + time};
}

void TestInit(ColorScheme & red, ColorScheme & blue)
{
	std::u16string const title = u"Operation Dawn";
	std::memcpy(CampaignEndScoreClass::Text, title.c_str(), (title.size() + 1) * sizeof(char16_t));
	CampaignEndScoreClass::unknown_89DFC0 = 7;
	CampaignEndScoreClass::unknown_89E008 = 0;
	CampaignEndScoreClass::unknown_89DFD4 = 60 * 3725 + 59; // 3,725 seconds: 1:02:05
	Fill(Lines[0], u"Anna", red.ArrayIndex - 1, 11, 12, 13, 1400);
	Fill(Lines[1], u"Boris", blue.ArrayIndex - 1, 21, 22, 23, 900);
	CampaignEndScoreClass::Lines[0] = &Lines[0];
	CampaignEndScoreClass::Lines[1] = &Lines[1];
	CampaignEndScoreClass::ListCount = 2;
	long long const r = Colour(red);
	long long const b = Colour(blue);
	Check("init: the two colours differ in each byte", (r & 0xFF) != ((r >> 8) & 0xFF) && ((r >> 8) & 0xFF) != ((r >> 16) & 0xFF));

	std::vector<std::string> expected = Head("Level Easy", "1:02:05");
	for (auto const & part : {Line(0x781, 0x783, 0x785, 0x787, 0x789, Lines[0], r),
			 std::vector<std::string>{"73A 4B2 Anna", "73A 498 " + Hex(r), "73B 4B2 1400", "73B 498 " + Hex(r)},
			 Line(0x782, 0x784, 0x786, 0x788, 0x78A, Lines[1], b),
			 std::vector<std::string>{"739 4B2 Boris", "739 498 " + Hex(b), "738 4B2 900", "738 498 " + Hex(b)}}) {
		expected.insert(expected.end(), part.begin(), part.end());
	}
	Log.clear();
	Check("init: answers 0", CampaignEndScoreClass::Dialog_Proc(&dialogWindow, 0x110, 0, 0) == 0);
	Check("init: two lines, each text then its colour", Log == expected);
	if (Log != expected) {
		for (std::size_t i = 0; i < Log.size() && i < expected.size(); ++i) {
			if (Log[i] != expected[i]) {
				std::printf("  at %zu: got '%s', expected '%s'\n", i, Log[i].c_str(), expected[i].c_str());
				break;
			}
		}
		std::printf("  got %zu, expected %zu\n", Log.size(), expected.size());
	}

	// The other difficulties, the hours cut at 99, no lines.
	struct Case
	{
		int Difficulty;
		int Ticks;
		char const * Level;
		char const * Time;
	};
	Case const cases[] = {
		{1, 60 * 59, "Level Medium", "0:00:59"},
		{2, 60 * (100 * 3600 + 5), "Level Brutal", "99:59:59"},
		{3, 60 * (99 * 3600 + 59 * 60 + 58), "-", "99:59:58"},
		{-1, 59, "-", "0:00:00"},
	};
	CampaignEndScoreClass::ListCount = 0;
	for (Case const & c : cases) {
		CampaignEndScoreClass::unknown_89E008 = c.Difficulty;
		CampaignEndScoreClass::unknown_89DFD4 = c.Ticks;
		Log.clear();
		CampaignEndScoreClass::Dialog_Proc(&dialogWindow, 0x110, 0, 0);
		char what[96];
		std::snprintf(what, sizeof what, "init: difficulty %d, %s", c.Difficulty, c.Time);
		Check(what, Log == Head(c.Level, c.Time));
	}

	// A third line: its controls are the table's zeros (control 0 told),
	// no extra name or score.
	Fill(Lines[2], u"Cyd", red.ArrayIndex - 1, 1, 2, 3, 4);
	CampaignEndScoreClass::Lines[2] = &Lines[2];
	CampaignEndScoreClass::ListCount = 3;
	CampaignEndScoreClass::unknown_89E008 = 0;
	CampaignEndScoreClass::unknown_89DFD4 = 60 * 3725;
	Log.clear();
	CampaignEndScoreClass::Dialog_Proc(&dialogWindow, 0x110, 0, 0);
	std::vector<std::string> const third = Line(0, 0, 0, 0, 0, Lines[2], r);
	Check("init: a third line to the table's zero controls", Log.size() == 4 + 14 + 14 + 10
		&& std::vector<std::string>(Log.end() - 10, Log.end()) == third);
	CampaignEndScoreClass::ListCount = 0;
}

void TestCommands()
{
	int value = 7;
	Answer = reinterpret_cast<std::intptr_t>(&value);
	Check("command: 0x6D1 answers 0", CampaignEndScoreClass::Dialog_Proc(&dialogWindow, 0x111, 0x6D1, 0) == 0 && value == 1);
	value = 7;
	CampaignEndScoreClass::Dialog_Proc(&dialogWindow, 0x111, 0x30006D1, 0);
	Check("command: the low word alone", value == 1);
	value = 7;
	CampaignEndScoreClass::Dialog_Proc(&dialogWindow, 0x111, 0x6D2, 0);
	CampaignEndScoreClass::Dialog_Proc(&dialogWindow, 0x111, 0x16D0, 0);
	Check("command: other controls store nothing", value == 7);
	Answer = 0;

	// 0x497: 0x4D7 posted to control 0x72B with the dialog.
	Platform_PostedMessages().clear();
	Check("0x497: answers 0", CampaignEndScoreClass::Dialog_Proc(&dialogWindow, 0x497, 0, 0) == 0);
	std::vector<Platform_PostedMessage> const & posted = Platform_PostedMessages();
	Check("0x497: 0x4D7 posted to 0x72B", posted.size() == 1 && posted[0].Window == Item(0x72B) && posted[0].Id == 0x4D7
		&& posted[0].WParam == 0 && posted[0].LParam == static_cast<long>(reinterpret_cast<std::intptr_t>(&dialogWindow)));
	Platform_PostedMessages().clear();

	Log.clear();
	Check("0x4D8: answers 0", CampaignEndScoreClass::Dialog_Proc(&dialogWindow, 0x4D8, 0, 0) == 0);
	CampaignEndScoreClass::Dialog_Proc(&dialogWindow, 0x4D8, 1, 0);
	Check("0x4D8: 0x4D5 with 0x1D to 0x72B for wParam 0 only", Log == std::vector<std::string>{"72B 4D5 0 1D"});
	Log.clear();
	Check("0x4EC: answers 0", CampaignEndScoreClass::Dialog_Proc(&dialogWindow, 0x4EC, 0, 0) == 0);
	Check("0x4EC: 0x4D3 to 0x72B", Log == std::vector<std::string>{"72B 4D3 0 0"});

	Log.clear();
	Check("0x4ED: answers 0", CampaignEndScoreClass::Dialog_Proc(&dialogWindow, 0x4ED, 0, 0) == 0);
	Check("0x4ED: the frame drawn, then hidden", Log == std::vector<std::string>{"frame", "show -1 0"});
	OwnerDrawDialogElement * const element = OwnerDraw::Dialogs.Find(&dialogWindow);
	Check("0x4ED: the dialog needs its control image", element != nullptr && element->NeedsControlImage == 1);

	Log.clear();
	Check("other messages: 0", CampaignEndScoreClass::Dialog_Proc(&dialogWindow, 0x113, 1, 0) == 0
		&& CampaignEndScoreClass::Dialog_Proc(&dialogWindow, 0x2, 0, 0) == 0
		&& CampaignEndScoreClass::Dialog_Proc(&dialogWindow, 0x4D9, 0, 0) == 0);
	Check("other messages: nothing told", Log.empty());
}

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass;
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	Game::hWnd = &gameWindow;
	static RectangleStruct none{0, 0, 0, 0};
	OwnerDraw::MainScreenRect = &none;
	OwnerDraw::SideTopRect = &none;
	OwnerDraw::ButtonBackgroundRect = &none;
	OwnerDraw::SmallButtonAnimRect = &none;
	OwnerDraw::SideBottomRect = &none;
	OwnerDraw::LowerScreenRect = &none;
	OwnerDraw::ButtonBackgroundCount = 0;
	OwnerDraw::FrameLoaded = true;
	Target hidden;
	Surface * const savedHidden = DSurface::Hidden;
	DSurface::Hidden = &hidden;
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	Platform::SystemMetricsHandler = [](int index) { return index == 0x10 ? 640 : 480; };
	W20wStrings::Scope strings({
		{"GUI:CampaignLabel", u"Campaign %d"},
		{"TXT_DIFFICULTY_EASY", u"Easy"},
		{"TXT_DIFFICULTY_MEDIUM", u"Medium"},
		{"TXT_DIFFICULTY_BRUTAL", u"Brutal"},
		{"GUI:DifficultyString", u"Level %s"},
		{"GUI:Blank", u"-"},
		{"TXT_TIME_FORMAT_HOURS", u"%d:%02d:%02d"},
	});
	// Two schemes (never deleted): hue, saturation and value.
	ColorScheme & red = *new ColorScheme();
	red.BaseColor = ColorStruct{10, 200, 220};
	ColorScheme & blue = *new ColorScheme();
	blue.BaseColor = ColorStruct{170, 120, 90};
	Install();

	TestInit(red, blue);
	TestCommands();

	DSurface::Hidden = savedHidden;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
