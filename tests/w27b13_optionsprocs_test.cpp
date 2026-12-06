// The in-game options dialog's and the leave dialog's procedures (wave 27,
// batch b13), called directly with the dialog's controls, value and
// timers stood in. Expected values by hand from the disassembly:
// - 0x4F11B0 GameOptionsDialog::Procedure: UI::StandardWndProc (0x622B50)
//   first, its non-zero answer returned. 0x497: Set_Controls (0x4F1720),
//   0. WM_HSCROLL (0x114) with TB_THUMBTRACK (low word 5): the bar in
//   lParam compared with item 0x529 (speed), then 0x3EF (connection); the
//   label from 0x822730[position] or 0x823FD4[position] (the high word),
//   then item 0x671 or 0x672, which (when there is one) gets 0x4B2 with
//   the label's text. WM_COMMAND (0x111): the value (GetWindowLong 8) read
//   and the two timers made on the first one; nothing for a high word;
//   0x3EC stores 0x3EC; 0x51E hides the dialog (ShowWindow 0), runs the
//   load dialog (0x5587F0) and stores 0x51E when it loaded, else shows the
//   dialog again (ShowWindow 5, UpdateWindow); 0x51F in a game mode other
//   than 0 and 5 queues a SaveGame (0x1D) event of the player's house and
//   stores 0x51F, else hides the dialog, formats L"%s" (0x8240B4) of the
//   scenario's UINameLoaded (+0x13DA, mode 0) or Name (+0x1360), runs the
//   save dialog with it (0x558810), Set_Controls, shows it again; 0x520
//   the same with the delete dialog (0x558840) and no text; 0x521 sets
//   SpecialDialog (0xA8EDA0) to 5 and stores 1; 0x522 sets it to 2 for
//   mode 4 with a tournament (0xB779C4), else 3, and stores 2; 0x675 and
//   0x686 in mode 4 for a player (not MultiplayerObserver) read slider
//   0x3EF (TBM_GETPOS 0x400): 3 - its position against LatencyFudge
//   (0xA8DB9C), when it differs and the latency timer (0xA8EE40) has run
//   out (0x4F1B20) the timer restarts with 900 (0x4F1B00) and a
//   LatencyFudge (0x24) event of the player's house with the value is
//   queued (0x4C6720, 0x4F1AA0); then slider 0x529: 6 - its position
//   against GameSpeed (0xA8EB60), the same with the speed timer
//   (0xA8EE30) and a GameSpeed (0xD) event; then (any mode) 1 stored.
//   Every path answers 0.
// - 0x4F18B0 AbortDialog::Procedure: StandardWndProc first. 0x497: item
//   0x6C9 gets "GUI:Leave", LeaveAnswer (0xA8EE7C) 2; item 0x712,
//   OtherAnswer (0xA8EE80) 0; mode 0: "GUI:Restart", 5; mode 5: hidden;
//   modes 3 and 4: the houses that are human (+0x1EC) and not defeated
//   (+0x1F5) counted, two or more with the player not defeated:
//   LeaveAnswer 3, "GUI:Observe", 4, else hidden; other modes: neither;
//   then each button's tooltip variant (0x603E40) set to its answer.
//   WM_COMMAND: the value read; a high word: nothing; 0x6C9 stores
//   LeaveAnswer, 0x712 OtherAnswer, 1 and 0x686 store 1, others nothing.
//   Answers 0.
// Label texts come from the executable's tables (read out of 0x822730,
// 0x823FD4); the string table has no labels, so each text is
// "MISSING:'label'". The test runs in its own w27b13_optionsprocs.d (the
// load options look for "*.SAV" there and find none).
// VERIFIES 0x4F11B0
// VERIFIES 0x4F18B0
#include "event/eventclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "house/houseclass.h"
#include "platform/disk.h"
#include "platform/time.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/dictionary.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/stringtable.h"
#include "ui/abortdialog.h"
#include "ui/gameoptionsdialog.h"
#include "ui/ownerdraw.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cstdint>
#include <cstdio>
#include <map>
#include <set>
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

using Log = std::vector<std::string>;
Log events;

char Dialog = 0;

void * Item(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x20000 + id));
}

