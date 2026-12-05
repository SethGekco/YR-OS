// The internet lobby's user list (wave 22w, WOL pass):
// WOL::Refresh_Lobby_Lists and its rank pictures. Expected values by hand
// from the disassembly.
//
// Pictures: digit n is "number<n>.pcx", nothing above 9; the insignia
// thresholds (points above 2000, 1500, 1000, 500, 250, 150, 80, 60, 31)
// and "private.pcx" below, nothing for no record.
//
// Refresh: a setup dialog (0xC2, 0xC9, 0xBC, 0xBD) up: its rows refreshed
// (RefreshRows, seen by OldOptionsText keeping the OptionsText put there
// without `full`); the chat dialog (0x6B): nothing; the buddy dialog
// (0x116): its list (Refresh_Buddy_List, seen by its list 0x689's redraw
// switched off and on before the user list is emptied) and then its user
// list; else the lobby's (0x113); none: nothing. The list's selection
// kept by name (put back for `keep` 0 only), emptied, the rows added with
// the redraw off, the count of users ("%d", "%d  (%d)" with a selection)
// in control 0x60B, the redraw on, the list invalidated.
//
// A chat channel's row: the name (LB_SETITEMDATA the user's place), the
// tooltip TXT_UNRANKED or "TXT_RANK rung" (the active ladder table), the
// locale "(x)" before it (the wide name through "%hs": its first letter);
// in a quick match a non-operator's team colour; the clan "[abbr]" (the
// full name its tooltip); the rung; the operator's or voice's mark; with a
// high-score record the rank's three digits (each tooltip TXT_OPER), the
// insignia and the co-operative mark (every mission's bit). A game
// channel's row (lower-case): the seat's colour swatch, the clan or
// "(Rank n)", the side's flag (TXT_GDI for 0 to 4, TXT_NOD for 5 to 8),
// the host's or the accepted mark, the game mode's slot +0x78 with the
// dialog, the ping (MSG:PingInfo, TXT_UNKNOWN_PING for none; kind 0 on
// this player's own row); with no more than one house type nothing after
// the emptying (the redraw left off). The list stand-in is w22w_userlist.h,
// the strings w20w_strings.h, the net-util object w21w_fakes.h's.
// VERIFIES 0x783C80
// VERIFIES 0x783A90
// VERIFIES 0x783B80
#include "coopcamp/coopcampaignini.h"
#include "game/initialvalues.h"
#include "housetype/housetypeclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "runtime/dictionary.h"
#include "runtime/wstring.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/netshare.h"
#include "ui/pcx.h"
#include "ui/ui.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "w22w_userlist.h"
#include "wol/channelusers.h"
#include "wol/dictionaries.h"
#include "wol/lists.h"
#include "wol/lobbylist.h"

#include <cstdio>
#include <cstdlib>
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

// ---- pictures --------------------------------------------------------------

char const * const PictureNames[] = {
	"number0.pcx", "number1.pcx", "number2.pcx", "number3.pcx", "number4.pcx", "number5.pcx", "number6.pcx",
	"number7.pcx", "number8.pcx", "number9.pcx", "private.pcx", "corporal.pcx", "sergeant.pcx", "lieutena.pcx",
	"major.pcx", "colonel.pcx", "briggenr.pcx", "general.pcx", "stargen.pcx", "comchief.pcx", "woloper.pcx",
	"wolvoice.pcx", "cooperat.pcx", "usai.pcx", "japi.pcx", "frai.pcx", "geri.pcx", "gbri.pcx", "djbi.pcx",
	"arbi.pcx", "lati.pcx", "rusi.pcx", "wolhost.pcx", "wolacpt.pcx",
};
constexpr int PictureCount = static_cast<int>(sizeof(PictureNames) / sizeof(PictureNames[0]));
char PictureMarks[PictureCount] = {}; // each picture's stand-in surface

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

// The name of the picture `surface` stands for, "" for null, "?" for any
// other.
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

WOL::THighscore Score(unsigned points, unsigned rank = 0, unsigned accomplishments = 0)
{
	WOL::THighscore score;
	score.points = points;
	score.rank = rank;
	score.accomplishments = accomplishments;
	return score;
}

