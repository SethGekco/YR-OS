// Wave 21b (middle range): the lobby rows' updates from the other players.
// A player's accept mark (NetShare::Set_Accepted), a player's options
// (Apply_Player_Options), the rows shown for a new number of players
// (Change_Row_Count), the random map's settings hash (Settings_Hash_Text)
// and the host's rows' text applied (Apply_Rows_Text).
//
// Expected values by hand from the disassembly, the settings hash from a
// small Python model of its loop (hash = word + the hash rotated left by
// one bit, over the 80 words from MapSeedClass::Theater with the
// description zeroed). The dialogs' controls are stand-ins: GetDlgItem
// answers 0x10000 + the id (none for the player list 0x53E, so the
// player list's refresh stops once it has looked for the lobby: the
// lookups of the OwnerDraw dialog value (OwnerDraw::GetDialogID, 0x60D320,
// real since wave 22a) are counted through the hash function of
// OwnerDraw::Dialogs, which holds one stand-in entry), the side combos
// answer the item data set per id, the 0x4F1 messages and the
// ShowWindow calls are recorded.
// VERIFIES 0x5DBE20
// VERIFIES 0x5DBF50
// VERIFIES 0x5EBDD0
// VERIFIES 0x5E84D0
// VERIFIES 0x5E8EA0
#include "game/globals.h"
#include "mapseed/mapseedclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/gdlgsupp.h"
#include "ui/ownerdraw.h"
#include "ui/netshare.h"
#include "ui/ui.h"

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

// --- the dialogs' controls ---------------------------------------------------------

char lobbyWindow = 0;
char topWindow = 0;
void * const Lobby = &lobbyWindow;
void * const TopOne = &topWindow;

void * WindowOf(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
}

int IdOf(void * window)
{
	return static_cast<int>(reinterpret_cast<std::uintptr_t>(window)) - 0x10000;
}

std::map<int, std::intptr_t> SideData;      // CB_GETITEMDATA per combo id (-1 when not set)
std::vector<std::string> Observers;         // "row lParam" of each 0x4F1 to a name combo
std::map<int, int> Shown;                   // the last ShowWindow command per id
std::vector<void *> ItemDialogs;
int ValueAsks = 0;                          // lookups of OwnerDraw::Dialogs (0x60D320)
unsigned (*RealHash)(void * const &) = nullptr;
unsigned CountingHash(void * const & window)
{
	++ValueAsks;
	return RealHash(window);
}

void Install()
{
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		ItemDialogs.push_back(dialog);
		return id == 0x53E ? nullptr : WindowOf(id);
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t, std::intptr_t lParam)
		-> std::intptr_t {
		int const id = IdOf(window);
		if (message == 0x147) { // CB_GETCURSEL
			return 0;
		}
		if (message == 0x150) { // CB_GETITEMDATA
			return SideData.count(id) != 0 ? SideData[id] : -1;
		}
		if (message == 0x4F1 && id >= 0x411 && id <= 0x418) { // the name combos (GDlgSupp's fills send it too)
			Observers.push_back(std::to_string(id - 0x411) + " " + std::to_string(lParam));
		}
		return 0;
	};
	Platform::ShowWindowHandler = [](void * window, int command) {
		Shown[IdOf(window)] = command;
		return 1;
	};
	Platform::InvalidateRectHandler = [](void *, void const *, int) { return 1; };
	Platform::EnableWindowHandler = [](void *, int) { return 1; };
}

// The lobby (`value`) at the bottom, another dialog on top.
void Stack(int value)
{
	UI::DialogStack[0] = UI::DialogStackEntry{Lobby, value};
	UI::DialogStack[1] = UI::DialogStackEntry{TopOne, 0x99};
	UI::DialogCount = 2;
	UI::TopDialog = TopOne;
	UI::TopDialogValue = 0x99;
}

void No_Dialog()
{
	UI::DialogCount = 0;
	UI::TopDialog = nullptr;
	UI::TopDialogValue = 0;
}

// --- the game mode ----------------------------------------------------------------