std::string Hex(long value)
{
	char buffer[32];
	std::snprintf(buffer, sizeof buffer, "0x%lx", value);
	return buffer;
}

std::string NameOf(void * window)
{
	if (window == &Dialog) {
		return "dialog";
	}
	if (window == nullptr) {
		return "null";
	}
	return Hex(static_cast<long>(reinterpret_cast<std::uintptr_t>(window) - 0x20000));
}

std::string Narrow(std::intptr_t text)
{
	std::string out;
	for (WideChar const * at = reinterpret_cast<WideChar const *>(text); *at != 0; ++at) {
		out += static_cast<char>(*at);
	}
	return out;
}

// The controls the log follows (the load options' own controls are not
// logged; the save dialog's text box, 0x526, is captured).
std::set<int> const Logged{0x3EF, 0x529, 0x671, 0x672, 0x6C9, 0x712, 0x51E, 0x520};
std::set<int> Missing;          // items GetDlgItem answers null for
std::map<int, int> Positions;   // TBM_GETPOS answers
std::intptr_t Value = 0;        // the dialog's value (DWL_USER)
std::string Description;        // what the save dialog was given
unsigned Clock = 16000;         // timeGetTime, milliseconds

bool IsLogged(void * window)
{
	if (window == &Dialog) {
		return true;
	}
	int const id = static_cast<int>(reinterpret_cast<std::uintptr_t>(window) - 0x20000);
	return Logged.count(id) != 0;
}

void Install()
{
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		if (dialog == &Dialog) {
			events.push_back("item " + Hex(id));
		}
		return Missing.count(id) != 0 ? nullptr : Item(id);
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam,
								   std::intptr_t lParam) -> std::intptr_t {
		if (window == Item(0x526) && message == 0x4B2) {
			Description = Narrow(lParam);
		}
		if (!IsLogged(window)) {
			return 0;
		}
		if (message == 0x4B2) {
			events.push_back("text " + NameOf(window) + " " + Narrow(lParam));
			return 0;
		}
		events.push_back("send " + NameOf(window) + " " + Hex(message) + " " + Hex(static_cast<long>(wParam)) + " "
			+ Hex(static_cast<long>(lParam)));
		if (message == 0x400) { // TBM_GETPOS
			int const id = static_cast<int>(reinterpret_cast<std::uintptr_t>(window) - 0x20000);
			return Positions[id];
		}
		return 0;
	};
	Platform::WindowLongHandler = [](void * window, int index) -> std::intptr_t {
		events.push_back("value " + NameOf(window) + " " + Hex(index));
		return window == &Dialog && index == 8 ? Value : 0;
	};
	Platform::ShowWindowHandler = [](void * window, int command) {
		events.push_back("show " + NameOf(window) + " " + Hex(command));
		return 0;
	};
	Platform::UpdateWindowHandler = [](void * window) {
		events.push_back("update " + NameOf(window));
		return 1;
	};
	Platform::EnableWindowHandler = [](void * window, int enable) {
		events.push_back("enable " + NameOf(window) + " " + Hex(enable));
		return 0;
	};
	TimeGetTimeHandler = [] { return Clock; };
	// The disk: 0x1000 clusters of 8 sectors of 512 bytes (16 MB), more
	// than the save dialog's 0x800 KB.
	Platform::DiskFreeSpaceExFound = false;
	Platform::DiskFreeSpaceHandler = [](char const *, unsigned * sectors, unsigned * bytes, unsigned * free,
										 unsigned * total) {
		*sectors = 8;
		*bytes = 512;
		*free = 0x1000;
		*total = 0x1000;
		return true;
	};
}

void Remove()
{
	Platform::DialogItemHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	Platform::WindowLongHandler = nullptr;
	Platform::ShowWindowHandler = nullptr;
	Platform::UpdateWindowHandler = nullptr;
	Platform::EnableWindowHandler = nullptr;
	Platform::DiskFreeSpaceHandler = nullptr;
	TimeGetTimeHandler = nullptr;
}

bool Same(Log const & expected)
{
	bool const ok = events == expected;
	if (!ok) {
		std::printf("  log:");
		for (std::string const & line : events) {
			std::printf(" [%s]", line.c_str());
		}
		std::printf("\n");
	}
	events.clear();
	return ok;
}