void TestPictures()
{
	bool digits = true;
	for (unsigned digit = 0; digit <= 9; ++digit) {
		digits = digits && Picture(WOL::Rank_Digit_Picture(digit)) == "number" + std::to_string(digit) + ".pcx";
	}
	Check("digits: number0 to number9", digits);
	Check("digits: none above 9", WOL::Rank_Digit_Picture(10) == nullptr
		&& WOL::Rank_Digit_Picture(0xFFFFFFFFu) == nullptr);

	Check("insignia: none for no record", WOL::Rank_Insignia_Picture(nullptr) == nullptr);
	struct Case
	{
		unsigned Points;
		char const * Name;
	};
	for (Case const & item : {Case{2001, "comchief.pcx"}, Case{2000, "stargen.pcx"}, Case{1501, "stargen.pcx"},
			Case{1500, "general.pcx"}, Case{1001, "general.pcx"}, Case{1000, "briggenr.pcx"}, Case{501, "briggenr.pcx"},
			Case{500, "colonel.pcx"}, Case{251, "colonel.pcx"}, Case{250, "major.pcx"}, Case{151, "major.pcx"},
			Case{150, "lieutena.pcx"}, Case{81, "lieutena.pcx"}, Case{80, "sergeant.pcx"}, Case{61, "sergeant.pcx"},
			Case{60, "corporal.pcx"}, Case{32, "corporal.pcx"}, Case{31, "private.pcx"}, Case{0, "private.pcx"},
			Case{0x80000000u, "comchief.pcx"}}) {
		WOL::THighscore const score = Score(item.Points);
		std::string const what = "insignia: " + std::to_string(item.Points) + " points";
		Check(what.c_str(), Picture(WOL::Rank_Insignia_Picture(&score)) == item.Name);
	}
}

// ---- the list --------------------------------------------------------------

// The dialog stack: the user list's dialog (W22wUsers::Dialog) pushed
// with `value`, over the others given.
char Other = 0;
// The buddy dialog's list 0x689 (Refresh_Buddy_List's): the user list's
// stand-in dialog has no such control, so its messages go to a null
// window, which the handler before the Scope gets. The redraw switch
// 0x49D recorded, with the user list's resets when it is switched on;
// LB_GETCURSEL -1 (none).
std::vector<std::intptr_t> BuddyRedraws;
int BuddyResetsSeen = -1;

std::intptr_t Buddy_Send(void * window, unsigned message, std::uintptr_t, std::intptr_t lParam)
{
	if (window != nullptr) {
		return 0;
	}
	if (message == 0x49D) {
		BuddyRedraws.push_back(lParam);
		if (lParam == 0) {
			BuddyResetsSeen = W22wUsers::Active->Resets;
		}
	}
	return message == 0x188 ? -1 : 0;
}

void Stack(std::vector<int> const & below, int value)
{
	UI::DialogCount = 0;
	for (int other : below) {
		UI::DialogStack[UI::DialogCount++] = UI::DialogStackEntry{&Other, other};
	}
	if (value != 0) {
		UI::DialogStack[UI::DialogCount++] = UI::DialogStackEntry{&W22wUsers::Dialog, value};
	}
}

WOL::TUser Named(char const * name, unsigned flags = 0, char const * abbrev = "", char const * squad = "",
	unsigned ip = 0)
{
	WOL::TUser user = W21w::User(name, flags, 0, ip);
	std::strcpy(user.squadabbrev, abbrev);
	std::strcpy(user.squadname, squad);
	return user;
}

void Set_Users(std::vector<WOL::TUser> const & users)
{
	WOL::Users.Clear();
	for (WOL::TUser const & user : users) {
		WOL::Users.Insert(user, WOL::Users.Count);
	}
}

Dictionary<Wstring, WOL::TLadder> Ladders(0x80, &NetShare::HashName);

void Set_Rung(char const * name, unsigned rung)
{
	WOL::TLadder ladder;
	ladder.rung = rung;
	Ladders.Insert(Wstring(name), ladder);
}

bool Is(W22wUsers::Cell const & cell, int kind, char16_t const * label, char16_t const * text)
{
	return cell.Kind == kind && cell.Label == label && cell.Text == text;
}

