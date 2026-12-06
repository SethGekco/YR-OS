// The internet game's setup pieces of wave 23b (upper range, fork W2;
// wol/setupprocs.h) the forks left unpinned: the accept request and the
// rows check the lobby code calls, the chat line sent to the selected
// users (as a message and as an action), the player and latency tooltips
// and the game creation dialog's procedure. Expected values by hand from
// src/wol/setupprocs.cpp, the pseudocode of each address
// (re/decomp/functions) and, for the tooltips' arguments, the
// disassembly. The dialogs are the stage's of tests/w23d_stage.h
// (GetDlgItem 0x10000 + id).
#include "w24u_b_standins.h"
#include "w20w_strings.h"
#include "runtime/fixes.h"
#include "w21w_fakes.h"
#include "w23d_stage.h"

#include "game/gameoptionsclass.h"
#include "platform/com.h"
#include "graphics/surface.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/dictionary.h"
#include "runtime/wstring.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/dialogshims.h"
#include "ui/netshare.h"
#include "ui/pcx.h"
#include "ui/simpledialogcontrol.h"
#include "ui/ui.h"
#include "wol/buddygames.h"
#include "wol/channelusers.h"
#include "wol/dialogcontrols.h"
#include "wol/lists.h"
#include "wol/lobbylist.h"
#include "wol/setupprocs.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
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
		out.push_back(static_cast<char>(*text));
	}
	return out;
}

int Id_Of(void * window)
{
	std::uintptr_t const value = reinterpret_cast<std::uintptr_t>(window);
	return value >= 0x10000 && value < 0x20000 ? static_cast<int>(value - 0x10000) : -0x10000;
}

std::intptr_t Quiet_Proc(void *, unsigned, std::uintptr_t, std::intptr_t)
{
	return 0;
}

void * Open(int id)
{
	return UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(id)), &Quiet_Proc, 0);
}

// The dialogs whose items were asked for (the stage answers any dialog).
std::vector<void *> ItemDialogs;
void * Item_Of(void * dialog, int id)
{
	ItemDialogs.push_back(dialog);
	return W23dStage::Item(id);
}

// VERIFIES 0x7A2730
void TestRequestAccept()
{
	WOL::Request_Accept(); // no chat object: nothing
	W21w::Chat chat;
	WOL::Request_Accept();
	Check("accept: G sent publicly", chat.PublicOptions == std::vector<std::string>{"G"});
	WOL::Request_Accept();
	Check("accept: each time", chat.PublicOptions == std::vector<std::string>({"G", "G"}));
}

// A combo box of each row: its items' data and the selection.
struct Combo
{
	std::vector<std::intptr_t> Data;
	std::intptr_t Selected = -1;
};
std::map<int, Combo> Combos;

std::intptr_t Combo_Answer(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t)
{
	Combo & combo = Combos[Id_Of(window)];
	std::intptr_t const index = static_cast<std::intptr_t>(wParam);
	switch (message) {
	case 0x150: // CB_GETITEMDATA
		return index >= 0 && index < static_cast<std::intptr_t>(combo.Data.size())
			? combo.Data[static_cast<std::size_t>(index)] : -1;
	case 0x147: // CB_GETCURSEL
		return combo.Selected;
	default:
		return 0;
	}
}

void Seat(int row, NodeNameType * node)
{
	Combos[0x411 + row] = Combo{{reinterpret_cast<std::intptr_t>(node)}, 0};
}

bool Only(std::vector<void *> const & dialogs, void * dialog)
{
	if (dialogs.empty()) {
		return false;
	}
	for (void * const asked : dialogs) {
		if (asked != dialog) {
			return false;
		}
	}
	return true;
}

