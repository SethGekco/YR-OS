// The buddy dialog's list (wave 22u, WOL pass): WOL::Refresh_Buddy_List,
// Can_Join_Selected_Buddy, Can_Join_Game, Show_Buddy_Ladder and the
// start-up constructors of BuddyStates and BuddyChannels. Expected values
// by hand from the disassembly.
//
// Refresh: the list 0x689's redraw off, each buddy found by name (0x4C5)
// or added (0x4C8) and its six cells sent to the columns 4, 0xD2, 0xE3,
// 0xF0, 0x101, 0x1A0 (name, kind, password, observers, status, ping); the
// name and status cells kind 1 in the status's colour, the others kind 0
// with no picture unless a game sets them. States: 1 BuddyDisabledFind, 2
// BuddyOffline (0x808080), 3 BuddyOnline (0xF0F0), 4 the channel's name
// (a quick lobby "Lob_41_<n>" shown by LobbyNames[n % 8] and, from n 8
// on, " " and n / 8 + 1; 0xFF4000) or BuddyOnline without a record, 5 the
// game's "%hs %d/%d" (players: users - fourth + third; slots: maximum
// less one with the fourth or fifth field set; 0xFFFF00) with the kind
// (woltrny/TXT_TOURNAMENT_GAME, wolclan/TXT_BATTLECLAN_GAME, gt18.bmp),
// observers (flags 0x600: wolrslkob with the fourth 0 and the fifth set,
// else wolreslk; without them wolob for that case), password (wolpriv,
// TXT_GAME_PASSWORD) and ping (kind 3, the latency, WOL:GamePing) cells,
// or BuddyOnline without the game, 6 BuddyPlayingGame (0x3050FF), 7 and 8
// BuddyQuickMatching (0x80FF00), any other BuddyUnknownStatus (grey).
// Then the selected buddy the current item (LB_SETCURSEL when it
// differs), the redraw on, the list invalidated, 0x703 / 0x62D / 0x5C2
// enabled (selected; joinable; a state known outside 0 to 2) and the
// ladder controls: the title "GUI:UserProfileLabel" with the name, the
// rung, points, wins, losses and disconnects of the lowered name's record
// in Ladders, GUI:UnknownStats each without one, all empty for no
// selection.
//
// Can_Join_Game: a ladder game (mode 4, flags 0x1800) only in a ladder
// mode (unknown_0C 1 to 3) and the other way round, silently; a clan game
// (mode 4, flag 0x100) needs PlayerSquadID 1 or more (TXT_NO_CLAN); the
// build and the checks' exclusive or must match (TXT_MISMATCH); a player
// needs a seat (WOL:GameFull), an observer the fourth field 0 and the
// fifth set (TXT_OBSERVER_FULL); each message to the chat output only
// with `report`.
// VERIFIES 0x79AF10
// VERIFIES 0x79BC80
// VERIFIES 0x79BA60
// VERIFIES 0x79C040
// VERIFIES 0x77CA60
// VERIFIES 0x77CC30
#include "game/buildinfo.h"
#include "game/initialvalues.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/dictionary.h"
#include "runtime/wstring.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/pcx.h"
#include "ui/ui.h"
#include "w20w_strings.h"
#include "wol/channelusers.h"
#include "wol/dictionaries.h"
#include "wol/lists.h"
#include "wol/lobbylist.h"
#include "w24m_g1_standins.h" // a mouse and a glyphless game font (FIX MessageBoxMouseNull, ChatTextFontNull)

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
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

std::u16string Wide(WideChar const * text)
{
	std::u16string out;
	for (; text != nullptr && *text != 0; ++text) {
		out.push_back(static_cast<char16_t>(*text));
	}
	return out;
}

// ---- the dialogs -------------------------------------------------------------

char Dialog = 0;      // the buddy dialog
char ChatDialog = 0;  // the dialog with the chat output 0x53F
char Controls[0x800]; // the buddy dialog's controls by id
char ChatList = 0;

int IdOf(void const * window)
{
	char const * const at = static_cast<char const *>(window);
	return at >= Controls && at < Controls + sizeof(Controls) ? static_cast<int>(at - Controls) : -1;
}