void Columns()
{
	WOL::UserNameColumn = 0;
	WOL::UserClanColumn = 1;
	WOL::UserLadderColumn = 2;
	WOL::UserStatusColumn = 3;
	WOL::UserHundredsColumn = 4;
	WOL::UserTensColumn = 5;
	WOL::UserOnesColumn = 6;
	WOL::UserInsigniaColumn = 7;
	WOL::UserCoopColumn = 8;
	WOL::PlayerClanColumn = 11;
	WOL::PlayerSideColumn = 12;
	WOL::PlayerMarkColumn = 13;
	WOL::PlayerPingColumn = 14;
}

void TestDialogs()
{
	// None up: nothing.
	{
		W22wUsers::Scope list;
		Stack({}, 0);
		WOL::Refresh_Lobby_Lists(0, false);
		Check("no dialog: nothing", list.Resets == 0 && list.Redraws.empty());
	}
	// The chat dialog over the lobby: nothing.
	{
		W22wUsers::Scope list;
		UI::DialogCount = 0;
		UI::DialogStack[UI::DialogCount++] = UI::DialogStackEntry{&W22wUsers::Dialog, 0x113};
		UI::DialogStack[UI::DialogCount++] = UI::DialogStackEntry{&Other, 0x6B};
		WOL::Refresh_Lobby_Lists(0, false);
		Check("chat dialog: the lobby not refreshed", list.Resets == 0 && list.Redraws.empty());
	}
	// A setup dialog over the lobby: its rows refreshed without full. The
	// rows are closed (the executable reads an empty row's null node when
	// it refreshes the rows).
	NodeNameType shut{};
	NetShare::ClosedSlot = &shut;
	for (NodeNameType *& row : SessionClass::Instance.PlayerRowNodes) {
		row = &shut;
	}
	for (int value : {0xC2, 0xC9, 0xBC, 0xBD}) {
		W22wUsers::Scope list;
		UI::DialogCount = 0;
		UI::DialogStack[UI::DialogCount++] = UI::DialogStackEntry{&W22wUsers::Dialog, 0x113};
		UI::DialogStack[UI::DialogCount++] = UI::DialogStackEntry{&Other, value};
		std::strcpy(NetShare::OptionsText, "seen");
		NetShare::OldOptionsText[0] = 0;
		WOL::Refresh_Lobby_Lists(0, false);
		std::string const what = "setup dialog " + std::to_string(value) + ": its rows, not the lobby";
		Check(what.c_str(), std::strcmp(NetShare::OldOptionsText, "seen") == 0 && list.Resets == 0);
	}
	for (NodeNameType *& row : SessionClass::Instance.PlayerRowNodes) {
		row = nullptr;
	}
	NetShare::ClosedSlot = nullptr;
	// The buddy dialog: its list first (Refresh_Buddy_List: no buddies,
	// the buddy list's redraw off and on), then its user list.
	{
		std::intptr_t (*const send)(void *, unsigned, std::uintptr_t, std::intptr_t) = Platform::SendMessageHandler;
		Platform::SendMessageHandler = &Buddy_Send;
		BuddyRedraws.clear();
		BuddyResetsSeen = -1;
		{
			W22wUsers::Scope list;
			Stack({0x113}, 0x116);
			WOL::Refresh_Lobby_Lists(0, false);
			Check("buddy dialog: its buddies, then its users", BuddyRedraws == std::vector<std::intptr_t>{1, 0}
				&& BuddyResetsSeen == 0 && list.Resets == 1 && list.Counts == "0");
		}
		Platform::SendMessageHandler = send;
	}
	UI::DialogCount = 0;
}

