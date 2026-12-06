// CampaignScoreClass::Dialog_Proc (?) (0x46DFD0; wave 27b, batch 08): the
// mission score and next-mission setup dialog (0xBC6), called directly.
// Expected values by hand from the disassembly (the control table at
// 0x81B1EC, six words a line, read from the executable's image). After
// UI::StandardWndProc (its answer when not 0) and GetWindowLongA (8):
// - WM_DESTROY: no preview to delete; KillTimer (dialog, 1).
// - WM_INITDIALOG: Config.MapDescription to 0x77E; 0x89E050 / 60 seconds
//   as h:mm:ss (TXT_TIME_FORMAT_HOURS) to 0x3EA; the eight accept marks set
//   (0x01010101 twice), then cleared for each row holding a player
//   (0x5E93F0); for each of ScoreCount lines (Lines 0x89DF80): its colour
//   (scheme BaseColor through 0x517440, R | G << 8 | B << 16); the name,
//   Kills, Lost, Built and Score to the line's controls (text 0x4B2, then
//   the colour 0x498); then the rows searched for a node named as the line
//   (wcscmp): found, TXT_WAITING to the status control (word 5); not found,
//   the mark at the row index 8 (the byte 0x89E008) tested: clear,
//   TXT_ABORTED to the status and 0x6D1 disabled; the colour to the status
//   either way. The slider 0x732 enabled for the host only (0x5E8760); the
//   mode's name (0x5E2EF0, none here); without the next mission's flag
//   (0x89E05D) the top panel animation off; 0x89E05C cleared.
// - WM_COMMAND 0x5C0: the answer word 2, 0x89E04C cleared; in a LAN or
//   Internet game (3, 4) a zeroed packet of command 0x24 with the first
//   node's narrowed name sent, 0x2F bytes acknowledged, to every node from
//   the second (the count read each round); the procedure answers 1.
// - WM_COMMAND 0x6D1: EnableOwnRow (0x46DD70, dialog, 0); not accepted
//   yet: TXT_READY to the status of the first line named as the first node
//   (lines up to ScoreCount), 0x6D1 disabled, 0x89E05C set; accepted:
//   TXT_WAITING there, GUI:Continue to 0x6D1, 0x5C0 enabled, 0x89E05C
//   cleared; either way the answer word 1 and InvalidateRect (dialog, null,
//   0); answers 0.
// - WM_TIMER 1: a packet of command 0xD to the others as above. WM_TIMER
//   0: KillTimer (dialog, 0), 0x89E0A0 cleared; without a move noted
//   (0x89E0A1) nothing more; with one, the options sent (0x46D4A0) and the
//   players' marks cleared; without a dialog (UI::FindDialog 0xBC6 finds
//   none here) no rows shown.
// - WM_HSCROLL of 0x732 only: the slider's position (0x400) taken as the
//   difficulty unless this is its first scroll (0x89E0A2 then set); while
//   the delay runs (0x89E0A0) the move noted (0x89E0A1) and nothing more;
//   else the options sent, the marks cleared, the rows (none without a
//   dialog), SetTimer (dialog, 0, 500) and 0x89E0A0 set.
// - 0x4ED: Draw_Dialog_Frame (null, shown), SetNeedsControlImage (the
//   dialog, 1), ShowWindow (SW_HIDE).
// Not run here: the combos' notifications (0x510, 0x522, 0x6A1 .. 0x6A4),
// the chat box (0x540), 0x497 and the rows shown again (the setup
// dialog's controls, tests/w19n_coopoptions_test's area).
// VERIFIES 0x46DFD0
#include "runtime/fixes.h"
#include "w24m_g1_standins.h"
#include "w24u_b_standins.h"
#include "coopcamp/campscore.h"
#include "coopcamp/coopcampdialog.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "platform/com.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wintimer.h"
#include "rules/rulesclass.h"
#include "runtime/color.h"
#include "scenario/scenarioclass.h"
#include "session/globalpackettype.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/netshare.h"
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
std::intptr_t SliderPosition = 0;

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