struct Cell
{
	int Column = 0;
	int Row = 0;
	int Kind = 0;
	std::u16string Label;
	std::u16string Text;
	int Color = 0;
	void * Image = nullptr;
	int Extra = 0;
};

std::vector<std::string> Items; // the list 0x689's names
int CurSel = -1;
std::vector<int> SetCurSels;
std::vector<std::intptr_t> Redraws;
std::vector<Cell> Cells;
int Invalidated = 0;
std::map<int, std::u16string> Texts; // message 0x4B2 by control
std::vector<std::pair<int, int>> Enabled;
std::vector<std::u16string> ChatLines;

std::intptr_t On_Send(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (window == &ChatList) {
		if (message == 0x4CD) {
			ChatLines.push_back(Wide(reinterpret_cast<WideChar const *>(lParam)));
		}
		// LB_GETITEMHEIGHT: an item taller than the box, no whole row (the
		// executable divides by the height; 0 only under FIX
		// ChatLineHeightZero).
		if (message == 0x1A1) {
			return 1000;
		}
		return 0;
	}
	int const id = IdOf(window);
	if (id == 0x689) {
		switch (message) {
		case 0x4C5: { // the search by name
			std::string const name = reinterpret_cast<char const *>(lParam);
			for (std::size_t i = 0; i < Items.size(); ++i) {
				if (Items[i] == name) {
					return static_cast<std::intptr_t>(i);
				}
			}
			return -1;
		}
		case 0x4C8: // the add
			Items.push_back(reinterpret_cast<char const *>(lParam));
			return static_cast<std::intptr_t>(Items.size()) - 1;
		case 0x49D:
			Redraws.push_back(lParam);
			return 0;
		case 0x188: // LB_GETCURSEL
			return CurSel;
		case 0x186: // LB_SETCURSEL
			CurSel = static_cast<int>(wParam);
			SetCurSels.push_back(CurSel);
			return 0;
		case 0x4A8: {
			auto const * const cell = reinterpret_cast<NetShare::ListCell const *>(lParam);
			Cell copy;
			copy.Column = static_cast<int>(wParam & 0xFFFF);
			copy.Row = static_cast<int>(wParam >> 16);
			copy.Kind = cell->Kind;
			copy.Label = Wide(cell->Label.PeekBuffer());
			copy.Text = Wide(cell->Text.PeekBuffer());
			copy.Color = cell->Color;
			copy.Image = cell->Image;
			copy.Extra = cell->Extra;
			Cells.push_back(copy);
			return 0;
		}
		default:
			return 0;
		}
	}
	if (message == 0x4B2 && id >= 0) {
		Texts[id] = Wide(reinterpret_cast<WideChar const *>(lParam));
	}
	return 0;
}

void Install()
{
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		if (dialog == &Dialog && id >= 0 && id < static_cast<int>(sizeof(Controls))) {
			return &Controls[id];
		}
		if (dialog == &ChatDialog && id == 0x53F) {
			return &ChatList;
		}
		return nullptr;
	};
	Platform::SendMessageHandler = &On_Send;
	Platform::EnableWindowHandler = [](void * window, int enable) {
		Enabled.emplace_back(IdOf(window), enable);
		return 0;
	};
	Platform::InvalidateRectHandler = [](void * window, void const *, int) {
		if (IdOf(window) == 0x689) {
			++Invalidated;
		}
		return 1;
	};
	Platform::WindowRectHandler = [](void * window, LTRBStruct * rect) {
		if (window == &ChatList) {
			*rect = LTRBStruct{0, 0, 400, 100};
			return 1;
		}
		return 0;
	};
	UI::DialogCount = 0;
	UI::DialogStack[UI::DialogCount++] = UI::DialogStackEntry{&ChatDialog, 0x113};
	UI::TopDialog = &ChatDialog;
}

void Clear()
{
	SetCurSels.clear();
	Redraws.clear();
	Cells.clear();
	Invalidated = 0;
	Texts.clear();
	Enabled.clear();
	ChatLines.clear();
}