struct Queued
{
	EventType Type;
	int House;
	int Word;
	bool operator==(Queued const & other) const
	{
		return Type == other.Type && House == other.House && Word == other.Word;
	}
};

// The events queued since the last call (OutList emptied).
std::vector<Queued> Taken()
{
	std::vector<Queued> found;
	EventQueue<128> & list = EventClass::OutList;
	for (int i = 0; i < list.Count; ++i) {
		EventClass const & event = list[(list.Head + i) & 127];
		// The one-word kinds' word (+0x07); none for the others.
		bool const word = event.Type == EventType::GameSpeed || event.Type == EventType::LatencyFudge;
		found.push_back({event.Type, event.HouseIndex, word ? event.GameSpeed.GameSpeed : 0});
	}
	list.Count = 0;
	list.Head = 0;
	list.Tail = 0;
	return found;
}

std::intptr_t Options(unsigned message, std::uintptr_t wParam, std::intptr_t lParam = 0)
{
	return GameOptionsDialog::Procedure(&Dialog, message, wParam, lParam);
}

std::intptr_t Leave(unsigned message, std::uintptr_t wParam = 0)
{
	return AbortDialog::Procedure(&Dialog, message, wParam, 0);
}

std::uintptr_t Thumb(unsigned position, unsigned code = 5)
{
	return (static_cast<std::uintptr_t>(position) << 16) | code;
}

std::intptr_t Bar(int id)
{
	return reinterpret_cast<std::intptr_t>(Item(id));
}

void TestOptionsMessages()
{
	SessionClass & session = SessionClass::Instance;
	// The standard procedure's answer first (WM_ERASEBKGND answers 1).
	Check("options: the standard answer", Options(0x14, 0) == 1 && Same({}));
	Check("options: another message, 0", Options(0x200, 0) == 0 && Same({}));

	// 0x497: Set_Controls (after the standard procedure's 0x4A9).
	session.GameMode = 4;
	session.MultiplayerObserver = 0;
	Game::Network::LatencyFudge = 1;
	GameOptionsClass::Instance.GameSpeed = 2;
	Check("options 0x497: the sliders set", Options(0x497, 0) == 0 && Same({
		"send dialog 0x4a9 " + Hex(static_cast<long>(reinterpret_cast<std::uintptr_t>(&Dialog))) + " 0x1",
		"item 0x3ef", "send 0x3ef 0x406 0x1 0x30000", "send 0x3ef 0x405 0x1 0x2",
		"item 0x529", "send 0x529 0x406 0x1 0x60000", "send 0x529 0x405 0x1 0x4"}));
	session.GameMode = 0;
	Check("options 0x497: campaign, the load buttons", Options(0x497, 0) == 0 && Same({
		"send dialog 0x4a9 " + Hex(static_cast<long>(reinterpret_cast<std::uintptr_t>(&Dialog))) + " 0x1",
		"item 0x51e", "enable 0x51e 0x0", "item 0x520", "enable 0x520 0x0"}));

	// WM_HSCROLL.
	char const * const speeds[] = {"TXT_SLOWEST", "TXT_SLOWER", "TXT_SLOW", "TXT_MEDIUM", "TXT_FAST", "TXT_FASTER",
		"TXT_FASTEST"};
	for (unsigned position = 0; position < 7; ++position) {
		Check("scroll: the speed label", Options(0x114, Thumb(position), Bar(0x529)) == 0
			&& Same({"item 0x529", "item 0x671", std::string("text 0x671 MISSING:'") + speeds[position] + "'"}));
	}
	char const * const connections[] = {"TXT_WORST_CONNECTION", "TXT_POOR_CONNECTION", "TXT_GOOD_CONNECTION",
		"TXT_BEST_CONNECTION"};
	for (unsigned position = 0; position < 4; ++position) {
		Check("scroll: the connection label", Options(0x114, Thumb(position), Bar(0x3EF)) == 0
			&& Same({"item 0x529", "item 0x3ef", "item 0x672",
				std::string("text 0x672 MISSING:'") + connections[position] + "'"}));
	}
	Check("scroll: not a thumb track, nothing asked", Options(0x114, Thumb(3, 4), Bar(0x529)) == 0 && Same({}));
	// The code is compared as a word (cmp di, 5): 0x105 is not 5.
	Check("scroll: the whole low word compared", Options(0x114, Thumb(3, 0x105), Bar(0x529)) == 0 && Same({}));
	Check("scroll: another bar", Options(0x114, Thumb(1), Bar(0x123)) == 0 && Same({"item 0x529", "item 0x3ef"}));
	Missing = {0x671};
	Check("scroll: no label control", Options(0x114, Thumb(1), Bar(0x529)) == 0 && Same({"item 0x529", "item 0x671"}));
	Missing.clear();
	if constexpr (Fixes::Enabled) {
		// FIX OptionsSliderLabelBound: past the seven speeds and the four
		// connections nothing is shown.
		Check("fix: speed 7", Options(0x114, Thumb(7), Bar(0x529)) == 0 && Same({"item 0x529"}));
		Check("fix: connection 4", Options(0x114, Thumb(4), Bar(0x3EF)) == 0 && Same({"item 0x529", "item 0x3ef"}));
	} else {
		// Past the seven speeds the executable reads on through the
		// tables after them (as read out of 0x82274C ..).
		Check("scroll: speed 7 reads the next table", Options(0x114, Thumb(7), Bar(0x529)) == 0
			&& Same({"item 0x529", "item 0x671", "text 0x671 MISSING:'TXT_SLOWEST'"}));
		Check("scroll: speed 16", Options(0x114, Thumb(16), Bar(0x529)) == 0
			&& Same({"item 0x529", "item 0x671", "text 0x671 MISSING:'TXT_HIGH'"}));
		Check("scroll: speed 19", Options(0x114, Thumb(19), Bar(0x529)) == 0
			&& Same({"item 0x529", "item 0x671", "text 0x671 MISSING:'TXT_HARD'"}));
	}
}