// A global channel that records what it is asked to send.
struct Channel : IPXGlobalConnClass
{
	struct Sent
	{
		std::vector<unsigned char> Bytes;
		IPXAddressClass Address;
		int Ack;
	};
	int Send_Packet(void const * buf, int buflen, IPXAddressClass const * address, int ack_req, unsigned short,
		int) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buf);
		Packets.push_back(Sent{std::vector<unsigned char>(bytes, bytes + buflen), *address, ack_req});
		return 1;
	}
	std::vector<Sent> Packets;
};

void Install()
{
	Platform::DialogItemHandler = [](void *, int id) -> void * { return Item(id); };
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam) -> std::intptr_t {
		if (window == &dialogWindow) {
			return 0;
		}
		std::string const id = Hex(Id(window));
		if (message == 0x4B2) {
			Note(id + " 4B2 " + Narrow(reinterpret_cast<char16_t const *>(lParam)));
		} else if (message == 0x498) {
			Note(id + " 498 " + Hex(lParam));
		} else {
			Note(id + " " + Hex(message) + " " + Hex(static_cast<long long>(wParam)) + " " + Hex(lParam));
		}
		return message == 0x400 ? SliderPosition : 0;
	};
	Platform::WindowLongHandler = [](void * window, int index) -> std::intptr_t {
		return window == &dialogWindow && index == 8 ? Answer : 0;
	};
	Platform::ShowWindowHandler = [](void * window, int command) {
		Note("show " + std::to_string(Id(window)) + " " + std::to_string(command));
		return 0;
	};
	Platform::EnableWindowHandler = [](void * window, int enable) {
		Note("enable " + Hex(Id(window)) + " " + std::to_string(enable));
		return 0;
	};
	Platform::InvalidateRectHandler = [](void * window, void const * rect, int erase) {
		Note("invalidate " + std::to_string(Id(window)) + " " + (rect == nullptr ? "all" : "rect") + " "
			+ std::to_string(erase));
		return 1;
	};
}

long long Colour(ColorScheme const & scheme)
{
	HsvColor const hsv{scheme.BaseColor.R, scheme.BaseColor.G, scheme.BaseColor.B};
	ColorStruct rgb{};
	hsv.ToRgb(&rgb);
	return static_cast<long long>(rgb.R) | static_cast<long long>(rgb.G) << 8 | static_cast<long long>(rgb.B) << 16;
}

void Wide(WideChar * out, char16_t const * text)
{
	int i = 0;
	for (; text[i] != 0; ++i) {
		out[i] = text[i];
	}
	out[i] = 0;
}

CampaignScoreType Lines[2] = {};
NodeNameType Me = {};
NodeNameType Bob = {};
NodeNameType Closed = {};

void Fill(CampaignScoreType & line, char16_t const * name, int color, int kills, int lost, int built, int score)
{
	Wide(line.Name, name);
	line.Color = color;
	line.Kills[0] = kills;
	line.Lost[0] = lost;
	line.Built[0] = built;
	line.Score[0] = score;
}

std::vector<std::string> Told(int id, std::string const & text, long long colour)
{
	return {Hex(id) + " 4B2 " + text, Hex(id) + " 498 " + Hex(colour)};
}

void Append(std::vector<std::string> & to, std::vector<std::string> const & part)
{
	to.insert(to.end(), part.begin(), part.end());
}

std::vector<std::string> Line(int const (&ids)[5], CampaignScoreType const & line, long long colour)
{
	std::vector<std::string> out;
	Append(out, Told(ids[0], Narrow(line.Name), colour));
	Append(out, Told(ids[1], std::to_string(line.Kills[0]), colour));
	Append(out, Told(ids[2], std::to_string(line.Lost[0]), colour));
	Append(out, Told(ids[3], std::to_string(line.Built[0]), colour));
	Append(out, Told(ids[4], std::to_string(line.Score[0]), colour));
	return out;
}