// The cell of `column` (its word) for `row`; a default for none.
Cell CellAt(int column, int row)
{
	for (Cell const & cell : Cells) {
		if (cell.Column == column && cell.Row == row) {
			return cell;
		}
	}
	return Cell{-1, -1, -1, u"<none>", u"", 0, nullptr, 0};
}

int RowOf(char const * name)
{
	for (std::size_t i = 0; i < Items.size(); ++i) {
		if (Items[i] == name) {
			return static_cast<int>(i);
		}
	}
	return -1;
}

int EnabledOf(int id)
{
	int value = -1;
	for (auto const & entry : Enabled) {
		if (entry.first == id) {
			value = entry.second;
		}
	}
	return value;
}

// ---- pictures ----------------------------------------------------------------

char const * const PictureNames[] = {
	"woltrny.pcx", "wolclan.pcx", "gt18.bmp", "wolrslkob.pcx", "wolreslk.pcx", "wolob.pcx", "wolpriv.pcx",
};
constexpr int PictureCount = static_cast<int>(sizeof(PictureNames) / sizeof(PictureNames[0]));
char PictureMarks[PictureCount] = {};

// The stand-ins taken out again at exit, before PCX's destructor (its exit
// routine) deletes the surfaces left in the cache.
void Remove_Pictures()
{
	for (char const * const name : PictureNames) {
		PCX::Entry out;
		while (PCX::Instance.Pictures.Remove(Wstring(name), &out)) {
		}
	}
}

void Add_Pictures()
{
	for (int i = 0; i < PictureCount; ++i) {
		PCX::Entry entry;
		entry.Surface = reinterpret_cast<BSurface *>(&PictureMarks[i]);
		PCX::Instance.Pictures.Insert(Wstring(PictureNames[i]), entry);
	}
	static bool const registered = std::atexit(&Remove_Pictures) == 0;
	(void)registered;
}

std::string Picture(void const * surface)
{
	if (surface == nullptr) {
		return "";
	}
	for (int i = 0; i < PictureCount; ++i) {
		if (surface == &PictureMarks[i]) {
			return PictureNames[i];
		}
	}
	return "?";
}

// ---- records -----------------------------------------------------------------

// The checks' exclusive or (0x11 ^ 0x22 ^ 0x44).
constexpr unsigned Checks = 0x77;

WOL::TChannel Make_Game(char const * name, int users, int most, char const * fields, unsigned gameFlags = 0,
	unsigned flags = 0, int tournament = 0, int latency = 0)
{
	WOL::TChannel game;
	game.type = 0x29;
	std::strncpy(game.name, name, sizeof(game.name) - 1);
	game.currentUsers = users;
	game.maxUsers = most;
	game.reserved = gameFlags;
	game.flags = flags;
	game.tournament = tournament;
	game.latency = latency;
	// The build, the checks, then the third, fourth and fifth fields.
	std::snprintf(game.exInfo, sizeof(game.exInfo), "%d,%u,%s", BuildInfo::Number_Value(), Checks, fields);
	return game;
}

WOL::TChannel Chat_Channel(char const * name, int type = 0)
{
	WOL::TChannel channel;
	channel.type = type;
	std::strncpy(channel.name, name, sizeof(channel.name) - 1);
	return channel;
}

void Buddy(char const * name, int state)
{
	WOL::Buddies.Insert(Wstring(name), WOL::Buddies.Count);
	if (state >= 0) {
		WOL::BuddyStates.Insert(Wstring(name), state);
	}
}

// The six columns' words.
constexpr int NameColumn = 4;
constexpr int KindColumn = 0xD2;
constexpr int PasswordColumn = 0xE3;
constexpr int ObserverColumn = 0xF0;
constexpr int StatusColumn = 0x101;
constexpr int PingColumn = 0x1A0;

bool Plain(Cell const & cell)
{
	return cell.Kind == 0 && cell.Label.empty() && cell.Text.empty() && cell.Image == nullptr && cell.Extra == -1
		&& cell.Color == -1;
}