struct Mode : MPGameModeClass
{
	bool Computers = true;
	bool vt_entry_40() override { return Computers; }
	int FirstValidMapIndex() override { return 0; }
	void PopulateTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void DrawTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void PopulateTeamDropdownForPlayer(void *, int) override {}
	int RandomHumanCountryIndex() override { return 0; }
	bool StartingPositionsToHouseBaseCells(char) override { return false; }
	bool StartingPositionsToHouseBaseCells2(bool) override { return false; }
	bool AllyTeams() override { return false; }
	void CreateMPTeams(DynamicVectorClass<MPTeam *> *) override {}
	bool SpawnBaseUnits(HouseClass *, unsigned) override { return false; }
	bool GenerateStartingUnits(HouseClass *, int &) override { return false; }
};

// --- the nodes ------------------------------------------------------------------

NodeNameType me{};
NodeNameType ann{};
NodeNameType bob{};
NodeNameType openSlot{};
NodeNameType closedSlot{};
NodeNameType easySlot{};
NodeNameType normalSlot{};
NodeNameType hardSlot{};
NodeNameType waitingSlot{};
NodeNameType observerSlot{};

void Name(NodeNameType & node, char16_t const * name)
{
	int i = 0;
	for (; name[i] != 0; ++i) {
		node.Name[i] = name[i];
	}
	node.Name[i] = 0;
}

void Set_Player(NodeNameType & node, char16_t const * name, int country, int color, int start, int team)
{
	node = NodeNameType{};
	Name(node, name);
	node.Country = country;
	node.InitialCountry = -1;
	node.Color = color;
	node.InitialColor = -1;
	node.StartPoint = start;
	node.InitialStartPoint = -1;
	node.Team = team;
	node.InitialTeam = -1;
}

void Standard()
{
	NetShare::OpenSlot = &openSlot;
	NetShare::ClosedSlot = &closedSlot;
	NetShare::EasyAISlot = &easySlot;
	NetShare::NormalAISlot = &normalSlot;
	NetShare::HardAISlot = &hardSlot;
	NetShare::WaitingSlot = &waitingSlot;
	NodeNameType::OpenObserverSlot = &observerSlot;
	Name(openSlot, u"o");
	Name(closedSlot, u"c");
	Name(easySlot, u"e");
	Name(normalSlot, u"n");
	Name(hardSlot, u"h");
	Name(waitingSlot, u"w");
	Name(observerSlot, u"b");
	Set_Player(me, u"Me", 1, 1, 2, 0);
	Set_Player(ann, u"Ann", 2, 3, 4, 1);
	Set_Player(bob, u"Bob", 3, 4, 5, 2);
	NodeNameType::Array.Clear();
	NodeNameType::Array.AddItem(&me);
	NodeNameType::Array.AddItem(&ann);
	NodeNameType::Array.AddItem(&bob);
	SessionClass & session = SessionClass::Instance;
	NodeNameType * const rows[8] = {&ann, &me, &openSlot, &bob, &closedSlot, &openSlot, &openSlot, &observerSlot};
	for (int row = 0; row < 8; ++row) {
		session.PlayerRowNodes[row] = rows[row];
	}
	session.GameMode = 0;
	session.MPGameMode = nullptr;
	session.PlayerColor = 1;
	std::strcpy(session.Handle, "Me");
	std::memcpy(Game::NetworkText, u"Host", sizeof u"Host");
	NetShare::ObserverRow = -1;
	WOL::GameTournament = 0;
	WOL::GameFlags = 0;
	SideData.clear();
	Observers.clear();
	Shown.clear();
	ItemDialogs.clear();
	ValueAsks = 0;
	Stack(0xBC);
}

// --- the cases --------------------------------------------------------------------