void Show_Diff(std::vector<std::string> const & got, std::vector<std::string> const & expected)
{
	for (std::size_t i = 0; i < got.size() || i < expected.size(); ++i) {
		std::string const g = i < got.size() ? got[i] : "<none>";
		std::string const e = i < expected.size() ? expected[i] : "<none>";
		if (g != e) {
			std::printf("  at %zu: got '%s', expected '%s'\n", i, g.c_str(), e.c_str());
			return;
		}
	}
}

void TestInit(ColorScheme & red, ColorScheme & blue)
{
	SessionClass & session = SessionClass::Instance;
	Wide(reinterpret_cast<WideChar *>(session.Config.MapDescription), u"Map Two");
	CampaignScoreClass::unknown_89E050 = 60 * 3725 + 30; // 1:02:05
	CampaignScoreClass::unknown_89E05D = false;
	CampaignScoreClass::unknown_89E05C = true;
	Fill(Lines[0], u"Anna", red.ArrayIndex - 1, 11, 12, 13, 1400);
	Fill(Lines[1], u"Cyd", blue.ArrayIndex - 1, 21, 22, 23, 900);
	CampaignScoreClass::Lines[0] = &Lines[0];
	CampaignScoreClass::Lines[1] = &Lines[1];
	session.ScoreCount = 2;
	CampaignEndScoreClass::unknown_89E008 = 0x100; // the byte after the marks: clear
	std::memset(CoopCampaignDialog::Accepted, 0, sizeof(CoopCampaignDialog::Accepted));
	long long const r = Colour(red);
	long long const b = Colour(blue);
	int const line0[5] = {0x781, 0x783, 0x785, 0x787, 0x789};
	int const line1[5] = {0x782, 0x784, 0x786, 0x788, 0x78A};

	std::vector<std::string> expected = {"77E 4B2 Map Two", "3EA 4B2 1:02:05"};
	Append(expected, Line(line0, Lines[0], r));
	Append(expected, {"70A 4B2 Waiting", "70A 498 " + Hex(r)}); // Anna is row 0's node
	Append(expected, Line(line1, Lines[1], b));
	Append(expected, {"70B 4B2 Aborted", "enable 6D1 0", "70B 498 " + Hex(b)}); // no row is Cyd's
	Log.clear();
	Check("init: answers 0", CampaignScoreClass::Dialog_Proc(&dialogWindow, 0x110, 0, 0) == 0);
	Check("init: the time, the lines and their statuses", Log == expected);
	if (Log != expected) {
		Show_Diff(Log, expected);
	}
	bool const marks[8] = {false, false, true, true, true, true, true, true};
	Check("init: the marks set, the players' cleared", std::memcmp(CoopCampaignDialog::Accepted, marks, 8) == 0);
	Check("init: this player's mark cleared", !CampaignScoreClass::unknown_89E05C);

	// The byte after the marks set: no status text for Cyd's line.
	CampaignEndScoreClass::unknown_89E008 = 0x201;
	Log.clear();
	CampaignScoreClass::Dialog_Proc(&dialogWindow, 0x110, 0, 0);
	std::vector<std::string> marked = {"77E 4B2 Map Two", "3EA 4B2 1:02:05"};
	Append(marked, Line(line0, Lines[0], r));
	Append(marked, {"70A 4B2 Waiting", "70A 498 " + Hex(r)});
	Append(marked, Line(line1, Lines[1], b));
	if constexpr (Fixes::Enabled) {
		// Fixed (CoopScoreInitMarkPastRows): a line whose player has no
		// row reads as not accepted.
		Append(marked, {"70B 4B2 Aborted", "enable 6D1 0", "70B 498 " + Hex(b)});
	} else {
		Append(marked, {"70B 498 " + Hex(b)});
	}
	Check("init: the mark past the rows set, only the colour", Log == marked);
	if (Log != marked) {
		Show_Diff(Log, marked);
	}
	CampaignEndScoreClass::unknown_89E008 = 0;

	// The host: the slider enabled after the lines.
	Wide(Game::NetworkText, u"Anna");
	session.ScoreCount = 0;
	Log.clear();
	CampaignScoreClass::Dialog_Proc(&dialogWindow, 0x110, 0, 0);
	Check("init: the host's slider enabled", Log == std::vector<std::string>{"77E 4B2 Map Two", "3EA 4B2 1:02:05",
		"enable 732 1"});
	Wide(Game::NetworkText, u"Boris");
	session.ScoreCount = 2;
}