bool Status(char const * name, char16_t const * text, int color)
{
	int const row = RowOf(name);
	Cell const status = CellAt(StatusColumn, row);
	Cell const named = CellAt(NameColumn, row);
	std::u16string wideName;
	for (char const * c = name; *c != 0; ++c) {
		wideName.push_back(static_cast<char16_t>(*c));
	}
	return row >= 0 && status.Kind == 1 && status.Label == text && status.Text.empty() && status.Color == color
		&& named.Kind == 1 && named.Label == wideName && named.Text.empty() && named.Color == color;
}

bool Quiet(char const * name)
{
	int const row = RowOf(name);
	return Plain(CellAt(KindColumn, row)) && Plain(CellAt(PasswordColumn, row))
		&& Plain(CellAt(ObserverColumn, row)) && Plain(CellAt(PingColumn, row));
}

// ---- the tests -----------------------------------------------------------------

void TestInitializers()
{
	Check("init: buddy states 128 buckets, the name hash", WOL::BuddyStates.TableSize == 0x80
		&& WOL::BuddyStates.HashFunction == &NetShare::HashName && WOL::BuddyStates.MinTableSize == 0x80);
	Check("init: buddy channels 128 buckets, the name hash", WOL::BuddyChannels.TableSize == 0x80
		&& WOL::BuddyChannels.HashFunction == &NetShare::HashName && WOL::BuddyChannels.MinTableSize == 0x80);
}