void TestAccepted()
{
	Standard();
	NetShare::Set_Accepted("Ann", 1);
	Check("accepted: Ann marked", ann.unknown_int_77 == 1 && me.unknown_int_77 == 0 && bob.unknown_int_77 == 0);
	Check("accepted: the player list refreshed (the lobby looked for)", ValueAsks == 1);
	NetShare::Set_Accepted("aNN", 0);
	Check("accepted: without regard to case", ann.unknown_int_77 == 0);
	NetShare::Set_Accepted("Zed", 1);
	Check("accepted: nobody, the list still refreshed", ann.unknown_int_77 == 0 && ValueAsks == 3);

	// The game's own name (Game::NetworkText) is always accepted.
	Set_Player(bob, u"Host", 3, 4, 5, 2);
	NetShare::Set_Accepted("Host", 0);
	Check("accepted: the host, always 1", bob.unknown_int_77 == 1);

	// A null name is the handle; with 0 this computer's row on the dialog
	// pushed with 0xBD is enabled first.
	me.unknown_int_77 = 1;
	Stack(0xBD);
	ItemDialogs.clear();
	NetShare::Set_Accepted(nullptr, 0);
	Check("accepted: the handle, cleared", me.unknown_int_77 == 0);
	Check("accepted: own row enabled on 0xBD", !ItemDialogs.empty() && ItemDialogs[0] == Lobby);
	ItemDialogs.clear();
	NetShare::Set_Accepted(nullptr, 1);
	Check("accepted: the handle, set, no enabling", me.unknown_int_77 == 1 && !ItemDialogs.empty()
		&& ItemDialogs[0] == TopOne);
	No_Dialog();
}

void TestOptions()
{
	Standard();
	SessionClass & session = SessionClass::Instance;
	Check("options: nobody of that name", !NetShare::Apply_Player_Options("Zed", 0, 0, 0, 0) && ValueAsks == 0);

	// Ann (row 0): the start and team change (true), the colour too (not
	// counted); not this computer's row.
	SideData[GDlgSupp::ControlAId(0)] = 2;
	bool changed = NetShare::Apply_Player_Options("ANN", 2, 6, 7, 3);
	Check("options: Ann changed", changed && ann.Country == 2 && ann.StartPoint == 7 && ann.Team == 3
		&& ann.Color == 6 && session.PlayerColor == 1 && ValueAsks == 1 && Observers.empty());
	changed = NetShare::Apply_Player_Options("Ann", 2, 5, 7, 3);
	Check("options: only the colour, false", !changed && ann.Color == 5);

	// This computer's row: PlayerColor follows.
	changed = NetShare::Apply_Player_Options("Me", 1, 7, 2, 0);
	Check("options: own row", !changed && me.Color == 7 && session.PlayerColor == 7);

	// Ann becomes an observer: her row's combos turn into an observer's.
	changed = NetShare::Apply_Player_Options("Ann", -3, 5, 7, 3);
	Check("options: observer", changed && ann.Country == -3
		&& Observers == std::vector<std::string>{"0 1"});
	// Already showing an observer: nothing done to the combos.
	Observers.clear();
	SideData[GDlgSupp::ControlAId(0)] = -3;
	NetShare::Apply_Player_Options("Ann", -3, 5, 7, 3);
	Check("options: still an observer", Observers.empty());
	// Back to a player.
	changed = NetShare::Apply_Player_Options("Ann", 4, 5, 7, 3);
	Check("options: a player again", changed && ann.Country == 4 && Observers == std::vector<std::string>{"0 0"});

	// The combos are the 0xBC dialog's, else the 0xBD one's.
	Stack(0xBD);
	ItemDialogs.clear();
	SideData[GDlgSupp::ControlAId(0)] = 2;
	NetShare::Apply_Player_Options("Ann", -3, 5, 7, 3);
	Check("options: the 0xBD dialog", !ItemDialogs.empty() && ItemDialogs[0] == Lobby);

	// An empty row: the executable widens its node's name through null (a
	// fault); with the fix it is passed over.
	if constexpr (Fixes::Enabled) {
		session.PlayerRowNodes[0] = nullptr;
		Check("options: past an empty row (fix)", NetShare::Apply_Player_Options("Me", 1, 7, 2, 0) == false
			&& session.PlayerColor == 7);
	}
	No_Dialog();
}

// Which rows' name combos the last ShowWindow showed (1) or hid (0); -1
// for none.
std::string Rows_Shown()
{
	std::string out;
	for (int row = 0; row < 8; ++row) {
		int const id = 0x411 + row;
		out += Shown.count(id) == 0 ? '-' : (Shown[id] != 0 ? '1' : '0');
	}
	return out;
}