// The packets of `command` sent to the second node, 0x2F bytes.
bool Sent_To_Others(Channel & channel, int command)
{
	if (channel.Packets.size() != 1) {
		return false;
	}
	Channel::Sent const & sent = channel.Packets[0];
	int word = 0;
	std::memcpy(&word, sent.Bytes.data(), 4);
	return sent.Bytes.size() == 0x2F && sent.Ack == 1 && sent.Address.NodeAddress[0] == 0x42 && word == command
		&& std::strcmp(reinterpret_cast<char const *>(&sent.Bytes[4]), "Anna") == 0;
}

void TestLeave(Channel & channel)
{
	SessionClass & session = SessionClass::Instance;
	int value = 0;
	Answer = reinterpret_cast<std::intptr_t>(&value);
	CampaignScoreClass::unknown_89E04C = true;
	session.GameMode = 3;
	channel.Packets.clear();
	Check("leave: answers 1", CampaignScoreClass::Dialog_Proc(&dialogWindow, 0x111, 0x5C0, 0) == 1);
	Check("leave: the answer 2, the flag cleared", value == 2 && !CampaignScoreClass::unknown_89E04C);
	Check("leave: 0x24 to the others, 0x2F bytes", Sent_To_Others(channel, 0x24));
	session.GameMode = 0;
	value = 0;
	CampaignScoreClass::unknown_89E04C = true;
	channel.Packets.clear();
	Check("leave, not a network game: answers 1", CampaignScoreClass::Dialog_Proc(&dialogWindow, 0x111, 0x105C0, 0) == 1);
	Check("leave, not a network game: nothing sent", value == 2 && !CampaignScoreClass::unknown_89E04C
		&& channel.Packets.empty());
	session.GameMode = 3;
	Answer = 0;
}

void TestAccept()
{
	int value = 0;
	Answer = reinterpret_cast<std::intptr_t>(&value);
	CampaignScoreClass::unknown_89E05C = false;
	CampaignScoreClass::DifficultyMoved = false;
	// What EnableOwnRow (0x46DD70, verified elsewhere) does on its own.
	Log.clear();
	CoopCampaignDialog::EnableOwnRow(&dialogWindow, 0);
	std::vector<std::string> const own = Log;

	std::vector<std::string> expected = own;
	Append(expected, {"70A 4B2 Ready", "enable 6D1 0", "invalidate -1 all 0"});
	Log.clear();
	Check("accept: answers 0", CampaignScoreClass::Dialog_Proc(&dialogWindow, 0x111, 0x6D1, 0) == 0);
	Check("accept: ready, the button off, repainted", Log == expected);
	if (Log != expected) {
		Show_Diff(Log, expected);
	}
	Check("accept: the answer 1, marked", value == 1 && CampaignScoreClass::unknown_89E05C);

	value = 0;
	expected = own;
	Append(expected, {"70A 4B2 Waiting", "6D1 4B2 Continue", "enable 5C0 1", "invalidate -1 all 0"});
	Log.clear();
	Check("unaccept: answers 0", CampaignScoreClass::Dialog_Proc(&dialogWindow, 0x111, 0x6D1, 0) == 0);
	Check("unaccept: waiting, Continue, leave on, repainted", Log == expected);
	if (Log != expected) {
		Show_Diff(Log, expected);
	}
	Check("unaccept: the answer 1, unmarked", value == 1 && !CampaignScoreClass::unknown_89E05C);

	// This player on the second line: its status control.
	Wide(Lines[1].Name, u"Anna");
	Wide(Lines[0].Name, u"Zed");
	Log.clear();
	CampaignScoreClass::Dialog_Proc(&dialogWindow, 0x111, 0x6D1, 0);
	Check("accept: the line named as the first node", Log.size() == own.size() + 3 && Log[own.size()] == "70B 4B2 Ready");
	CampaignScoreClass::unknown_89E05C = false;
	Wide(Lines[0].Name, u"Anna");
	Wide(Lines[1].Name, u"Cyd");
	Answer = 0;
}