void TestRefresh()
{
	Buddy("Ann", 1);
	Buddy("Bob", 2);
	Buddy("Cid", 3);
	Buddy("Dee", 4);
	Buddy("Eve", 4);
	Buddy("Fay", 4);
	Buddy("Gus", 4);
	Buddy("Hal", 5);
	Buddy("Ivy", 5);
	Buddy("Jo", 6);
	Buddy("Kim", 7);
	Buddy("Lee", 8);
	Buddy("Max", 9);
	Buddy("Ned", -1);
	Buddy("Tom", 5);
	Buddy("Uma", 5);
	Buddy("Val", 5);
	Buddy("Wes", 4);
	WOL::BuddyChannels.Insert(Wstring("Dee"), Chat_Channel("Lob_41_9"));
	WOL::BuddyChannels.Insert(Wstring("Eve"), Chat_Channel("Lob_41_3"));
	WOL::BuddyChannels.Insert(Wstring("Fay"), Chat_Channel("Chat 1"));
	WOL::BuddyChannels.Insert(Wstring("Wes"), Chat_Channel("Lob_41_3", 1));
	WOL::BuddyChannels.Insert(Wstring("Hal"), Chat_Channel("hal game"));
	WOL::BuddyChannels.Insert(Wstring("Ivy"), Chat_Channel("nowhere"));
	WOL::BuddyChannels.Insert(Wstring("Tom"), Chat_Channel("tour"));
	WOL::BuddyChannels.Insert(Wstring("Uma"), Chat_Channel("plain"));
	WOL::BuddyChannels.Insert(Wstring("Val"), Chat_Channel("obs"));
	WOL::Channels.Clear();
	WOL::Channels.Insert(Make_Game("HAL GAME", 3, 6, "1,0,2,x", 0x300, 0x100, 0, 120), 0);
	WOL::Channels.Insert(Make_Game("tour", 2, 4, "0,0,0", 0, 0, 1, 40), 1);
	WOL::Channels.Insert(Make_Game("plain", 5, 8, "0,1,0", 0x400, 0, 0, 0), 2);
	WOL::Channels.Insert(Make_Game("obs", 1, 2, "0,0,3", 0, 0, 0, 7), 3);
	WOL::TLadder ladder;
	ladder.rung = 7;
	ladder.points = 900;
	ladder.wins = 12;
	ladder.losses = 3;
	ladder.disconnects = 1;
	WOL::Ladders.Insert(Wstring("dee"), ladder);

	Items = {"Bob"}; // already listed: found, not added
	CurSel = -1;
	InitialValues::g_b76e24 = "Dee";
	Clear();
	WOL::Refresh_Buddy_List(&Dialog);

	Check("refresh: Bob found, the others added in order", Items == std::vector<std::string>{"Bob", "Ann", "Cid", "Dee",
		"Eve", "Fay", "Gus", "Hal", "Ivy", "Jo", "Kim", "Lee", "Max", "Ned", "Tom", "Uma", "Val", "Wes"});
	Check("refresh: six cells a buddy", Cells.size() == 18 * 6 && CellAt(NameColumn, 0).Label == u"Bob"
		&& Cells[0].Column == NameColumn && Cells[1].Column == KindColumn && Cells[2].Column == PasswordColumn
		&& Cells[3].Column == ObserverColumn && Cells[4].Column == StatusColumn && Cells[5].Column == PingColumn
		&& Cells[0].Row == 1);
	Check("refresh: the redraw off, then on", Redraws == std::vector<std::intptr_t>{1, 0} && Invalidated == 1);
	Check("refresh: state 1", Status("Ann", u"Find disabled", 0x808080) && Quiet("Ann"));
	Check("refresh: state 2", Status("Bob", u"Offline", 0x808080) && Quiet("Bob"));
	Check("refresh: state 3", Status("Cid", u"Online", 0xF0F0) && Quiet("Cid"));
	Check("refresh: state 4, quick lobby 9 is lobby 1, second of its name", Status("Dee", u"Lobby B 2", 0xFF4000)
		&& Quiet("Dee"));
	Check("refresh: state 4, quick lobby 3", Status("Eve", u"Lobby D", 0xFF4000));
	Check("refresh: state 4, a chat channel's name", Status("Fay", u"Chat 1", 0xFF4000));
	Check("refresh: state 4, a lobby name in a channel of another type", Status("Wes", u"Lob_41_3", 0xFF4000));
	Check("refresh: state 4 without a channel", Status("Gus", u"Online", 0xF0F0));
	Check("refresh: state 5 without the game", Status("Ivy", u"Online", 0xF0F0) && Quiet("Ivy"));
	Check("refresh: state 6", Status("Jo", u"Playing", 0x3050FF));
	Check("refresh: state 7 and 8", Status("Kim", u"Quick", 0x80FF00) && Status("Lee", u"Quick", 0x80FF00));
	Check("refresh: other states", Status("Max", u"Unknown", 0x808080) && Status("Ned", u"Unknown", 0x808080)
		&& Quiet("Max"));

	// The games.
	int const hal = RowOf("Hal");
	Check("refresh: a clan game, players and slots", Status("Hal", u"HAL GAME 4/5", 0xFFFF00));
	Cell const halKind = CellAt(KindColumn, hal);
	Check("refresh: clan game kind", halKind.Kind == 2 && Picture(halKind.Image) == "wolclan.pcx"
		&& halKind.Text == u"Clan game" && halKind.Label.empty());
	Cell const halPassword = CellAt(PasswordColumn, hal);
	Check("refresh: password", halPassword.Kind == 2 && Picture(halPassword.Image) == "wolpriv.pcx"
		&& halPassword.Text == u"Password");
	Cell const halObservers = CellAt(ObserverColumn, hal);
	Check("refresh: observers only, with the game's 0x200",
		halObservers.Kind == 2 && Picture(halObservers.Image) == "wolrslkob.pcx" && halObservers.Text.empty());
	Cell const halPing = CellAt(PingColumn, hal);
	Check("refresh: ping", halPing.Kind == 3 && halPing.Extra == 120 && halPing.Text == u"Ping 120"
		&& halPing.Image == nullptr);

	int const tom = RowOf("Tom");
	Check("refresh: a tournament game", Status("Tom", u"tour 2/4", 0xFFFF00));
	Cell const tomKind = CellAt(KindColumn, tom);
	Check("refresh: tournament kind", tomKind.Kind == 2 && Picture(tomKind.Image) == "woltrny.pcx"
		&& tomKind.Text == u"Tournament");
	Check("refresh: tournament without password or observers", Plain(CellAt(PasswordColumn, tom))
		&& Plain(CellAt(ObserverColumn, tom)) && CellAt(PingColumn, tom).Extra == 40);

	int const uma = RowOf("Uma");
	Check("refresh: a plain game, the fourth field a seat", Status("Uma", u"plain 4/7", 0xFFFF00));
	Cell const umaKind = CellAt(KindColumn, uma);
	Check("refresh: plain kind", umaKind.Kind == 2 && Picture(umaKind.Image) == "gt18.bmp" && umaKind.Text.empty());
	Cell const umaObservers = CellAt(ObserverColumn, uma);
	Check("refresh: 0x400 without observers only", umaObservers.Kind == 2
		&& Picture(umaObservers.Image) == "wolreslk.pcx");

	int const val = RowOf("Val");
	Check("refresh: an observers' game", Status("Val", u"obs 1/1", 0xFFFF00));
	Cell const valObservers = CellAt(ObserverColumn, val);
	Check("refresh: observers only, no flags", valObservers.Kind == 2 && Picture(valObservers.Image) == "wolob.pcx");

	// The selection and the buttons.
	Check("refresh: the selected buddy made current", SetCurSels == std::vector<int>{RowOf("Dee")});
	Check("refresh: Dee in a channel: all three enabled", EnabledOf(0x703) == 1 && EnabledOf(0x62D) == 1
		&& EnabledOf(0x5C2) == 1);
	Check("refresh: the ladder title", Texts[0x6EF] == u"Profile of Dee");
	Check("refresh: the ladder record", Texts[0x6F4] == u"7" && Texts[0x6F5] == u"900" && Texts[0x6F0] == u"12"
		&& Texts[0x6F1] == u"3" && Texts[0x701] == u"1");

	// Bob offline, no record; the selection moved only once.
	InitialValues::g_b76e24 = "Bob";
	Clear();
	WOL::Refresh_Buddy_List(&Dialog);
	Check("refresh 2: no buddy added", Items.size() == 18 && Cells.size() == 18 * 6);
	Check("refresh 2: Bob made current", SetCurSels == std::vector<int>{0});
	Check("refresh 2: offline: not joinable, state within 0 to 2", EnabledOf(0x703) == 1 && EnabledOf(0x62D) == 0
		&& EnabledOf(0x5C2) == 0);
	Check("refresh 2: no record", Texts[0x6EF] == u"Profile of Bob" && Texts[0x6F4] == u"No stats"
		&& Texts[0x6F5] == u"No stats" && Texts[0x6F0] == u"No stats" && Texts[0x6F1] == u"No stats"
		&& Texts[0x701] == u"No stats");
	Clear();
	WOL::Refresh_Buddy_List(&Dialog);
	Check("refresh 3: the current item already Bob: not set again", SetCurSels.empty());

	// No selection.
	InitialValues::g_b76e24 = "";
	Clear();
	WOL::Refresh_Buddy_List(&Dialog);
	Check("refresh 4: no selection: none current", SetCurSels == std::vector<int>{-1});
	Check("refresh 4: nothing enabled", EnabledOf(0x703) == 0 && EnabledOf(0x62D) == 0 && EnabledOf(0x5C2) == 0);
	Check("refresh 4: the ladder controls emptied", Texts.size() == 6 && Texts[0x6EF].empty() && Texts[0x6F4].empty()
		&& Texts[0x701].empty());

	// A selection not listed, with no state.
	InitialValues::g_b76e24 = "Zed";
	Clear();
	WOL::Refresh_Buddy_List(&Dialog);
	Check("refresh 5: not found: none current (already)", SetCurSels.empty());
	Check("refresh 5: selected, no state", EnabledOf(0x703) == 1 && EnabledOf(0x62D) == 0 && EnabledOf(0x5C2) == 0);

	// Max (9): a known state above 2.
	InitialValues::g_b76e24 = "Max";
	Clear();
	WOL::Refresh_Buddy_List(&Dialog);
	Check("refresh 6: state 9 enables 0x5C2, not joinable", EnabledOf(0x62D) == 0 && EnabledOf(0x5C2) == 1);
	InitialValues::g_b76e24 = "";
}