void TestRowCount()
{
	Standard();
	SessionClass & session = SessionClass::Instance;
	NetShare::Change_Row_Count(Lobby, 2, 4, nullptr);
	Check("row count: two more", Rows_Shown() == "--11----");
	Shown.clear();
	NetShare::Change_Row_Count(Lobby, 5, 3, nullptr);
	Check("row count: fewer, hidden from the new count", Rows_Shown() == "---00000");
	Shown.clear();
	NetShare::Change_Row_Count(Lobby, 4, 4, nullptr);
	Check("row count: the same, nothing", Rows_Shown() == "--------");

	// In an internet game a mode without computers' rows (slot 16) cuts the
	// new count at 6.
	session.GameMode = 4;
	Mode mode;
	mode.Computers = false;
	Shown.clear();
	NetShare::Change_Row_Count(Lobby, 4, 8, &mode);
	Check("row count: the new mode cuts at 6", Rows_Shown() == "----11--");
	Mode allowing;
	Shown.clear();
	NetShare::Change_Row_Count(Lobby, 4, 8, &allowing);
	Check("row count: a mode that allows all", Rows_Shown() == "----1111");
	// The session's mode cuts the old count (outside a tournament).
	session.MPGameMode = &mode;
	Shown.clear();
	NetShare::Change_Row_Count(Lobby, 8, 7, nullptr);
	Check("row count: the old count cut at 6", Rows_Shown() == "------1-");
	// A tournament cuts the new count whatever the mode (2 rows when the
	// teams are not locked) and leaves the old one.
	WOL::GameTournament = 1;
	Shown.clear();
	NetShare::Change_Row_Count(Lobby, 8, 7, nullptr);
	Check("row count: a tournament", Rows_Shown() == "--000000");
	session.MPGameMode = nullptr;
	WOL::GameTournament = 0;
	session.GameMode = 0;

	// The observer row is shown again either way; HideRowsFrom passes over it.
	NetShare::ObserverRow = 6;
	Shown.clear();
	NetShare::Change_Row_Count(Lobby, 8, 3, nullptr);
	Check("row count: the observer row shown", Rows_Shown() == "---00010");
	NetShare::ObserverRow = -1;
}

void TestHash()
{
	MapSeedClass & seed = MapSeedClass::Instance;
	int * const settings = &seed.Theater;
	for (int i = 0; i < 15; ++i) {
		settings[i] = i + 1;
	}
	seed.Seed = 0x12345678;
	for (int i = 0; i < 0x80; ++i) {
		seed.DescriptionBuffer[i] = static_cast<WideChar>(0x41 + (i % 26));
	}
	char * const text = NetShare::Settings_Hash_Text();
	Check("hash: 1 .. 15 and the seed", std::strcmp(text, "12365656") == 0);
	bool kept = true;
	for (int i = 0; i < 0x80; ++i) {
		kept = kept && seed.DescriptionBuffer[i] == static_cast<WideChar>(0x41 + (i % 26));
	}
	Check("hash: the description put back", kept);
	::operator delete(text);
	for (int i = 0; i < 16; ++i) {
		settings[i] = -1;
	}
	char * const ones = NetShare::Settings_Hash_Text();
	Check("hash: all ones", std::strcmp(ones, "FFFF8000") == 0);
	::operator delete(ones);
	for (int i = 0; i < 16; ++i) {
		settings[i] = 0;
	}
	for (WideChar & c : seed.DescriptionBuffer) {
		c = 0;
	}
}

std::string Rows()
{
	std::string out;
	SessionClass const & session = SessionClass::Instance;
	for (NodeNameType const * node : session.PlayerRowNodes) {
		if (node == nullptr) {
			out += "-";
		} else {
			for (WideChar const * c = node->Name; *c != 0; ++c) {
				out += static_cast<char>(*c);
			}
		}
		out += ",";
	}
	return out;
}