void TestTimerAndSlider(Channel & channel)
{
	// Timer 1: 0xD to the others.
	channel.Packets.clear();
	Log.clear();
	Check("timer 1: answers 0", CampaignScoreClass::Dialog_Proc(&dialogWindow, 0x113, 1, 0) == 0);
	Check("timer 1: 0xD to the others", Sent_To_Others(channel, 0xD) && Log.empty());

	// Timer 0 with no move noted: the timer killed, the delay over.
	Platform::Timer_Set(&dialogWindow, 0, 500);
	CampaignScoreClass::DifficultyTimerSet = true;
	CampaignScoreClass::DifficultyMoved = false;
	channel.Packets.clear();
	Check("timer 0: answers 0", CampaignScoreClass::Dialog_Proc(&dialogWindow, 0x113, 0, 0) == 0);
	Check("timer 0: killed, the delay over, nothing sent", !Platform::Timer_Running && !CampaignScoreClass::DifficultyTimerSet
		&& channel.Packets.empty());

	// Another control's scroll: nothing.
	CampaignScoreClass::DifficultySliderSeen = false;
	Log.clear();
	Check("scroll elsewhere: 0", CampaignScoreClass::Dialog_Proc(&dialogWindow, 0x114, 0, reinterpret_cast<std::intptr_t>(Item(0x733))) == 0);
	Check("scroll elsewhere: nothing", Log.empty() && !CampaignScoreClass::DifficultySliderSeen);

	// The first scroll while the delay runs: seen, the move noted, no
	// position read.
	CampaignScoreClass::DifficultyTimerSet = true;
	GameOptionsClass::Instance.CampDifficulty = 1;
	SliderPosition = 2;
	std::intptr_t const slider = reinterpret_cast<std::intptr_t>(Item(0x732));
	Log.clear();
	CampaignScoreClass::Dialog_Proc(&dialogWindow, 0x114, 5, slider);
	Check("first scroll: seen, moved, the difficulty kept", CampaignScoreClass::DifficultySliderSeen
		&& CampaignScoreClass::DifficultyMoved && GameOptionsClass::Instance.CampDifficulty == 1 && Log.empty());
	// The next: the position read.
	CampaignScoreClass::DifficultyMoved = false;
	CampaignScoreClass::Dialog_Proc(&dialogWindow, 0x114, 5, slider);
	Check("next scroll: the position taken", GameOptionsClass::Instance.CampDifficulty == 2
		&& Log == std::vector<std::string>{"732 400 0 0"} && CampaignScoreClass::DifficultyMoved);

	// The delay over, no dialog: the marks cleared, the delay started.
	CampaignScoreClass::DifficultyTimerSet = false;
	CampaignScoreClass::DifficultyMoved = false;
	std::memset(CoopCampaignDialog::Accepted, 1, sizeof(CoopCampaignDialog::Accepted));
	SliderPosition = 0;
	Check("scroll: answers 0", CampaignScoreClass::Dialog_Proc(nullptr, 0x114, 5, slider) == 0);
	bool const marks[8] = {false, false, true, true, true, true, true, true};
	Check("scroll: the players' marks cleared", std::memcmp(CoopCampaignDialog::Accepted, marks, 8) == 0);
	Check("scroll: the 500 ms delay on timer 0", Platform::Timer_Running && Platform::Timer_Window == nullptr
		&& Platform::Timer_ID == 0 && Platform::Timer_Delay == 500 && CampaignScoreClass::DifficultyTimerSet
		&& !CampaignScoreClass::DifficultyMoved && GameOptionsClass::Instance.CampDifficulty == 0);

	// The delay over with a move noted: the marks cleared again.
	CampaignScoreClass::DifficultyMoved = true;
	std::memset(CoopCampaignDialog::Accepted, 1, sizeof(CoopCampaignDialog::Accepted));
	Check("timer 0, moved: answers 0", CampaignScoreClass::Dialog_Proc(nullptr, 0x113, 0, 0) == 0);
	Check("timer 0, moved: killed, the marks cleared, the move kept", !Platform::Timer_Running
		&& !CampaignScoreClass::DifficultyTimerSet && CampaignScoreClass::DifficultyMoved
		&& std::memcmp(CoopCampaignDialog::Accepted, marks, 8) == 0);
	CampaignScoreClass::DifficultyMoved = false;
}