void TestJoinSelected()
{
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 0;
	session.unknown_0C = 0;
	Game::ObserverMode = 0;

	InitialValues::g_b76e24 = "Hal";
	Check("join selected: a game with a seat", WOL::Can_Join_Selected_Buddy());
	Game::ObserverMode = 1;
	Check("join selected: an observers' seat", WOL::Can_Join_Selected_Buddy());
	InitialValues::g_b76e24 = "Uma";
	Check("join selected: no observers' seat", !WOL::Can_Join_Selected_Buddy());
	Game::ObserverMode = 0;
	Check("join selected: a player's seat", WOL::Can_Join_Selected_Buddy());
	InitialValues::g_b76e24 = "Ivy";
	Check("join selected: the game not listed", !WOL::Can_Join_Selected_Buddy());
	InitialValues::g_b76e24 = "Gus";
	Check("join selected: in a chat channel, even without its record", WOL::Can_Join_Selected_Buddy());
	InitialValues::g_b76e24 = "Jo";
	Check("join selected: playing", !WOL::Can_Join_Selected_Buddy());
	InitialValues::g_b76e24 = "Ned";
	Check("join selected: no state", !WOL::Can_Join_Selected_Buddy());
	InitialValues::g_b76e24 = "";
	Check("join selected: no selection", !WOL::Can_Join_Selected_Buddy());
	Check("join selected: never reported", ChatLines.empty());
}