void TestChatChannel()
{
	SessionClass & session = SessionClass::Instance;
	W21w::Chat chat; // the locale needs the chat object
	Set_Users({Named("Al", 1, "AB", "Alpha Bravo"), Named("bob", 2), Named("Cy")});
	Set_Rung("al", 5);
	WOL::Highscores.Insert(Wstring("bob"), Score(600, 123, 3));
	WOL::Highscores.Insert(Wstring("cy"), Score(10, 7, 1));
	WOL::Locales.Insert(Wstring("cy"), 2);
	CoopCampaignINIClass::Instance.Loaded = true;
	CoopCampaignINIClass::Instance.Count = 2;

	{
		W22wUsers::Scope list;
		Stack({}, 0x113);
		// "bob" selected before: put back at his new place.
		list.Items = {u"x", u"bob"};
		list.CurSel = 1;
		WOL::Refresh_Lobby_Lists(0, false);
		Check("chat: emptied once, the rows, redraw off then on", list.Resets == 1
			&& list.Items == std::vector<std::u16string>{u"Al", u"bob", u"Cy"} && list.Redraws == std::vector<std::intptr_t>{1, 0}
			&& list.Invalidated == 1);
		Check("chat: each row's data its place", list.Data == std::vector<std::intptr_t>{0, 1, 2});
		Check("chat: the selection put back by name", list.SetCurSels == std::vector<int>{1});
		Check("chat: the count", list.Counts == "3");

		std::vector<W22wUsers::Cell> const name = list.Column(0);
		Check("chat: name cells", name.size() == 3 && Is(name[0], 1, u"Al", u"Rank 5") && name[0].Color == -1
			&& Is(name[1], 1, u"bob", u"Unranked") && Is(name[2], 1, u"Cy", u"(D) Unranked")
			&& name[0].Row == 0 && name[2].Row == 2);
		std::vector<W22wUsers::Cell> const clan = list.Column(1);
		Check("chat: clan cells", clan.size() == 3 && Is(clan[0], 1, u"[AB]", u"Alpha Bravo")
			&& Is(clan[1], 1, u"", u"Unranked") && Is(clan[2], 1, u"", u"(D) Unranked"));
		std::vector<W22wUsers::Cell> const rung = list.Column(2);
		Check("chat: rung cells", rung.size() == 3 && Is(rung[0], 1, u"5", u"") && Is(rung[1], 1, u"", u"Unranked")
			&& Is(rung[2], 1, u"", u"(D) Unranked"));
		// The operator's and the voice's marks keep the label before.
		std::vector<W22wUsers::Cell> const status = list.Column(3);
		Check("chat: status cells", status.size() == 3 && Is(status[0], 2, u"5", u"Op")
			&& Picture(status[0].Image) == "woloper.pcx" && Is(status[1], 2, u"", u"Voice")
			&& Picture(status[1].Image) == "wolvoice.pcx" && Is(status[2], 1, u"", u""));
		// Al has no record: his row ends there. bob's rank 123, Cy's 7.
		std::vector<W22wUsers::Cell> const hundreds = list.Column(4);
		std::vector<W22wUsers::Cell> const tens = list.Column(5);
		std::vector<W22wUsers::Cell> const ones = list.Column(6);
		Check("chat: digits for bob and Cy only", hundreds.size() == 2 && tens.size() == 2 && ones.size() == 2
			&& hundreds[0].Row == 1 && hundreds[1].Row == 2);
		Check("chat: bob's digits 1 2 3", hundreds[0].Kind == 2 && Picture(hundreds[0].Image) == "number1.pcx"
			&& tens[0].Kind == 2 && Picture(tens[0].Image) == "number2.pcx" && ones[0].Kind == 2
			&& Picture(ones[0].Image) == "number3.pcx" && hundreds[0].Text == u"Op" && ones[0].Text == u"Op");
		Check("chat: Cy's digits: only the ones", Is(hundreds[1], 1, u"", u"Op") && Is(tens[1], 1, u"", u"Op")
			&& ones[1].Kind == 2 && Picture(ones[1].Image) == "number7.pcx");
		std::vector<W22wUsers::Cell> const insignia = list.Column(7);
		Check("chat: insignia", insignia.size() == 2 && insignia[0].Kind == 2
			&& Picture(insignia[0].Image) == "briggenr.pcx" && insignia[1].Kind == 2
			&& Picture(insignia[1].Image) == "private.pcx" && insignia[1].Text == u"Op");
		// Two missions: bits 1 and 2 both (bob's 3), not Cy's 1.
		std::vector<W22wUsers::Cell> const coop = list.Column(8);
		Check("chat: co-operative marks", coop.size() == 2 && coop[0].Kind == 2
			&& Picture(coop[0].Image) == "cooperat.pcx" && Is(coop[1], 1, u"", u"Op"));
		Check("chat: the last locale kept", W22wUsers::Wide(WOL::LocaleText) == u"(D)");
	}

	// Kept (`keep` 1): no selection put back; a selection counted.
	{
		W22wUsers::Scope list;
		Stack({}, 0x113);
		list.Items = {u"bob"};
		list.CurSel = 0;
		list.SelCount = 2;
		WOL::Refresh_Lobby_Lists(1, false);
		Check("chat, kept: no selection put back", list.SetCurSels.empty() && list.Resets == 1);
		Check("chat, kept: the count with the selection", list.Counts == "3  (2)");
	}

	// A quick match: a non-operator in his team's colour (Teams by the
	// narrowed name); the operator not.
	{
		W22wUsers::Scope list;
		Stack({}, 0x113);
		session.GameMode = 4;
		session.unknown_0C = 3;
		WOL::Teams.Insert(Wstring("bob"), 2);
		WOL::Teams.Insert(Wstring("Al"), 3);
		WOL::Refresh_Lobby_Lists(0, false);
		std::vector<W22wUsers::Cell> const name = list.Column(0);
		Check("quick match: bob in team 2's colour, the others none", name.size() == 3 && name[0].Color == -1
			&& name[1].Color == 0xE2742A && name[1].Label == u"bob" && name[2].Color == -1);
		session.GameMode = 0;
		session.unknown_0C = 0;
		int team = 0;
		WOL::Teams.Remove(Wstring("bob"), &team);
		WOL::Teams.Remove(Wstring("Al"), &team);
	}

	// No chat object: the locale's name not made (its text "" before the
	// tooltip).
	{
		W22wUsers::Scope list;
		Stack({}, 0x113);
		WOL::IChat * const saved = WOL::Chat;
		WOL::Chat = nullptr;
		WOL::Refresh_Lobby_Lists(0, false);
		WOL::Chat = saved;
		std::vector<W22wUsers::Cell> const name = list.Column(0);
		Check("no chat object: no locale", name.size() == 3 && name[2].Text == u"Unranked");
	}

	WOL::THighscore score;
	WOL::Highscores.Remove(Wstring("bob"), &score);
	WOL::Highscores.Remove(Wstring("cy"), &score);
	int locale = 0;
	WOL::Locales.Remove(Wstring("cy"), &locale);
	WOL::TLadder ladder;
	Ladders.Remove(Wstring("al"), &ladder);
	CoopCampaignINIClass::Instance.Loaded = false;
	CoopCampaignINIClass::Instance.Count = 0;
	WOL::Users.Clear();
	UI::DialogCount = 0;
}