// VERIFIES 0x7A2800
void TestRowsInUse()
{
	SessionClass & session = SessionClass::Instance;
	MPGameModeClass * const savedMode = session.MPGameMode;
	int const savedObserverRow = NetShare::ObserverRow;
	NodeNameType * const savedEasy = NetShare::EasyAISlot;
	W23dStage::Install();
	W23dStage::Answer = &Combo_Answer;
	Platform::DialogItemHandler = &Item_Of;
	NodeNameType player{};
	player.SetCountry(2);
	NodeNameType observer{};
	observer.SetCountry(-3);
	NodeNameType easy{};
	NetShare::EasyAISlot = &easy;
	NetShare::ObserverRow = 1; // the start row itself counts
	session.MPGameMode = nullptr;

	void * const lobby = Open(0xC2);
	Open(0xC3); // on top: the lobby's own dialog is asked
	Combos.clear();
	Seat(2, &player);
	ItemDialogs.clear();
	Check("rows: a player from row 2", WOL::Rows_In_Use(2, false, false));
	Check("rows: the internet lobby's combos", Only(ItemDialogs, lobby));
	Check("rows: none from row 3", !WOL::Rows_In_Use(3, false, false));
	NetShare::ObserverRow = 0; // one row further
	Check("rows: observer row 0: none from row 2", !WOL::Rows_In_Use(2, false, false)
		&& WOL::Rows_In_Use(1, false, false));
	NetShare::ObserverRow = 1;

	// A computer anywhere with a game mode unless ignored (the second
	// argument); an observer from the start row with a game mode unless
	// ignored (the third).
	Combos.clear();
	Seat(0, &easy);
	Seat(6, &observer);
	Check("rows: no game mode: the computer and the observer don't count", !WOL::Rows_In_Use(5, false, false));
	int modeStorage = 0;
	session.MPGameMode = reinterpret_cast<MPGameModeClass *>(&modeStorage);
	Check("rows: a computer", WOL::Rows_In_Use(5, false, true));
	Check("rows: the computer ignored, the observer counts", WOL::Rows_In_Use(5, true, false));
	Check("rows: both ignored", !WOL::Rows_In_Use(5, true, true));
	Check("rows: the observer before the start row", !WOL::Rows_In_Use(7, true, false));

	// Without the internet lobby's dialog the null dialog is asked.
	UI::CloseDialog(lobby, 0);
	Combos.clear();
	Seat(4, &player);
	ItemDialogs.clear();
	Check("rows: no lobby dialog: the null dialog's items", WOL::Rows_In_Use(0, true, true)
		&& Only(ItemDialogs, nullptr));

	W23dStage::Remove();
	session.MPGameMode = savedMode;
	NetShare::ObserverRow = savedObserverRow;
	NetShare::EasyAISlot = savedEasy;
}