void TestOptionsCommands(HouseClass & player)
{
	SessionClass & session = SessionClass::Instance;
	int answer = -7;
	Value = reinterpret_cast<std::intptr_t>(&answer);
	player.ArrayIndex = 3;
	Taken();

	// A high word: the value read (and the timers made, at GetTime 1000),
	// nothing stored.
	Clock = 16000;
	Check("command: a notification, nothing", Options(0x111, 0x103EC) == 0 && answer == -7
		&& Same({"value dialog 0x8"}));
	Check("command 0x3EC: restate", Options(0x111, 0x3EC) == 0 && answer == 0x3EC && Same({"value dialog 0x8"}));
	answer = -7;
	Check("command: an unknown id", Options(0x111, 0x51D) == 0 && answer == -7 && Same({"value dialog 0x8"}));

	// Load: the load dialog runs (no dialog resource here: nothing loaded),
	// the options shown again.
	session.InGameFrameActive = true;
	Check("command 0x51E: load, nothing loaded", Options(0x111, 0x51E) == 0 && answer == -7
		&& Same({"value dialog 0x8", "show dialog 0x0", "show dialog 0x5", "update dialog"}));

	// Save in a network game: the event.
	session.GameMode = 3;
	Check("command 0x51F: network save", Options(0x111, 0x51F) == 0 && answer == 0x51F
		&& Same({"value dialog 0x8"}) && Taken() == std::vector<Queued>{{EventType::SaveGame, 3, 0}});
	// Campaign and skirmish: the save dialog with the scenario's names.
	ScenarioClass & scenario = *ScenarioClass::Instance;
	std::u16string const shown = u"Shown name";
	std::u16string const plain = u"Plain name";
	for (std::size_t i = 0; i <= shown.size(); ++i) {
		scenario.UINameLoaded[i] = i < shown.size() ? shown[i] : 0;
		scenario.Name[i] = i < plain.size() ? plain[i] : 0;
	}
	answer = -7;
	session.GameMode = 0;
	Description.clear();
	Check("command 0x51F: campaign save", Options(0x111, 0x51F) == 0 && answer == -7 && Same({"value dialog 0x8",
		"show dialog 0x0", "item 0x51e", "enable 0x51e 0x0", "item 0x520", "enable 0x520 0x0", "show dialog 0x5",
		"update dialog"}) && Description == "Shown name" && Taken().empty());
	session.GameMode = 5;
	Description.clear();
	Check("command 0x51F: skirmish save", Options(0x111, 0x51F) == 0 && answer == -7 && Same({"value dialog 0x8",
		"show dialog 0x0", "item 0x51e", "enable 0x51e 0x0", "item 0x520", "enable 0x520 0x0", "show dialog 0x5",
		"update dialog"}) && Description == "Plain name");

	// Delete: the delete dialog, the controls set for the mode.
	session.GameMode = 4;
	session.MultiplayerObserver = 0;
	Game::Network::LatencyFudge = 0;
	GameOptionsClass::Instance.GameSpeed = 6;
	Check("command 0x520: delete", Options(0x111, 0x520) == 0 && answer == -7 && Same({"value dialog 0x8",
		"show dialog 0x0", "item 0x3ef", "send 0x3ef 0x406 0x1 0x30000", "send 0x3ef 0x405 0x1 0x3", "item 0x529",
		"send 0x529 0x406 0x1 0x60000", "send 0x529 0x405 0x1 0x0", "show dialog 0x5", "update dialog"}));

	// Abort and leave.
	Game::SpecialDialog = 0;
	Check("command 0x521: abort", Options(0x111, 0x521) == 0 && answer == 1 && Game::SpecialDialog == 5);
	int const savedTournament = WOL::Tournament;
	struct LeaveCase
	{
		int Mode;
		int Tournament;
		int Special;
	};
	LeaveCase const leaves[] = {{4, 1, 2}, {4, 2, 2}, {4, 0, 3}, {3, 1, 3}, {0, 0, 3}, {5, 1, 3}};
	for (LeaveCase const & each : leaves) {
		session.GameMode = each.Mode;
		WOL::Tournament = each.Tournament;
		answer = -7;
		Game::SpecialDialog = 0;
		Check("command 0x522: leave", Options(0x111, 0x522) == 0 && answer == 2 && Game::SpecialDialog == each.Special);
	}
	WOL::Tournament = savedTournament;
	Game::SpecialDialog = 0;
	events.clear();

	// Back to the game. Not mode 4, or an observer: 1 stored, nothing asked.
	for (int const mode : {0, 3, 5}) {
		session.GameMode = mode;
		answer = -7;
		Check("command 0x686: not a network player", Options(0x111, 0x686) == 0 && answer == 1
			&& Same({"value dialog 0x8"}));
	}
	session.GameMode = 4;
	session.MultiplayerObserver = 1;
	answer = -7;
	Check("command 0x675: an observer", Options(0x111, 0x675) == 0 && answer == 1 && Same({"value dialog 0x8"}));
	session.MultiplayerObserver = 0;

	Log const both{"value dialog 0x8", "item 0x3ef", "send 0x3ef 0x400 0x0 0x0", "item 0x529",
		"send 0x529 0x400 0x0 0x0"};
	// Changes: the latency 3 - 1 = 2 against 0, the speed 6 - 2 = 4
	// against 1; both timers have run out (made with 0 left at 1000).
	Game::Network::LatencyFudge = 0;
	GameOptionsClass::Instance.GameSpeed = 1;
	Positions[0x3EF] = 1;
	Positions[0x529] = 2;
	answer = -7;
	Check("back: both changes queued", Options(0x111, 0x686) == 0 && answer == 1 && Same(both)
		&& Taken() == std::vector<Queued>{{EventType::LatencyFudge, 3, 2}, {EventType::GameSpeed, 3, 4}});
	Check("back: the values not applied here", Game::Network::LatencyFudge == 0
		&& GameOptionsClass::Instance.GameSpeed == 1);
	// At once again: both timers restarted with 900, nothing queued.
	Check("back: within the timers, nothing", Options(0x111, 0x675) == 0 && Same(both) && Taken().empty());
	Clock += 899 * 16; // GetTime 1899: one left
	Check("back: one tick left, nothing", Options(0x111, 0x686) == 0 && Same(both) && Taken().empty());
	Clock += 16; // 1900: run out
	Check("back: run out, queued again", Options(0x111, 0x686) == 0 && Same(both)
		&& Taken() == std::vector<Queued>{{EventType::LatencyFudge, 3, 2}, {EventType::GameSpeed, 3, 4}});
	// The latency the same, the speed changed later: only the speed's
	// timer counts.
	Game::Network::LatencyFudge = 2;
	Clock += 900 * 16; // 2800: both run out
	Positions[0x529] = 0; // 6
	Check("back: no latency change", Options(0x111, 0x686) == 0 && Same(both)
		&& Taken() == std::vector<Queued>{{EventType::GameSpeed, 3, 6}});
	// The speed the same now: the latency's timer is still run out (it was
	// not restarted at 2800).
	GameOptionsClass::Instance.GameSpeed = 6;
	Positions[0x3EF] = 3; // 0
	Check("back: only the latency", Options(0x111, 0x686) == 0 && Same(both)
		&& Taken() == std::vector<Queued>{{EventType::LatencyFudge, 3, 0}});
	// No latency slider: the speed alone (its timer restarted at 2800).
	Missing = {0x3EF};
	Positions[0x529] = 5; // 1
	Clock += 900 * 16;
	Check("back: no latency slider", Options(0x111, 0x686) == 0
		&& Same({"value dialog 0x8", "item 0x3ef", "item 0x529", "send 0x529 0x400 0x0 0x0"})
		&& Taken() == std::vector<Queued>{{EventType::GameSpeed, 3, 1}});
	Missing = {0x529};
	Check("back: no speed slider", Options(0x111, 0x686) == 0
		&& Same({"value dialog 0x8", "item 0x3ef", "send 0x3ef 0x400 0x0 0x0", "item 0x529"})
		&& Taken() == std::vector<Queued>{{EventType::LatencyFudge, 3, 0}});
	Missing.clear();
	Check("back: a notification, nothing", Options(0x111, 0x10686) == 0 && Same({"value dialog 0x8"})
		&& Taken().empty());

	if constexpr (Fixes::Enabled) {
		// FIX OptionsDialogNoValue: no value, nothing stored.
		Value = 0;
		Check("fix: no value", Options(0x111, 0x521) == 0 && Game::SpecialDialog == 5);
		Game::SpecialDialog = 0;
	}
	Value = 0;
	events.clear();
}