struct Mode : MPGameModeClass
{
	std::vector<void *> Asked;
	int FirstValidMapIndex() override { return 0; }
	int RandomHumanCountryIndex() override { return 0; }
	bool SpawnBaseUnits(HouseClass *, unsigned) override { return false; }
	bool GenerateStartingUnits(HouseClass *, int &) override { return false; }
	void vt_entry_78(void * dialog) override { Asked.push_back(dialog); }
};

void TestGameChannel()
{
	SessionClass & session = SessionClass::Instance;
	std::memset(static_cast<void *>(&WOL::Channel), 0, sizeof(WOL::Channel));
	WOL::Channel.type = 0x29;
	Set_Users({Named("Me", 0, "", "", 1), Named("Bo", 0, "", "", 2), Named("Cat", 0, "CT", "Cats", 3)});
	Set_Rung("bo", 9);

	// One house type or none: the list emptied, nothing more (the redraw
	// left off, no count).
	HouseTypeClass::Array.Clear();
	{
		W22wUsers::Scope list;
		Stack({}, 0x113);
		WOL::Refresh_Lobby_Lists(0, false);
		Check("game, no countries: emptied, then nothing", list.Resets == 1 && list.Items.empty()
			&& list.Redraws == std::vector<std::intptr_t>{1} && list.Cells.empty() && list.Counts.empty()
			&& list.Invalidated == 0);
	}

	HouseTypeClass::Array.AddItem(nullptr);
	HouseTypeClass::Array.AddItem(nullptr);
	std::memset(static_cast<void *>(WOL::GameSeats), 0, sizeof(WOL::GameSeats));
	WOL::GameSeats[0].Side = -1;
	WOL::GameSeats[0].Color = 1;
	WOL::GameSeats[1].Side = 6;
	WOL::GameSeats[1].Color = 2;
	WOL::GameSeats[1].Accepted = 1;
	WOL::GameSeats[2].Side = 2;
	WOL::GameSeats[2].Color = 0;
	W21w::NetUtil net;
	net.Averages[1] = 50;
	net.Averages[2] = 120;
	Mode mode;
	session.MPGameMode = &mode;
	{
		W22wUsers::Scope list;
		Stack({}, 0x113);
		WOL::Refresh_Lobby_Lists(0, false);
		Check("game: the rows lower-case, no item data", list.Items == std::vector<std::u16string>{u"me", u"bo", u"cat"}
			&& list.Data == std::vector<std::intptr_t>{0, 0, 0} && list.Counts == "3"
			&& list.Redraws == std::vector<std::intptr_t>{1, 0});
		std::vector<W22wUsers::Cell> const name = list.Column(0);
		Check("game: colour swatches", name.size() == 3 && name[0].Kind == 4 && name[0].Color == 0x1919FF
			&& name[0].Text == u"Unranked" && name[1].Kind == 4 && name[1].Color == 0xE2742A && name[1].Text == u"Rank 9"
			&& name[2].Color == 0x0DE2DD && name[2].Text == u"Unranked");
		std::vector<W22wUsers::Cell> const clan = list.Column(11);
		Check("game: clan or rung", clan.size() == 3 && Is(clan[0], 1, u"", u"") && Is(clan[1], 1, u"(Rank 9)", u"")
			&& Is(clan[2], 1, u"CT", u"Cats"));
		std::vector<W22wUsers::Cell> const side = list.Column(12);
		Check("game: sides", side.size() == 3 && side[0].Kind == 2 && Picture(side[0].Image) == "usai.pcx"
			&& side[0].Text == u"Allied" && Picture(side[1].Image) == "arbi.pcx" && side[1].Text == u"Soviet"
			&& Picture(side[2].Image) == "frai.pcx" && side[2].Text == u"Allied");
		std::vector<W22wUsers::Cell> const mark = list.Column(13);
		Check("game: marks", mark.size() == 3 && mark[0].Kind == 2 && Picture(mark[0].Image) == "wolhost.pcx"
			&& mark[0].Text == u"Accepted" && mark[1].Kind == 2 && Picture(mark[1].Image) == "wolacpt.pcx"
			&& mark[2].Kind == 0 && mark[2].Text == u"");
		Check("game: the host's seat marked accepted", WOL::GameSeats[0].Accepted == 1);
		std::vector<W22wUsers::Cell> const ping = list.Column(14);
		Check("game: pings", ping.size() == 3 && ping[0].Kind == 0 && ping[0].Extra == 50 && ping[0].Text == u"Ping 50"
			&& ping[1].Kind == 3 && ping[1].Extra == 120 && ping[1].Text == u"Ping 120" && ping[2].Kind == 3
			&& ping[2].Extra == 0 && ping[2].Text == u"No ping");
		Check("game: the addresses asked", net.AverageAsks == std::vector<unsigned long>{1, 2, 3});
		Check("game: the mode's slot each row", mode.Asked == std::vector<void *>(3, &W22wUsers::Dialog));
	}
	session.MPGameMode = nullptr;
	HouseTypeClass::Array.Clear();
	std::memset(static_cast<void *>(WOL::GameSeats), 0, sizeof(WOL::GameSeats));
	std::memset(static_cast<void *>(&WOL::Channel), 0, sizeof(WOL::Channel));
	WOL::TLadder ladder;
	Ladders.Remove(Wstring("bo"), &ladder);
	WOL::Users.Clear();
	UI::DialogCount = 0;
}

} // namespace

int main()
{
	W20wStrings::Scope strings({{"TXT_UNRANKED", u"Unranked"}, {"TXT_RANK", u"Rank"}, {"TXT_OPER", u"Op"},
		{"TXT_VOICE", u"Voice"}, {"TXT_GDI", u"Allied"}, {"TXT_NOD", u"Soviet"}, {"TXT_ACCEPTED", u"Accepted"},
		{"MSG:PingInfo", u"Ping %d"}, {"TXT_UNKNOWN_PING", u"No ping"}, {"WOL:Locale02", u"Deutsch"}});
	InitialValues::g_b73e40 = "Me";
	Add_Pictures();
	Columns();
	WOL::ActiveLadders = &Ladders;

	TestPictures();
	TestDialogs();
	TestChatChannel();
	TestGameChannel();

	WOL::ActiveLadders = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w22w_lobbylist: all passed\n");
	return 0;
}