// The chat object recording the lines sent: "pub msg:text",
// "priv act:ann,bob:text" and so on.
struct LineChat : W21w::Chat
{
	std::vector<std::string> Lines;
	std::vector<unsigned> FirstAddresses;
	void Private(char const * kind, WOL::TUser * users, WideChar * text)
	{
		std::string names;
		for (WOL::TUser * user = users; user != nullptr; user = user->next) {
			names += (user != users ? "," : "");
			names += user->name;
		}
		Lines.push_back(std::string(kind) + ":" + names + ":" + Narrow(text));
		FirstAddresses.push_back(users != nullptr ? users->ipaddr : 0);
	}
	long OPENYR_SYSTEM_CALL RequestPublicUnicodeMessage(WideChar * text) override
	{
		Lines.push_back("pub msg:" + Narrow(text));
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestPrivateUnicodeMessage(WOL::TUser * users, WideChar * text) override
	{
		Private("priv msg", users, text);
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestPublicUnicodeAction(WideChar * text) override
	{
		Lines.push_back("pub act:" + Narrow(text));
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestPrivateUnicodeAction(WOL::TUser * users, WideChar * text) override
	{
		Private("priv act", users, text);
		return 0;
	}
};

// The user list's selection (LB_GETSELITEMS on 0x53E).
std::vector<int> Selection;
int SelectionCount = 0;
std::vector<std::intptr_t> SelectionBuffers;
std::intptr_t Selection_Answer(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (window == W23dStage::Item(0x53E) && message == 0x191 && wParam == 0x20) {
		SelectionBuffers.push_back(lParam);
		auto * const out = reinterpret_cast<int *>(lParam);
		for (std::size_t i = 0; i < Selection.size(); ++i) {
			out[i] = Selection[i];
		}
		return SelectionCount;
	}
	return 0;
}

bool Send(bool action, std::vector<int> selection, int count, char16_t const * line)
{
	Selection = std::move(selection);
	SelectionCount = count;
	WideWstring text(reinterpret_cast<WideChar const *>(line));
	return action ? WOL::Send_Chat_Action(text) : WOL::Send_Chat_Message(text);
}

// VERIFIES 0x77E1D0
// VERIFIES 0x77E300
void TestSendChat()
{
	W23dStage::Install();
	W23dStage::Answer = &Selection_Answer;
	Platform::DialogItemHandler = &Item_Of;
	WOL::TUser users[3] = {W21w::User("ann", 0, 0, 0x11), W21w::User("bob", 0, 0, 0x22), W21w::User("cat", 0, 0, 0x33)};
	WOL::Users.Items = users;
	WOL::Users.Count = 3;
	WOL::Users.Capacity = 3;
	void * const top = Open(0xC9);
	LineChat chat;

	ItemDialogs.clear();
	SelectionBuffers.clear();
	Check("message: none selected: false", !Send(false, {}, 0, u"hello"));
	Check("message: to the channel", chat.Lines == std::vector<std::string>{"pub msg:hello"});
	Check("message: the top dialog's user list, into SelectedUsers", Only(ItemDialogs, top)
		&& SelectionBuffers == std::vector<std::intptr_t>{reinterpret_cast<std::intptr_t>(WOL::SelectedUsers)});
	chat.Lines.clear();
	Check("message: two selected: true", Send(false, {2, 0}, 2, u"hi"));
	Check("message: to them, in order", chat.Lines == std::vector<std::string>{"priv msg:cat,ann:hi"}
		&& chat.FirstAddresses == std::vector<unsigned>{0x33} && WOL::SelectedUsers[0] == 2 && WOL::SelectedUsers[1] == 0);
	chat.Lines.clear();
	Send(false, {5, 1}, 2, u"x");
	Send(false, {1, 9}, 2, u"y");
	Send(false, {-1}, 1, u"z");
	// Quirk kept: an index outside Users repeats the record before it
	// (zero for the first).
	Check("message: out of range: the record before", chat.Lines == std::vector<std::string>({"priv msg:,bob:x",
		"priv msg:bob,bob:y", "priv msg::z"}));
	chat.Lines.clear();
	Check("message: LB_ERR: true, nothing sent", Send(false, {}, -1, u"w") && chat.Lines.empty());

	SelectionBuffers.clear();
	Check("action: none selected: false", !Send(true, {}, 0, u"waves"));
	Check("action: two selected: true", Send(true, {1, 2}, 2, u"bows"));
	Check("action: public and private actions", chat.Lines == std::vector<std::string>({"pub act:waves",
		"priv act:bob,cat:bows"}));
	Check("action: into SelectedActionUsers", SelectionBuffers.size() == 2
		&& SelectionBuffers[1] == reinterpret_cast<std::intptr_t>(WOL::SelectedActionUsers)
		&& WOL::SelectedActionUsers[0] == 1 && WOL::SelectedActionUsers[1] == 2 && WOL::SelectedUsers[0] == -1);

	if constexpr (Fixes::Enabled) {
		WOL::Chat = nullptr; // no chat object: nothing sent (FIX WOLSendChatNullChat)
		chat.Lines.clear();
		Check("no chat: the answers", !Send(false, {}, 0, u"a") && Send(true, {0}, 1, u"b") && chat.Lines.empty());
		WOL::Chat = &chat;
	}

	WOL::Users.Items = nullptr;
	WOL::Users.Count = 0;
	WOL::Users.Capacity = 0;
	W23dStage::Remove();
}

std::string Tooltip(char16_t const * name)
{
	WideChar const * const text = WOL::Player_Tooltip(reinterpret_cast<WideChar const *>(name));
	return text == WOL::PlayerTooltipText ? Narrow(text) : "(elsewhere)";
}

WOL::TUser Squad_User(char const * name, char const * squad, char const * abbreviation)
{
	WOL::TUser user = W21w::User(name, 0, 9);
	std::strcpy(user.squadname, squad);
	std::strcpy(user.squadabbrev, abbreviation);
	return user;
}

WOL::TLadder Rung(unsigned rung)
{
	WOL::TLadder ladder{};
	ladder.rung = rung;
	return ladder;
}

// VERIFIES 0x78F200
void TestPlayerTooltip()
{
	Dictionary<Wstring, WOL::TLadder> * const savedActive = WOL::ActiveLadders;
	Dictionary<Wstring, WOL::TLadder> ladders(8, &NetShare::HashName);
	ladders.Insert(Wstring("neo"), Rung(12));
	WOL::ActiveLadders = &ladders;
	WOL::TUser users[3] = {Squad_User("neo", "Matrix", "MTX"), W21w::User("tank"), Squad_User("smith", "Agents", "AGT")};
	WOL::Users.Items = users;
	WOL::Users.Count = 3;
	WOL::Users.Capacity = 3;
	WOL::TournamentLadders.Insert(Wstring("mtx"), Rung(3));

	Check("player tip: ranked, a ranked clan", Tooltip(u"neo") == "B Rank 12 Matrix 3");
	// The ladder key is lowered, the user's name compared as given: no user
	// matches, so the last user's squad (quirk kept).
	Check("player tip: the name upper case: the last user's clan", Tooltip(u"NEO") == "C Rank 12 Agents");
	Check("player tip: unranked, no clan", Tooltip(u"tank") == "D Unranked");
	Check("player tip: unranked, an unranked clan", Tooltip(u"smith") == "F Unranked Agents");
	WOL::TournamentLadders.Insert(Wstring("agt"), Rung(7));
	Check("player tip: unranked, a ranked clan", Tooltip(u"smith") == "E Unranked Agents 7");
	ladders.Insert(Wstring("tank"), Rung(4));
	Check("player tip: ranked, no clan", Tooltip(u"tank") == "A Rank 4");
	WOL::Users.Count = 0;
	Check("player tip: no users: no clan", Tooltip(u"neo") == "A Rank 12");
	WOL::ActiveLadders = nullptr;
	Check("player tip: no ladders: unranked", Tooltip(u"neo") == "D Unranked");
	WOL::Users.Count = 3;
	Check("player tip: no ladders, a ranked clan", Tooltip(u"neo") == "E Unranked Matrix 3");

	WOL::TLadder removed;
	WOL::TournamentLadders.Remove(Wstring("mtx"), &removed);
	WOL::TournamentLadders.Remove(Wstring("agt"), &removed);
	WOL::ActiveLadders = savedActive;
	WOL::Users.Items = nullptr;
	WOL::Users.Count = 0;
	WOL::Users.Capacity = 0;
}

std::string Latency(char16_t const * name)
{
	WideChar const * const text = WOL::Latency_Tooltip(reinterpret_cast<WideChar const *>(name));
	return text == WOL::LatencyTooltipText ? Narrow(text) : "(elsewhere)";
}

// VERIFIES 0x78F5C0
void TestLatencyTooltip()
{
	SessionClass & session = SessionClass::Instance;
	NodeNameType nodes[2] = {};
	std::memcpy(nodes[0].Name, u"Neo", sizeof(u"Neo"));
	std::memcpy(nodes[1].Name, u"Tank", sizeof(u"Tank"));
	session.PlayerRowNodes[2] = &nodes[0];
	session.PlayerRowNodes[5] = &nodes[1];
	int const savedColumn = WOL::ChannelPingColumn;
	WOL::RowPings[2] = 299;
	WOL::RowPings[5] = 300;
	Check("latency: good below 300, the name as given", Latency(u"neo") == "P neo good 299");
	Check("latency: fair from 300", Latency(u"TANK") == "P TANK fair 300");
	WOL::RowPings[5] = 499;
	Check("latency: fair below 500", Latency(u"Tank") == "P Tank fair 499");
	WOL::RowPings[5] = 500;
	Check("latency: poor from 500", Latency(u"Tank") == "P Tank poor 500");
	WOL::RowPings[2] = 0;
	Check("latency: 0 good", Latency(u"Neo") == "P Neo good 0");
	WOL::RowPings[2] = -1;
	Check("latency: below 0 unknown", Latency(u"Neo") == "N Neo unknown ?ms");
	// No row: the word before RowPings (ChannelPingColumn), as the
	// executable reads it.
	WOL::ChannelPingColumn = 42;
	Check("latency: no row: the word before", Latency(u"zed") == "P zed good 42");
	WOL::ChannelPingColumn = -5;
	Check("latency: no row, below 0", Latency(u"zed") == "N zed unknown ?ms");
	WOL::ChannelPingColumn = savedColumn;
	WOL::RowPings[2] = 0;
	WOL::RowPings[5] = 0;
	session.PlayerRowNodes[2] = nullptr;
	session.PlayerRowNodes[5] = nullptr;
}

// The game creation dialog's stage: the buttons' states (BM_GETCHECK on
// a control answered from Checks), the password field's text.
std::map<int, std::intptr_t> Checks;
std::string Password;
std::intptr_t Create_Answer(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	int const id = Id_Of(window);
	if (message == 0xF0) { // BM_GETCHECK
		return Checks.count(id) != 0 ? Checks[id] : 0;
	}
	if (id == 0x72C && message == 0xE) { // WM_GETTEXTLENGTH
		return static_cast<std::intptr_t>(Password.size());
	}
	if (id == 0x72C && message == 0x4B5) { // the narrow text
		std::size_t const room = static_cast<std::size_t>(wParam);
		std::size_t const length = Password.size() < room ? Password.size() : room - 1;
		std::memcpy(reinterpret_cast<char *>(lParam), Password.data(), length);
		reinterpret_cast<char *>(lParam)[length] = 0;
		return static_cast<std::intptr_t>(length);
	}
	return 0;
}

// The calls after `from` of the log, as "S id message wParam" and
// "E id enable" lines (the controls' only).
std::vector<std::string> Calls_From(std::size_t from)
{
	std::vector<std::string> lines;
	for (std::size_t i = from; i < W23dStage::Log.size(); ++i) {
		W23dStage::Call const & call = W23dStage::Log[i];
		if (Id_Of(call.Window) < 0) {
			continue; // the dialog's own messages (StandardWndProc's 0x4A9)
		}
		char line[64];
		if (call.Kind == 'S' && call.Message != 0xF0 && call.Message != 0xE && call.Message != 0x4B5) {
			std::snprintf(line, sizeof(line), "S %X %X %u", Id_Of(call.Window), call.Message,
				static_cast<unsigned>(call.WParam));
			lines.emplace_back(line);
		} else if (call.Kind == 'E') {
			std::snprintf(line, sizeof(line), "E %X %u", Id_Of(call.Window), static_cast<unsigned>(call.WParam));
			lines.emplace_back(line);
		}
	}
	return lines;
}

std::vector<void *> Focused;
void * On_Focus(void * window)
{
	Focused.push_back(window);
	return nullptr;
}

std::vector<std::pair<void *, void const *>> Validated;
int On_Validate(void * window, void const * rect)
{
	Validated.emplace_back(window, rect);
	return 1;
}

std::intptr_t Command(void * dialog, int id, std::intptr_t lParam = 0)
{
	return WOL::Create_Game_Proc(dialog, 0x111, static_cast<std::uintptr_t>(id), lParam);
}

// VERIFIES 0x78DB70
// No rectangle answered: a zero one written (the paint reads its stack
// otherwise, FIX PaintRectsUnset).
int Zero_Rect(void *, LTRBStruct * rect)
{
	*rect = LTRBStruct{};
	return 0;
}

void TestCreateGameProc()
{
	SessionClass & session = SessionClass::Instance;
	int const savedMode = session.GameMode;
	int const savedKind = session.unknown_0C;
	int const savedWidth = GameOptionsClass::Instance.ScreenWidth;
	W23dStage::Install();
	W23dStage::Answer = &Create_Answer;
	Platform::FocusHandler = &On_Focus;
	Platform::ValidateRectHandler = &On_Validate;
	// What the paint (WM_PAINT: OwnerDraw::Paint) reads unchecked and the
	// game always has, lent in both builds: the rectangles (FIX
	// PaintRectsUnset), the screens (FIX PaintNoScreen) and the background
	// picture "dbak6440.pcx" (FIX PaintNoPicture).
	Platform::ClientRectHandler = &Zero_Rect;
	Platform::WindowRectHandler = &Zero_Rect;
	static BSurface lentScreen(640, 480);
	static BSurface lentPrimary(640, 480);
	static BSurface lentPicture(640, 480);
	Surface * const savedScreen = DSurface::Alternate;
	Surface * const savedPrimary = DSurface::Primary;
	DSurface::Alternate = &lentScreen;
	DSurface::Primary = &lentPrimary;
	PCX::Entry lentEntry;
	lentEntry.Surface = &lentPicture;
	PCX::Instance.Pictures.Insert(Wstring("dbak6440.pcx"), lentEntry);
	void * const dialog = &W23dStage::Windows[1];
	CreateGameDialogControl control;

	// WM_INITDIALOG keeps the control (the init data's +4) as DWL_USER.
	unsigned char block[16] = {};
	block[0] = 0xC3;
	CreateGameDialogControl * const pointer = &control;
	std::memcpy(block + 4, &pointer, sizeof(pointer));
	Check("create: WM_INITDIALOG 0", WOL::Create_Game_Proc(dialog, 0x110, 0, reinterpret_cast<std::intptr_t>(block)) == 0);
	Check("create: the control kept", W23dStage::Values[1] == reinterpret_cast<std::intptr_t>(pointer));

	Check("create: WM_ERASEBKGND 1", WOL::Create_Game_Proc(dialog, 0x14, 0, 0) == 1);
	Validated.clear();
	Check("create: WM_PAINT 0, the window validated", WOL::Create_Game_Proc(dialog, 0xF, 0, 0) == 0
		&& !Validated.empty() && Validated.back() == std::pair<void *, void const *>(dialog, nullptr));

	// The tournament (0x629) and squad (0x66C) boxes exclude each other.
	std::size_t from = W23dStage::Log.size();
	Checks[0x629] = 1;
	control.unknown_11 = 1;
	Check("create: 0x629 checked 0", Command(dialog, 0x629) == 0);
	Check("create: 0x629 checked: 0x66C unchecked", control.unknown_10 == 1 && control.unknown_11 == 0
		&& Calls_From(from) == std::vector<std::string>{"S 66C F1 0"});
	Checks[0x629] = 0;
	from = W23dStage::Log.size();
	Command(dialog, 0x629);
	Check("create: 0x629 unchecked: only its flag", control.unknown_10 == 0 && Calls_From(from).empty());
	control.unknown_10 = 1;
	Checks[0x66C] = 1;
	from = W23dStage::Log.size();
	Command(dialog, 0x66C);
	Check("create: 0x66C checked: 0x629 unchecked", control.unknown_10 == 0 && control.unknown_11 == 1
		&& Calls_From(from) == std::vector<std::string>{"S 629 F1 0"});
	Checks[0x66C] = 2; // only 1 counts as checked
	control.unknown_10 = 1;
	from = W23dStage::Log.size();
	Command(dialog, 0x66C);
	Check("create: 0x66C not 1: only its flag", control.unknown_10 == 1 && control.unknown_11 == 0
		&& Calls_From(from).empty());

	// The pair 0x6DF / 0x6E0.
	Checks[0x6E0] = 1;
	from = W23dStage::Log.size();
	Command(dialog, 0x6DF);
	Checks[0x6E0] = 0;
	Command(dialog, 0x6DF);
	Checks[0x6DF] = 2; // any nonzero state counts here
	Command(dialog, 0x6E0);
	Checks[0x6DF] = 0;
	Command(dialog, 0x6E0);
	Check("create: the pair", Calls_From(from) == std::vector<std::string>({"S 6E0 F1 0", "S 6DF F1 1", "S 6DF F1 0",
		"S 6E0 F1 1"}));

	// 0x71E and 0x71F read the button the message came from (lParam).
	Checks[0x71E] = 1;
	Checks[0x71F] = 1;
	Checks[0x700] = 0;
	Command(dialog, 0x71E, reinterpret_cast<std::intptr_t>(W23dStage::Item(0x71E)));
	Command(dialog, 0x71F, reinterpret_cast<std::intptr_t>(W23dStage::Item(0x700)));
	Check("create: the resolution and observe boxes", control.LimitResolution == 1 && control.Observe == 0);
	Command(dialog, 0x71E, reinterpret_cast<std::intptr_t>(W23dStage::Item(0x700)));
	Command(dialog, 0x71F, reinterpret_cast<std::intptr_t>(W23dStage::Item(0x71F)));
	Check("create: the resolution and observe boxes again", control.LimitResolution == 0 && control.Observe == 1);

	// The password field: OK enabled while the text holds none of " ,;".
	from = W23dStage::Log.size();
	Password = "secret";
	Command(dialog, 0x72C, reinterpret_cast<std::intptr_t>(W23dStage::Item(0x72C)));
	Password = "se;cret";
	Command(dialog, 0x72C, reinterpret_cast<std::intptr_t>(W23dStage::Item(0x72C)));
	Password = "a b";
	Command(dialog, 0x72C, reinterpret_cast<std::intptr_t>(W23dStage::Item(0x72C)));
	Command(dialog, 0x72C, 0);
	Check("create: the password field", Calls_From(from) == std::vector<std::string>({"E 1 1", "E 1 0", "E 1 0"}));

	// 0x497 sets the dialog up.
	control.unknown_10 = 1;
	control.unknown_11 = 0;
	control.LimitResolution = 1;
	control.Observe = 0;
	session.GameMode = 4;
	session.unknown_0C = 0;
	WOL::PlayerSquadID = 0;
	GameOptionsClass::Instance.ScreenWidth = 800;
	Focused.clear();
	from = W23dStage::Log.size();
	Check("create: 0x497 0", WOL::Create_Game_Proc(dialog, 0x497, 0, 0) == 0);
	Check("create: 0x497: the set-up, no squad: 0x66C disabled", Calls_From(from) == std::vector<std::string>({
		"S 72C 4D1 1", "S 72C 4B4 0", "S 72C C5 8", "S 629 F1 1", "S 66C F1 0", "E 66C 0", "E 71E 1",
		"S 71E F1 1", "S 71F F1 0"}) && Focused == std::vector<void *>{W23dStage::Item(0x72C)});
	control.unknown_10 = 0;
	control.unknown_11 = 1;
	control.Observe = 1;
	session.unknown_0C = 3; // a clan quick match
	GameOptionsClass::Instance.ScreenWidth = 1024;
	from = W23dStage::Log.size();
	WOL::Create_Game_Proc(dialog, 0x497, 0, 0);
	Check("create: 0x497: a clan quick match, a wide screen", Calls_From(from) == std::vector<std::string>({
		"S 72C 4D1 1", "S 72C 4B4 0", "S 72C C5 8", "S 629 F1 0", "S 66C F1 1", "E 71E 0",
		"S 71E F1 0", "S 71F F1 1"}));
	session.unknown_0C = 0;
	WOL::PlayerSquadID = 1; // a squad
	GameOptionsClass::Instance.ScreenWidth = 1023;
	from = W23dStage::Log.size();
	WOL::Create_Game_Proc(dialog, 0x497, 0, 0);
	Check("create: 0x497: a squad", Calls_From(from) == std::vector<std::string>({"S 72C 4D1 1",
		"S 72C 4B4 0", "S 72C C5 8", "S 629 F1 0", "S 66C F1 1", "E 71E 1", "S 71E F1 1", "S 71F F1 1"}));

	// 0x4DA clicks OK (posted).
	Platform_PostedMessages().clear();
	Check("create: 0x4DA 0", WOL::Create_Game_Proc(dialog, 0x4DA, 0, 0) == 0);
	Check("create: 0x4DA: BM_CLICK posted to OK", Platform_PostedMessages().size() == 1
		&& Platform_PostedMessages()[0].Window == W23dStage::Item(1) && Platform_PostedMessages()[0].Id == 0xF5);
	Platform_PostedMessages().clear();

	// OK: GameMaxPlayers 7, the password kept, ended with 1; Cancel ended
	// with 2.
	WOL::GameMaxPlayers = 2;
	Password = "pw";
	Check("create: OK 0", Command(dialog, 1) == 0);
	Check("create: OK: 7 players, the password, ended with 1", WOL::GameMaxPlayers == 7
		&& std::strcmp(control.Text.PeekBuffer(), "pw") == 0 && control.Done && control.ResultValue == 1);
	control.Done = false;
	Check("create: Cancel 0", Command(dialog, 0x10002) == 0);
	Check("create: Cancel: ended with 2", control.Done && control.ResultValue == 2);
	control.Done = false;
	Check("create: other commands and messages 0", Command(dialog, 3) == 0 && WOL::Create_Game_Proc(dialog, 0x200, 0, 0) == 0
		&& !control.Done);

	Platform::FocusHandler = nullptr;
	Platform::ValidateRectHandler = nullptr;
	Platform::ClientRectHandler = nullptr;
	Platform::WindowRectHandler = nullptr;
	DSurface::Alternate = savedScreen;
	DSurface::Primary = savedPrimary;
	PCX::Entry lentOut;
	PCX::Instance.Pictures.Remove(Wstring("dbak6440.pcx"), &lentOut);
	W23dStage::Remove();
	session.GameMode = savedMode;
	session.unknown_0C = savedKind;
	GameOptionsClass::Instance.ScreenWidth = savedWidth;
	WOL::PlayerSquadID = 0;
	WOL::GameMaxPlayers = 0;
	Checks.clear();
}

} // namespace

int main()
{
	W20wStrings::Scope strings({{"TXT_RANK", u"Rank"}, {"TXT_UNRANKED", u"Unranked"},
		{"TXT_PLAYER_TOOLTIP_R_NOC", u"A %s %d"}, {"TXT_PLAYER_TOOLTIP_R_C_CR", u"B %s %d %s %d"},
		{"TXT_PLAYER_TOOLTIP_R_C_CUNR", u"C %s %d %s"}, {"TXT_PLAYER_TOOLTIP_UNR_NOC", u"D %s"},
		{"TXT_PLAYER_TOOLTIP_UNR_C_CR", u"E %s %s %d"}, {"TXT_PLAYER_TOOLTIP_UNR_C_CUNR", u"F %s %s"},
		{"TXT_LATENCY_ICON_TOOLTIP_NOPING", u"N %s %s %s"}, {"TXT_LATENCY_ICON_TOOLTIP_PING", u"P %s %s %d"},
		{"TXT_UNKNOWN", u"unknown"}, {"TXT_UNKNOWN_PING", u"?ms"}, {"TXT_GOOD", u"good"}, {"TXT_FAIR", u"fair"},
		{"TXT_POOR", u"poor"}});
	TestRequestAccept();
	TestRowsInUse();
	TestSendChat();
	TestPlayerTooltip();
	TestLatencyTooltip();
	TestCreateGameProc();
	if (failures == 0) {
		std::printf("w23u_setupprocs_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