void TestJoinGame()
{
	SessionClass & session = SessionClass::Instance;
	ChatLines.clear();

	// Ladder games and modes.
	session.GameMode = 4;
	session.unknown_0C = 0;
	WOL::TChannel const ladder = Make_Game("lad", 1, 4, "0,0,0", 0x800);
	Check("game: a ladder game outside a ladder mode", !WOL::Can_Join_Game(&ladder, true, false) && ChatLines.empty());
	session.unknown_0C = 2;
	Check("game: a ladder game in a ladder mode", WOL::Can_Join_Game(&ladder, true, false));
	WOL::TChannel const ladder2 = Make_Game("lad", 1, 4, "0,0,0", 0x1000);
	Check("game: flag 0x1000 a ladder game too", WOL::Can_Join_Game(&ladder2, true, false));
	WOL::TChannel const plain = Make_Game("p", 1, 4, "0,0,0");
	Check("game: a plain game in a ladder mode", !WOL::Can_Join_Game(&plain, true, false) && ChatLines.empty());
	session.GameMode = 0;
	session.unknown_0C = 3;
	Check("game: no internet mode: never a ladder game", !WOL::Can_Join_Game(&ladder, true, false)
		&& ChatLines.empty());
	session.unknown_0C = 0;
	Check("game: no internet mode, no ladder mode", WOL::Can_Join_Game(&ladder, true, false));

	// The clan.
	session.GameMode = 4;
	WOL::TChannel const clan = Make_Game("c", 1, 4, "0,0,0", 0x100);
	WOL::PlayerSquadID = 0;
	Check("game: a clan game without a clan, unreported", !WOL::Can_Join_Game(&clan, false, false) && ChatLines.empty());
	Check("game: reported", !WOL::Can_Join_Game(&clan, true, false) && ChatLines == std::vector<std::u16string>{u"No clan"});
	WOL::PlayerSquadID = 5;
	Check("game: with a clan", WOL::Can_Join_Game(&clan, true, false));
	WOL::PlayerSquadID = 0;
	session.GameMode = 0;
	Check("game: a clan's flag outside the internet mode", WOL::Can_Join_Game(&clan, true, false));

	// The build and the checks.
	ChatLines.clear();
	WOL::TChannel build = plain;
	std::snprintf(build.exInfo, sizeof(build.exInfo), "%d,%u,0,0,0", BuildInfo::Number_Value() + 1, Checks);
	Check("game: another build", !WOL::Can_Join_Game(&build, true, false) && ChatLines == std::vector<std::u16string>{
		u"Mismatch"});
	WOL::TChannel checks = plain;
	std::snprintf(checks.exInfo, sizeof(checks.exInfo), "%d,%u,0,0,0", BuildInfo::Number_Value(), Checks ^ 1);
	Check("game: other checks", !WOL::Can_Join_Game(&checks, true, false) && ChatLines.size() == 2);
	Check("game: unreported mismatch", !WOL::Can_Join_Game(&checks, false, false) && ChatLines.size() == 2);

	// The seats.
	ChatLines.clear();
	WOL::TChannel const full = Make_Game("f", 5, 6, "0,0,1"); // 5 players, 6 - 1 slots
	Check("game: full", !WOL::Can_Join_Game(&full, true, false) && ChatLines == std::vector<std::u16string>{u"Full"});
	WOL::TChannel const third = Make_Game("t", 4, 6, "1,0,1"); // 4 + 1 players, 5 slots
	Check("game: the third field counts players", !WOL::Can_Join_Game(&third, false, false));
	WOL::TChannel const fourth = Make_Game("f4", 5, 6, "0,1,0"); // 5 - 1 players, 5 slots
	Check("game: the fourth field does not", WOL::Can_Join_Game(&fourth, false, false));
	WOL::TChannel const open = Make_Game("o", 4, 5, "0,0,0"); // 4 players, 5 slots
	Check("game: a seat", WOL::Can_Join_Game(&open, false, false));
	ChatLines.clear();
	Check("game: an observer of a game with no observers' seat", !WOL::Can_Join_Game(&open, true, true)
		&& ChatLines == std::vector<std::u16string>{u"No observers"});
	Check("game: an observer of a full game with one", WOL::Can_Join_Game(&full, true, true));
	Check("game: the fourth field set: no observers", !WOL::Can_Join_Game(&fourth, false, true));
}