void TestRowsText()
{
	Standard();
	SessionClass & session = SessionClass::Instance;
	std::string const before = Rows();
	NetShare::Apply_Rows_Text(u"");
	Check("rows text: empty, nothing", Rows() == before);

	// Rows: Ann, open, Bob, closed, the open observer, an unknown name
	// (waiting), easy (empty items passed over); the eighth row reset
	// (open). Row 7 was the open observer row.
	SideData[GDlgSupp::ControlAId(7)] = -3;
	NetShare::Apply_Rows_Text(u"Ann,@Open@,Bob,,@Closed@,@OpenObserver@,Zed,@EasyAI@");
	Check("rows text: applied", Rows() == "Ann,o,Bob,c,b,w,e,o,");
	// Row 7 gets no item: only the reset touches it.
	Check("rows text: the observer row moved", Observers == std::vector<std::string>{"4 1"});

	// A player whose SpectatorFlag is -1 is an observer's row too; the
	// lobby dialog is looked up as 0xC2, 0xC9, 0xBC, 0xBD.
	Observers.clear();
	bob.SpectatorFlag = 0xFFFFFFFFu;
	NetShare::Apply_Rows_Text(u"Me,Bob");
	Check("rows text: an observing player", Rows() == "Me,Bob,o,o,o,o,o,o," && Observers == std::vector<std::string>{"1 1"});
	// Again with Bob on row 1: he was an observer there, so nothing.
	Observers.clear();
	NetShare::Apply_Rows_Text(u"Me,Bob");
	Check("rows text: still observing", Observers.empty());
	// Ann takes row 1: it was an observer's; its side combo shows -3.
	SideData[GDlgSupp::ControlAId(1)] = -3;
	NetShare::Apply_Rows_Text(u"Me,Ann");
	Check("rows text: an observer's row back to a player", Rows() == "Me,Ann,o,o,o,o,o,o,"
		&& Observers == std::vector<std::string>{"1 0"});
	// ... unless the combo no longer shows an observer (only Bob's turn
	// into an observer is seen).
	Observers.clear();
	NetShare::Apply_Rows_Text(u"Me,Bob");
	SideData[GDlgSupp::ControlAId(1)] = 2;
	NetShare::Apply_Rows_Text(u"Me,Ann");
	Check("rows text: the combo not an observer's", Observers == std::vector<std::string>{"1 1"});
	bob.SpectatorFlag = 0;

	// In an internet game six rows are open after the reset; eight items
	// fill the eight rows.
	session.GameMode = 4;
	NetShare::Apply_Rows_Text(u"Me");
	Check("rows text: internet game", Rows() == "Me,o,o,o,o,o,c,c,");
	NetShare::Apply_Rows_Text(u"Me,Ann,Bob,Me,Ann,Bob,Me,Ann");
	Check("rows text: eight items", Rows() == "Me,Ann,Bob,Me,Ann,Bob,Me,Ann,");
	// Items past the eighth: the executable writes past the rows (the
	// session's words after them); with the fix they are not read.
	if constexpr (Fixes::Enabled) {
		NetShare::Apply_Rows_Text(u"Ann,Me,Bob,Me,Ann,Bob,Me,Ann,Bob,Me");
		Check("rows text: items past the eighth not read (fix)", Rows() == "Ann,Me,Bob,Me,Ann,Bob,Me,Ann,");
	}
	session.GameMode = 0;
	No_Dialog();
}

} // namespace

int main()
{
	Install();
	// One entry that is none of the dialogs (no DialogID: no lobby), so
	// that a lookup hashes; the hash counts.
	static char standIn = 0;
	OwnerDraw::Dialogs.Insert(&standIn, OwnerDrawDialogElement{});
	RealHash = OwnerDraw::Dialogs.HashFunction;
	OwnerDraw::Dialogs.HashFunction = &CountingHash;

	TestAccepted();
	TestOptions();
	TestRowCount();
	TestHash();
	TestRowsText();

	NodeNameType::Array.Clear();
	Game::NetworkText[0] = 0;
	OwnerDraw::Dialogs.HashFunction = RealHash;
	OwnerDrawDialogElement gone;
	OwnerDraw::Dialogs.Remove(&standIn, &gone);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