// The tooltip variants: the two buttons in OwnerDraw's dictionary.
using Dict = Dictionary<void *, OwnerDrawDialogElement>;
Dict::Node Nodes[2];
Dict::Node * Buckets[4];

unsigned Hash(void * const & key)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(key) >> 4);
}

OwnerDrawDialogElement & Add(Dict::Node & node, void * window)
{
	node.Key = window;
	unsigned const bucket = Hash(window) & 3u;
	node.Next = Buckets[bucket];
	Buckets[bucket] = &node;
	++OwnerDraw::Dialogs.Count;
	return node.Value;
}

void TestLeave()
{
	Dict & dialogs = OwnerDraw::Dialogs;
	dialogs.Table = Buckets;
	dialogs.TableSize = 4;
	dialogs.TableBits = 2;
	dialogs.HashFunction = &Hash;
	OwnerDrawDialogElement & leaveButton = Add(Nodes[0], Item(0x6C9));
	OwnerDrawDialogElement & otherButton = Add(Nodes[1], Item(0x712));

	SessionClass & session = SessionClass::Instance;
	std::string const init = "send dialog 0x4a9 " + Hex(static_cast<long>(reinterpret_cast<std::uintptr_t>(&Dialog)))
		+ " 0x1";
	Log const start{init, "item 0x6c9", "text 0x6c9 MISSING:'GUI:Leave'", "item 0x712"};
	auto const prepare = [&](int mode) {
		session.GameMode = mode;
		AbortDialog::LeaveAnswer = 9;
		AbortDialog::OtherAnswer = 9;
		leaveButton.SetTooltipVariant(-5);
		otherButton.SetTooltipVariant(-5);
		return Leave(0x497);
	};
	auto const variants = [&](int leave, int other) {
		return AbortDialog::LeaveAnswer == leave && AbortDialog::OtherAnswer == other
			&& leaveButton.TooltipVariant() == leave && otherButton.TooltipVariant() == other;
	};

	Check("leave: the standard answer", Leave(0x14) == 1 && Same({}));
	Check("leave: another message, 0", Leave(0x200) == 0 && Same({}));

	Log campaign = start;
	campaign.push_back("text 0x712 MISSING:'GUI:Restart'");
	Check("leave 0x497: campaign, restart", prepare(0) == 0 && Same(campaign) && variants(2, 5));
	Log hidden = start;
	hidden.push_back("show 0x712 0x0");
	Check("leave 0x497: skirmish, hidden", prepare(5) == 0 && Same(hidden) && variants(2, 0));
	for (int const mode : {1, 2, 6, -1}) {
		Check("leave 0x497: other modes, neither", prepare(mode) == 0 && Same(start) && variants(2, 0));
	}

	// Network games: the houses counted.
	HouseClass & a = *new HouseClass;
	HouseClass & b = *new HouseClass;
	HouseClass & c = *new HouseClass;
	HouseClass * items[3] = {&a, &b, &c};
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::ArrayItems = items;
	HouseClass::ArrayCount = 3;
	HouseClass::CurrentPlayer = &b; // the player need not be human to be asked
	a.IsHumanPlayer = true;
	b.IsHumanPlayer = false;
	c.IsHumanPlayer = true;
	a.Defeated = b.Defeated = c.Defeated = false;
	Log observe = start;
	observe.push_back("text 0x712 MISSING:'GUI:Observe'");
	for (int const mode : {3, 4}) {
		Check("leave 0x497: two humans, observe", prepare(mode) == 0 && Same(observe) && variants(3, 4));
	}
	c.Defeated = true;
	Check("leave 0x497: one human left, hidden", prepare(3) == 0 && Same(hidden) && variants(2, 0));
	b.IsHumanPlayer = true; // a and b now
	Check("leave 0x497: two again", prepare(4) == 0 && Same(observe) && variants(3, 4));
	b.Defeated = true; // the player defeated; a and c the two humans left
	c.Defeated = false;
	Check("leave 0x497: the player defeated, hidden", prepare(4) == 0 && Same(hidden) && variants(2, 0));
	HouseClass::ArrayCount = 0;
	b.Defeated = false;
	Check("leave 0x497: no houses, hidden", prepare(3) == 0 && Same(hidden) && variants(2, 0));
	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
	HouseClass::CurrentPlayer = savedPlayer;

	// WM_COMMAND.
	int answer = -7;
	Value = reinterpret_cast<std::intptr_t>(&answer);
	AbortDialog::LeaveAnswer = 3;
	AbortDialog::OtherAnswer = 4;
	struct Case
	{
		unsigned Command;
		int Stored;
	};
	Case const cases[] = {{0x6C9, 3}, {0x712, 4}, {1, 1}, {0x686, 1}, {0x106C9, -7}, {0x10001, -7}, {0x6C8, -7},
		{0x6CA, -7}, {0x711, -7}, {0x713, -7}, {0x685, -7}, {0x687, -7}, {0, -7}, {2, -7}};
	for (Case const & each : cases) {
		answer = -7;
		Check("leave command: the answer stored", Leave(0x111, each.Command) == 0 && answer == each.Stored
			&& Same({"value dialog 0x8"}));
	}
	if constexpr (Fixes::Enabled) {
		// FIX AbortDialogNoValue: no value, nothing stored.
		Value = 0;
		Check("fix: leave without a value", Leave(0x111, 0x6C9) == 0);
	}
	Value = 0;
	events.clear();
	dialogs.Table = nullptr;
	dialogs.TableSize = 0;
	dialogs.Count = 0;
}

} // namespace

int main()
{
	mkdir("w27b13_optionsprocs.d", 0755);
	if (chdir("w27b13_optionsprocs.d") != 0) {
		std::printf("FAIL no directory\n");
		return 1;
	}
	StringTable::IsLoaded = true;
	StringTable::Labels = new CSFLabel[1]{};
	StringTable::LabelCount = 0;
	HouseClass & player = *new HouseClass;
	HouseClass::CurrentPlayer = &player;
	ScenarioClass::Instance = new ScenarioClass;
	SessionClass::Instance.InGameFrameActive = true;
	Install();
	TestOptionsMessages();
	TestOptionsCommands(player);
	TestLeave();
	Remove();
	HouseClass::CurrentPlayer = nullptr;
	SessionClass::Instance.GameMode = 0;
	StringTable::Unload();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