void TestLadder()
{
	WOL::TLadder ladder;
	ladder.rung = 2;
	ladder.points = 50;
	ladder.wins = 4;
	ladder.losses = 5;
	ladder.disconnects = 0;
	WOL::Ladders.Insert(Wstring("ann"), ladder);
	InitialValues::g_b76e24 = "ANN";
	Texts.clear();
	WOL::Show_Buddy_Ladder(&Dialog);
	Check("ladder: the lowered name's record, the name as selected",
		Texts[0x6EF] == u"Profile of ANN" && Texts[0x6F4] == u"2" && Texts[0x6F5] == u"50" && Texts[0x6F0] == u"4"
			&& Texts[0x6F1] == u"5" && Texts[0x701] == u"0");
	InitialValues::g_b76e24 = "";
}

} // namespace

int main()
{
	W20wStrings::Scope strings({{"WOL:BuddyDisabledFind", u"Find disabled"}, {"WOL:BuddyOffline", u"Offline"},
		{"WOL:BuddyOnline", u"Online"}, {"WOL:BuddyQuickMatching", u"Quick"}, {"WOL:BuddyPlayingGame", u"Playing"},
		{"WOL:BuddyUnknownStatus", u"Unknown"}, {"TXT_TOURNAMENT_GAME", u"Tournament"},
		{"TXT_BATTLECLAN_GAME", u"Clan game"}, {"TXT_GAME_PASSWORD", u"Password"}, {"WOL:GamePing", u"Ping %d"},
		{"GUI:UserProfileLabel", u"Profile of %hs"}, {"GUI:UnknownStats", u"No stats"}, {"TXT_NO_CLAN", u"No clan"},
		{"TXT_MISMATCH", u"Mismatch"}, {"WOL:GameFull", u"Full"}, {"TXT_OBSERVER_FULL", u"No observers"}});
	static WideChar const lobbyB[] = u"Lobby B";
	static WideChar const lobbyD[] = u"Lobby D";
	WOL::LobbyNames[1] = lobbyB;
	WOL::LobbyNames[3] = lobbyD;
	WOL::RulesCRC = 0x11;
	WOL::ArtCRC = 0x22;
	WOL::AICRC = 0x44;
	Install();
	Add_Pictures();

	TestInitializers();
	TestRefresh();
	TestJoinSelected();
	TestJoinGame();
	TestLadder();

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w22u_a_buddylist: all passed\n");
	return 0;
}