void TestOthers()
{
	Platform::Timer_Set(&dialogWindow, 1, 20000);
	Log.clear();
	Check("destroy: answers 0", CampaignScoreClass::Dialog_Proc(&dialogWindow, 0x2, 0, 0) == 0);
	Check("destroy: timer 1 killed", !Platform::Timer_Running);

	Log.clear();
	Check("0x4ED: answers 0", CampaignScoreClass::Dialog_Proc(&dialogWindow, 0x4ED, 0, 0) == 0);
	Check("0x4ED: the frame drawn, then hidden", Log == std::vector<std::string>{"frame", "show -1 0"});
	OwnerDrawDialogElement * const element = OwnerDraw::Dialogs.Find(&dialogWindow);
	Check("0x4ED: the dialog needs its control image", element != nullptr && element->NeedsControlImage == 1);

	Log.clear();
	Check("other messages: 0", CampaignScoreClass::Dialog_Proc(&dialogWindow, 0x4D8, 0, 0) == 0
		&& CampaignScoreClass::Dialog_Proc(&dialogWindow, 0x111, 0x6D0, 0) == 0
		&& CampaignScoreClass::Dialog_Proc(&dialogWindow, 0x113, 2, 0) == 0);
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
		{"TXT_TIME_FORMAT_HOURS", u"%d:%02d:%02d"},
		{"TXT_WAITING", u"Waiting"},
		{"TXT_ABORTED", u"Aborted"},
		{"TXT_READY", u"Ready"},
		{"GUI:Continue", u"Continue"},
	});
	ColorScheme & red = *new ColorScheme();
	red.BaseColor = ColorStruct{10, 200, 220};
	ColorScheme & blue = *new ColorScheme();
	blue.BaseColor = ColorStruct{170, 120, 90};

	// This computer's node (Anna) and another player's (Bob), rows 0 and 1.
	SessionClass & session = SessionClass::Instance;
	Wide(Me.Name, u"Anna");
	Wide(Bob.Name, u"Boris");
	Bob.Address[4] = 0x42;
	NodeNameType::Array.Clear();
	NodeNameType::Array.AddItem(&Me);
	NodeNameType::Array.AddItem(&Bob);
	session.PlayerRowNodes[0] = &Me;
	session.PlayerRowNodes[1] = &Bob;
	// The other rows closed (the executable compares every row's name, so
	// none may be empty when a line's player has no row).
	Wide(Closed.Name, u"Closed");
	NetShare::ClosedSlot = &Closed;
	for (int row = 2; row < 8; ++row) {
		session.PlayerRowNodes[row] = &Closed;
	}
	std::strcpy(session.Handle, "Anna");
	Wide(Game::NetworkText, u"Boris"); // a guest
	session.GameMode = 3;
	IPXManagerClass & ipx = IPXManagerClass::Instance;
	static Channel channel;
	ipx.IPXStatus = 1;
	ipx.Listening = 1;
	ipx.GlobalChannel = &channel;
	Install();

	TestInit(red, blue);
	TestLeave(channel);
	TestAccept();
	TestTimerAndSlider(channel);
	TestOthers();

	ipx.GlobalChannel = nullptr;
	ipx.IPXStatus = 0;
	ipx.Listening = 0;
	NodeNameType::Array.Clear();
	for (NodeNameType *& row : session.PlayerRowNodes) {
		row = nullptr;
	}
	NetShare::ClosedSlot = nullptr;
	DSurface::Hidden = savedHidden;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
