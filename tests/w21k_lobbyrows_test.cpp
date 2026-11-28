// Wave 21a (lobby pass): the lobby's player rows. The name combos filled
// (NetShare::FillRowCombos, 0x5EB060), a placeholder's code
// (PlaceholderCode, 0x5EDEF0), the rows' text (BuildRowsText, 0x5E8DC0),
// the colours selected own row first (SelectRowColors, 0x5EAEE0) and the
// lobby's refresh, full and by changes (RefreshRows, 0x5EA3E0).
//
// Expected values by hand from the disassembly. The dialog's controls are
// stand-ins: GetDlgItem answers 0x10000 + the id, and a combo is a list
// of items (message 0x4C2 adds one and answers its index, CB_SETITEMDATA
// sets its data, CB_RESETCONTENT empties it, CB_GETCOUNT and
// CB_GETITEMDATA read it, 0x4C0 records the text selected). The refresh
// is followed through an event list: the game mode's slot 30, the first
// row combo emptied ("rows"), each CB_GETCOUNT (GDlgSupp's selects send
// one per combo: SelectSide column A, SelectColor B, SelectStart C,
// SelectTeam D); in an internet game the rows' pings shown again
// (WOL::Show_Row_Pings, 0x7A0E50) are seen in WOL::RowPings: -1 for each
// row without a player, the players' kept (no lobby dialog: no picture);
// slot 30 notes row 1's ping when it is called, for the order. The labels
// the combos show come from a small string table installed here.
// VERIFIES 0x5EB060
// VERIFIES 0x5EDEF0
// VERIFIES 0x5E8DC0
// VERIFIES 0x5EAEE0
// VERIFIES 0x5EA3E0
#include "game/globals.h"
#include "graphics/surface.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "runtime/wstring.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/stringtable.h"
#include "ui/gdlgsupp.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/pcx.h"
#include "wol/channelusers.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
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

using V = std::vector<std::string>;
V Events;

void Show(char const * what, V const & got)
{
	std::printf("  %s:", what);
	for (std::string const & line : got) {
		std::printf(" [%s]", line.c_str());
	}
	std::printf("\n");
}

void Check_Events(char const * what, V const & expected)
{
	if (Events != expected) {
		Check(what, false);
		Show("got", Events);
		Show("expected", expected);
	}
}

std::string Narrow(WideChar const * text)
{
	if (text == nullptr) {
		return "(null)";
	}
	std::string out;
	for (; *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

// --- the string table ---------------------------------------------------------

void Load_Strings()
{
	// Sorted as _stricmp sorts them (the table is searched with bsearch).
	static char const * const labels[7] = {"GUI:AIEasy", "GUI:AIHard", "GUI:AINormal", "GUI:Closed", "GUI:Open",
		"GUI:OpenObserver", "GUI:Waiting"};
	static char16_t const * const texts[7] = {u"easy", u"hard", u"normal", u"closed", u"open", u"observer",
		u"waiting"};
	StringTable::Labels = new CSFLabel[7]{};
	StringTable::Values = new WideChar *[7];
	StringTable::ExtraValues = new char *[7];
	for (int i = 0; i < 7; ++i) {
		std::strcpy(StringTable::Labels[i].Name, labels[i]);
		StringTable::Labels[i].NumValues = 1;
		StringTable::Labels[i].FirstValueIndex = i;
		std::size_t length = 0;
		while (texts[i][length] != 0) {
			++length;
		}
		StringTable::Values[i] = new WideChar[length + 1];
		for (std::size_t c = 0; c <= length; ++c) {
			StringTable::Values[i][c] = texts[i][c];
		}
		StringTable::ExtraValues[i] = nullptr;
	}
	StringTable::LabelCount = 7;
	StringTable::ValueCount = 7;
	StringTable::IsLoaded = true;
}

// --- the dialog's controls ----------------------------------------------------

char dialogWindow = 0;
void * const Dialog = &dialogWindow;

void * WindowOf(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
}

int IdOf(void * window)
{
	return static_cast<int>(reinterpret_cast<std::uintptr_t>(window)) - 0x10000;
}

struct Item
{
	std::string Text;
	std::intptr_t Data;
	bool operator==(Item const & other) const { return Text == other.Text && Data == other.Data; }
};
std::map<int, std::vector<Item>> Combos;
std::map<int, std::string> Selected; // message 0x4C0
std::map<int, std::intptr_t> CurSel; // CB_SETCURSEL; -1 when not set
std::map<int, bool> Visible;         // a combo not listed is visible

void Install()
{
	Platform::DialogItemHandler = [](void *, int id) { return WindowOf(id); };
	Platform::ShowWindowHandler = [](void * window, int command) {
		int const id = IdOf(window);
		bool const was = Visible.count(id) == 0 || Visible[id];
		Visible[id] = command != 0;
		return was ? 1 : 0;
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
		-> std::intptr_t {
		int const id = IdOf(window);
		std::vector<Item> & items = Combos[id];
		switch (message) {
		case 0x14B: // CB_RESETCONTENT
			items.clear();
			CurSel[id] = -1;
			if (id == 0x411) {
				Events.push_back("rows");
			}
			return 0;
		case 0x4C2:
			items.push_back(Item{Narrow(reinterpret_cast<WideChar const *>(lParam)), 0});
			return static_cast<std::intptr_t>(items.size()) - 1;
		case 0x151: // CB_SETITEMDATA
			if (wParam < items.size()) {
				items[wParam].Data = lParam;
			}
			return 0;
		case 0x146: // CB_GETCOUNT
			Events.push_back("count " + std::to_string(id));
			return static_cast<std::intptr_t>(items.size());
		case 0x150: // CB_GETITEMDATA
			return wParam < items.size() ? items[wParam].Data : -1;
		case 0x14E: // CB_SETCURSEL
			CurSel[id] = static_cast<std::intptr_t>(wParam);
			return 0;
		case 0x147: // CB_GETCURSEL
			return CurSel.count(id) != 0 ? CurSel[id] : -1;
		case 0x4C0:
			Selected[id] = Narrow(reinterpret_cast<WideChar const *>(lParam));
			return 0;
		default:
			return 0;
		}
	};
	Platform::InvalidateRectHandler = [](void *, void const *, int) { return 1; };
}

// --- the game mode ----------------------------------------------------------

struct Mode : MPGameModeClass
{
	bool Computers = true;
	int Most = -1;
	int Slot47 = 0;
	void * Slot30 = nullptr;
	int PingAtSlot30 = 0;

	bool vt_entry_40() override { return Computers; }
	int vt_entry_98() override { return Most; }
	bool vt_entry_BC() override
	{
		++Slot47;
		return true;
	}
	void vt_entry_78(void * value) override
	{
		Events.push_back("slot30");
		PingAtSlot30 = WOL::RowPings[1];
		Slot30 = value;
	}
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

// --- the rows -----------------------------------------------------------------

NodeNameType host{};
NodeNameType guest{};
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

std::intptr_t Data(NodeNameType const * node)
{
	return reinterpret_cast<std::intptr_t>(node);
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

// Rows: 0 the guest, 1 an easy computer, 2 the host (this computer's
// player, NodeNameType::Array's first), 3 empty, 4 open, 5 closed, 6
// waiting, 7 the open observer row. The host's handle and the network
// name are "Host".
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
	Set_Player(guest, u"Guest", 0, 3, 4, 1);
	guest.unknown_int_77 = 1;
	Set_Player(host, u"Host", 1, 1, 2, 0);

	// Row 3 waiting (an empty row's null node is read through by the
	// host's fill, the colours and the refresh in the executable; the
	// guest's fill reads none, and the fix's empty row is checked apart).
	NodeNameType * const rows[8] = {&guest, &easySlot, &host, &waitingSlot, &openSlot, &closedSlot, &waitingSlot,
		&observerSlot};
	SessionClass & session = SessionClass::Instance;
	for (int row = 0; row < 8; ++row) {
		session.PlayerRowNodes[row] = rows[row];
		session.Config.AISlots.Countries[row] = -2;
		session.Config.AISlots.Colors[row] = -2;
		session.Config.AISlots.Starts[row] = -2;
		session.Config.AISlots.Allies[row] = -2;
	}
	session.Config.AISlots.Countries[1] = 2;
	session.Config.AISlots.Colors[1] = 5;
	session.Config.AISlots.Starts[1] = 6;
	session.Config.AISlots.Allies[1] = 2;
	session.GameMode = 0;
	session.MPGameMode = nullptr;
	session.Config.ScenarioIndex = -1;
	std::strcpy(session.Handle, "Host");
	std::memcpy(Game::NetworkText, u"Host", sizeof u"Host");
	NetShare::ObserverRow = -1;
	NodeNameType::Array.Clear();
	NodeNameType::Array.AddItem(&host);
	WOL::GameTournament = 0;
	WOL::GameFlags = 0;
	Combos.clear();
	Selected.clear();
	Visible.clear();
	CurSel.clear();
	Events.clear();
	// The side combos (column A) hold every side, so that a side selected
	// there is the one its row's flag shows (GDlgSupp::UpdateSideIcon).
	for (int row = 0; row < 8; ++row) {
		std::vector<Item> & items = Combos[GDlgSupp::ControlAId(row)];
		for (int side = -3; side <= 9; ++side) {
			if (side != -1) {
				items.push_back(Item{"side", side});
			}
		}
	}
	for (GDlgSupp::Choice & choice : GDlgSupp::ColorChoices) {
		choice.Owner = -1;
	}
	for (GDlgSupp::Choice & choice : GDlgSupp::StartChoices) {
		choice.Owner = -1;
	}
	for (GDlgSupp::Choice & choice : GDlgSupp::TeamChoices) {
		choice.Owner = -1;
	}
}

void Guest_View()
{
	std::strcpy(SessionClass::Instance.Handle, "Guest");
}

std::vector<Item> Row(int row)
{
	return Combos[0x411 + row];
}

// The host's choices after a row's own item: open (when offered), the
// open observer (on the observer row), closed, the three computers (when
// offered).
std::vector<Item> Choices(bool open, bool observer, bool computers)
{
	std::vector<Item> items;
	if (open) {
		items.push_back(Item{"open", Data(&openSlot)});
	}
	if (observer) {
		items.push_back(Item{"observer", Data(&observerSlot)});
	}
	items.push_back(Item{"closed", Data(&closedSlot)});
	if (computers) {
		items.push_back(Item{"easy", Data(&easySlot)});
		items.push_back(Item{"normal", Data(&normalSlot)});
		items.push_back(Item{"hard", Data(&hardSlot)});
	}
	return items;
}

std::vector<Item> Join(std::vector<Item> first, std::vector<Item> const & rest)
{
	first.insert(first.end(), rest.begin(), rest.end());
	return first;
}

void Check_Row(char const * what, int row, std::vector<Item> const & expected)
{
	std::vector<Item> const got = Row(row);
	if (got != expected) {
		Check(what, false);
		std::printf("  row %d got:", row);
		for (Item const & item : got) {
			std::printf(" [%s %s]", item.Text.c_str(), item.Data == 0 ? "0" : "node");
		}
		std::printf("\n  expected %zu items\n", expected.size());
	}
}

// --- 0x5EB060 ---------------------------------------------------------------------

void TestFill()
{
	// A guest's lobby: each row its own text, the node its data.
	Standard();
	Guest_View();
	SessionClass::Instance.PlayerRowNodes[3] = nullptr; // an empty row: no node read in the guest's lobby
	Visible[0x414] = false; // row 3 hidden before: stays hidden
	NetShare::FillRowCombos(Dialog);
	Check_Row("fill, guest: row 0", 0, {Item{"Guest", Data(&guest)}});
	Check_Row("fill, guest: row 1", 1, {Item{"easy", Data(&easySlot)}});
	Check_Row("fill, guest: row 2", 2, {Item{"Host", Data(&host)}});
	Check_Row("fill, guest: row 3 (empty)", 3, {Item{"(null)", 0}});
	Check_Row("fill, guest: row 4", 4, {Item{"open", Data(&openSlot)}});
	Check_Row("fill, guest: row 5", 5, {Item{"closed", Data(&closedSlot)}});
	Check_Row("fill, guest: row 6", 6, {Item{"waiting", Data(&waitingSlot)}});
	Check_Row("fill, guest: row 7", 7, {Item{"observer", Data(&observerSlot)}});
	Check("fill, guest: the texts selected", Selected[0x411] == "Guest" && Selected[0x412] == "easy"
		&& Selected[0x413] == "Host" && Selected[0x414] == "" && Selected[0x418] == "observer");
	Check("fill, guest: shown again unless hidden before", Visible[0x411] && Visible[0x418] && !Visible[0x414]);

	// The host's lobby: its own row only itself; the others their choices.
	Standard();
	NetShare::FillRowCombos(Dialog);
	std::vector<Item> const all = Choices(true, false, true);
	Check_Row("fill, host: the guest's row", 0, Join({Item{"Guest", Data(&guest)}}, all));
	Check_Row("fill, host: a computer's row", 1, all);
	Check_Row("fill, host: its own row", 2, {Item{"Host", Data(&host)}});
	for (int row = 3; row < 8; ++row) {
		Check_Row("fill, host: the other rows", row, all);
	}
	Check("fill, host: the texts selected", Selected[0x412] == "easy" && Selected[0x415] == "open");
	// An empty row (null node): the executable compares its null text
	// with the handle.
	if constexpr (Fixes::Enabled) {
		Standard();
		SessionClass::Instance.PlayerRowNodes[3] = nullptr;
		NetShare::FillRowCombos(Dialog);
		Check_Row("fill, host: an empty row offers the choices (fix)", 3, all);
	}

	// No computers (the mode's slot 16 says no): a computer's row reads
	// open (line 0x154F), and none is offered.
	Standard();
	Mode mode;
	mode.Computers = false;
	SessionClass::Instance.MPGameMode = &mode;
	NetShare::FillRowCombos(Dialog);
	Check_Row("fill, no computers: the computer's row", 1, Choices(true, false, false));
	Check("fill, no computers: its text", Selected[0x412] == "open");
	Check_Row("fill, no computers: the guest's row", 0, Join({Item{"Guest", Data(&guest)}}, Choices(true, false, false)));
	Check("fill, no observer row: slot 47 not asked", mode.Slot47 == 0);
	Standard();
	mode.Computers = false;
	SessionClass::Instance.MPGameMode = &mode;
	Guest_View();
	NetShare::FillRowCombos(Dialog);
	Check_Row("fill, no computers, guest: the computer's row reads open", 1, {Item{"open", Data(&easySlot)}});

	// The observer row (7) past the map's players: a map index outside the
	// session's list takes 0 players. No open item, no computers.
	Standard();
	mode.Computers = true;
	mode.Slot47 = 0;
	SessionClass::Instance.MPGameMode = &mode;
	SessionClass::Instance.Config.ScenarioIndex = 5;
	NetShare::ObserverRow = 7;
	NetShare::FillRowCombos(Dialog);
	Check_Row("fill, observer row past the players", 7, Choices(false, true, false));
	Check_Row("fill, observer row: the others as before", 6, Choices(true, false, true));
	Check("fill, observer row: slot 47 asked once", mode.Slot47 == 1);
	// A computer in that row keeps everything.
	SessionClass::Instance.PlayerRowNodes[7] = &easySlot;
	NetShare::FillRowCombos(Dialog);
	Check_Row("fill, observer row holding a computer", 7, Choices(true, true, true));
	// Within the map's players (no map: 8).
	SessionClass::Instance.PlayerRowNodes[7] = &observerSlot;
	SessionClass::Instance.Config.ScenarioIndex = -1;
	NetShare::FillRowCombos(Dialog);
	Check_Row("fill, observer row within the players", 7, Choices(true, true, true));
	Check("fill, observer row: slot 47 each time", mode.Slot47 == 3);

	// An internet game: six open rows, one more with the observer row 0
	// (computers offered).
	Standard();
	SessionClass::Instance.GameMode = 4;
	NetShare::ObserverRow = 0;
	NetShare::FillRowCombos(Dialog);
	Check_Row("fill, internet: row 6 open", 6, Choices(true, false, true));
	Check_Row("fill, internet: row 7 not", 7, Choices(false, false, true));
	Check_Row("fill, internet: the observer row 0", 0, Join({Item{"Guest", Data(&guest)}}, Choices(true, true, true)));
	// Without the observer row's extra one.
	Standard();
	SessionClass::Instance.GameMode = 4;
	NetShare::FillRowCombos(Dialog);
	Check_Row("fill, internet: row 5 open", 5, Choices(true, false, true));
	Check_Row("fill, internet: row 6 not", 6, Choices(false, false, true));
	// A tournament: two open rows, three with the observer row 0 (no
	// computers: the count below its most), no computers.
	Standard();
	SessionClass::Instance.GameMode = 4;
	WOL::GameTournament = 1;
	NetShare::ObserverRow = 0;
	NetShare::FillRowCombos(Dialog);
	Check_Row("fill, tournament: the observer row 0", 0, Join({Item{"Guest", Data(&guest)}}, Choices(true, true, false)));
	Check_Row("fill, tournament: the computer's row", 1, Choices(true, false, false));
	Check_Row("fill, tournament: row 3 closed only", 3, Choices(false, false, false));
	Check("fill, tournament: the computer's row reads open", Selected[0x412] == "open");
	// Without the observer row: two.
	Standard();
	SessionClass::Instance.GameMode = 4;
	WOL::GameTournament = 1;
	NetShare::FillRowCombos(Dialog);
	Check_Row("fill, tournament: row 1 open", 1, Choices(true, false, false));
	Check_Row("fill, tournament: row 3 not", 3, Choices(false, false, false));
	Standard();
	SessionClass::Instance.MPGameMode = nullptr;
}

// --- 0x5EDEF0, 0x5E8DC0 -------------------------------------------------------------

void TestTexts()
{
	Standard();
	struct Case
	{
		NodeNameType const * Node;
		char const * Code;
	};
	for (Case const & one : {Case{&openSlot, "@Open@"}, Case{&closedSlot, "@Closed@"}, Case{&waitingSlot, "@Waiting@"},
			 Case{&easySlot, "@EasyAI@"}, Case{&normalSlot, "@MediumAI@"}, Case{&hardSlot, "@HardAI@"},
			 Case{&observerSlot, "@OpenObserver@"}, Case{&host, "@Waiting@"}, Case{nullptr, "@Waiting@"}}) {
		Wstring const code = NetShare::PlaceholderCode(one.Node);
		std::string const what = std::string("placeholder code: ") + one.Code;
		Check(what.c_str(), std::strcmp(code.PeekBuffer(), one.Code) == 0);
	}

	WideChar text[0xD8];
	text[0] = u'x';
	text[1] = 0;
	NetShare::BuildRowsText(text);
	Check("rows text", Narrow(text) == "Guest,@EasyAI@,Host,@Waiting@,@Open@,@Closed@,@Waiting@,@OpenObserver@,");
}

// --- 0x5EAEE0 ----------------------------------------------------------------------

void Fill_Color_Combos()
{
	for (int row = 0; row < 8; ++row) {
		std::vector<Item> & items = Combos[GDlgSupp::ControlBId(row)];
		items.clear();
		items.push_back(Item{"random", -2});
		for (int color = 0; color < 9; ++color) {
			items.push_back(Item{"swatch", color});
		}
	}
}

V Counts(int (*control)(int), std::vector<int> const & rows)
{
	V out;
	for (int row : rows) {
		out.push_back("count " + std::to_string(control(row)));
	}
	return out;
}

V Join(std::initializer_list<V> parts)
{
	V out;
	for (V const & part : parts) {
		out.insert(out.end(), part.begin(), part.end());
	}
	return out;
}

std::vector<int> const Rows{0, 1, 2, 3, 4, 5, 6, 7};
std::vector<int> const HostFirst{2, 0, 1, 3, 4, 5, 6, 7};

void TestSelectColors()
{
	// The host's row (2) first, then the others in order. Its colour 1 is
	// taken from the full combo before the colour combos are filled again.
	Standard();
	Fill_Color_Combos();
	NetShare::SelectRowColors(Dialog);
	Check_Events("select colours: own row first", Counts(&GDlgSupp::ControlBId, HostFirst));
	Check("select colours: the host's, the guest's and the computer's", GDlgSupp::ColorChoices[1].Owner == 2
		&& GDlgSupp::ColorChoices[3].Owner == 0 && GDlgSupp::ColorChoices[5].Owner == 1);
	Check("select colours: no other taken", GDlgSupp::ColorChoices[0].Owner == -1
		&& GDlgSupp::ColorChoices[2].Owner == -1 && GDlgSupp::ColorChoices[4].Owner == -1);
	// No player list: in order.
	Standard();
	NodeNameType::Array.Clear();
	NetShare::SelectRowColors(Dialog);
	Check_Events("select colours: no own row", Counts(&GDlgSupp::ControlBId, Rows));
	// The first player's name in no row: in order.
	Standard();
	NodeNameType stranger{};
	Name(stranger, u"Nobody");
	NodeNameType::Array.Clear();
	NodeNameType::Array.AddItem(&stranger);
	NetShare::SelectRowColors(Dialog);
	NodeNameType::Array.Clear();
	Check_Events("select colours: own name in no row", Counts(&GDlgSupp::ControlBId, Rows));
	// An empty row (null node): the executable calls GetColor through it.
	if constexpr (Fixes::Enabled) {
		Standard();
		SessionClass::Instance.PlayerRowNodes[3] = nullptr;
		Fill_Color_Combos();
		NetShare::SelectRowColors(Dialog);
		Check_Events("select colours: an empty row (fix)", Counts(&GDlgSupp::ControlBId, HostFirst));
	}
}

// --- 0x5EA3E0 ----------------------------------------------------------------------

struct Pictures
{
	Pictures()
	{
		for (char const * name : {"wolhost.pcx", "wolacpt.pcx", "usai.pcx", "japi.pcx", "frai.pcx", "rani.pcx",
				 "obsi.pcx"}) {
			PCX::Entry entry;
			entry.Surface = new BSurface(2, 2);
			PCX::Instance.Pictures.Insert(Wstring(name), entry);
			Surfaces[name] = entry.Surface;
		}
		for (int row = 0; row < 8; ++row) {
			for (int id : {NetShare::RowAcceptControl(row), GDlgSupp::ControlEId(row)}) {
				OwnerDraw::Dialogs.Insert(WindowOf(id), OwnerDrawDialogElement{});
			}
		}
	}
	~Pictures()
	{
		for (auto const & [name, surface] : Surfaces) {
			PCX::Entry entry;
			PCX::Instance.Pictures.Remove(Wstring(name.c_str()), &entry);
			delete surface;
		}
		for (int row = 0; row < 8; ++row) {
			for (int id : {NetShare::RowAcceptControl(row), GDlgSupp::ControlEId(row)}) {
				OwnerDrawDialogElement element;
				OwnerDraw::Dialogs.Remove(WindowOf(id), &element);
			}
		}
	}
	// The picture on control `id`, and a mark to see it written.
	Surface * On(int id) { return OwnerDraw::Dialogs.Find(WindowOf(id))->ControlImage; }
	void Mark()
	{
		for (int row = 0; row < 8; ++row) {
			for (int id : {NetShare::RowAcceptControl(row), GDlgSupp::ControlEId(row)}) {
				OwnerDraw::Dialogs.Find(WindowOf(id))->ControlImage = &marker;
			}
		}
	}
	std::map<std::string, BSurface *> Surfaces;
	BSurface marker{1, 1};
};

void Check_Pictures(char const * what, Pictures & pictures)
{
	// The accept marks: the host's row the host picture, the computer's
	// and the accepted guest's the accept picture, the rest none.
	std::map<std::string, BSurface *> & s = pictures.Surfaces;
	Check(what, pictures.On(0x6D2) == s["wolacpt.pcx"] && pictures.On(0x6D3) == s["wolacpt.pcx"]
		&& pictures.On(0x6D4) == s["wolhost.pcx"] && pictures.On(0x6D5) == nullptr && pictures.On(0x6D9) == nullptr);
	// The flags: the guest's country 0, the computer's 2, the host's 1,
	// the empty and the placeholder rows -2, the open observer -3.
	Check(what, pictures.On(0x6DA) == s["usai.pcx"] && pictures.On(0x6DB) == s["frai.pcx"]
		&& pictures.On(0x6DC) == s["japi.pcx"] && pictures.On(0x6DD) == s["rani.pcx"]
		&& pictures.On(0x6E0) == s["rani.pcx"] && pictures.On(0x6E1) == s["obsi.pcx"]);
}

void TestRefresh()
{
	Pictures pictures;
	// Every row's ping 50 before; shown again: the rows without a player
	// (1 the computer, 3 empty, 4 to 7 placeholders) -1.
	auto set_pings = [] {
		for (int & ping : WOL::RowPings) {
			ping = 50;
		}
	};
	auto pings = [] {
		std::string out;
		for (int ping : WOL::RowPings) {
			out += std::to_string(ping) + ",";
		}
		return out;
	};
	std::string const shown = "50,-1,50,-1,-1,-1,-1,-1,";
	std::string const kept = "50,50,50,50,50,50,50,50,";
	Mode mode;
	V const selects = Join({Counts(&GDlgSupp::ControlAId, Rows), Counts(&GDlgSupp::ControlBId, HostFirst),
		Counts(&GDlgSupp::ControlCId, Rows), Counts(&GDlgSupp::ControlDId, Rows)});

	// Full, an internet game.
	Standard();
	SessionClass::Instance.GameMode = 4;
	SessionClass::Instance.MPGameMode = &mode;
	pictures.Mark();
	set_pings();
	NetShare::RefreshRows(Dialog, true);
	Check_Events("refresh, full: the steps", Join({{"rows"}, selects, {"slot30"}}));
	Check("refresh, full: the pings shown, before slot 30", pings() == shown && mode.PingAtSlot30 == -1);
	Check("refresh, full: the dialog to slot 30", mode.Slot30 == Dialog);
	Check_Row("refresh, full: the combos filled", 2, {Item{"Host", Data(&host)}});
	Check_Pictures("refresh, full: the pictures", pictures);
	// Full outside an internet game: no seam.
	Standard();
	SessionClass::Instance.MPGameMode = &mode;
	set_pings();
	NetShare::RefreshRows(Dialog, true);
	Check_Events("refresh, full, LAN: the steps", Join({{"rows"}, selects, {"slot30"}}));
	Check("refresh, full, LAN: the pings untouched", pings() == kept);

	// By changes: every text new the first time.
	Standard();
	SessionClass::Instance.MPGameMode = &mode;
	NetShare::ClearOptionTexts();
	NetShare::StartsText[0] = 0;
	NetShare::TeamsText[0] = 0;
	NetShare::RowsText[0] = 0;
	pictures.Mark();
	NetShare::RefreshRows(Dialog, false);
	Check_Events("refresh: first, all", Join({{"slot30", "rows"}, selects}));
	Check_Pictures("refresh: the pictures", pictures);
	Check("refresh: the texts", Narrow(NetShare::RowsText)
		== "Guest,@EasyAI@,Host,@Waiting@,@Open@,@Closed@,@Waiting@,@OpenObserver@,"
		&& std::strcmp(NetShare::OptionsText, "0,2,1,-2,-2,-2,-2,-3,") == 0
		&& std::strcmp(NetShare::ColorsText, "3,5,1,-2,-2,-2,-2,-2,") == 0
		&& std::strcmp(NetShare::StartsText, "4,6,2,-2,-2,-2,-2,-2,") == 0
		&& std::strcmp(NetShare::TeamsText, "1,2,0,-2,-2,-2,-2,-2,") == 0
		&& std::strcmp(NetShare::OldColorsText, "") == 0);
	// Nothing changed: only slot 30 (and the pictures).
	Events.clear();
	pictures.Mark();
	NetShare::RefreshRows(Dialog, false);
	Check_Events("refresh: nothing changed", V{"slot30"});
	Check_Pictures("refresh: the pictures again", pictures);
	Check("refresh: the copies", std::strcmp(NetShare::OldColorsText, "3,5,1,-2,-2,-2,-2,-2,") == 0
		&& std::strcmp(NetShare::OldStartsText, "4,6,2,-2,-2,-2,-2,-2,") == 0
		&& std::strcmp(NetShare::OldTeamsText, "1,2,0,-2,-2,-2,-2,-2,") == 0
		&& std::strcmp(NetShare::OldOptionsText, "0,2,1,-2,-2,-2,-2,-3,") == 0
		&& Narrow(NetShare::LastRowsText) == Narrow(NetShare::RowsText));
	// One start changed: the starts only.
	Events.clear();
	guest.StartPoint = 7;
	NetShare::RefreshRows(Dialog, false);
	Check_Events("refresh: a start changed", Join({{"slot30"}, Counts(&GDlgSupp::ControlCId, Rows)}));
	// A team, then a country, then a colour.
	Events.clear();
	guest.Team = 3;
	NetShare::RefreshRows(Dialog, false);
	Check_Events("refresh: a team changed", Join({{"slot30"}, Counts(&GDlgSupp::ControlDId, Rows)}));
	Events.clear();
	guest.Country = 3;
	NetShare::RefreshRows(Dialog, false);
	Check_Events("refresh: a country changed", Join({{"slot30"}, Counts(&GDlgSupp::ControlAId, Rows)}));
	Events.clear();
	guest.Color = 6;
	NetShare::RefreshRows(Dialog, false);
	Check_Events("refresh: a colour changed", Join({{"slot30"}, Counts(&GDlgSupp::ControlBId, HostFirst)}));
	// A row's name changed in an internet game: the combos and the seam.
	Events.clear();
	SessionClass::Instance.GameMode = 4;
	set_pings();
	NetShare::RefreshRows(Dialog, false);
	Check("refresh: internet game, nothing changed: the pings untouched", pings() == kept);
	Events.clear();
	Name(guest, u"Visitor");
	NetShare::RefreshRows(Dialog, false);
	Check_Events("refresh: a name changed", V{"slot30", "rows"});
	Check("refresh: a name changed: the pings shown, after slot 30", pings() == shown && mode.PingAtSlot30 == 50);
	Check_Row("refresh: the new name", 0, Join({Item{"Visitor", Data(&guest)}}, Choices(true, false, true)));
	// No game mode: no slot 30.
	Events.clear();
	SessionClass::Instance.MPGameMode = nullptr;
	NetShare::RefreshRows(Dialog, false);
	Check("refresh: no mode", Events.empty());
	set_pings();
	// An empty row (null node): the executable reads its mark and calls
	// its getters through null.
	if constexpr (Fixes::Enabled) {
		Standard();
		SessionClass::Instance.PlayerRowNodes[3] = nullptr;
		NetShare::ClearOptionTexts();
		NetShare::RowsText[0] = 0;
		pictures.Mark();
		NetShare::RefreshRows(Dialog, false);
		Check("refresh: an empty row's values (fix)", std::strcmp(NetShare::ColorsText, "3,5,1,-2,-2,-2,-2,-2,") == 0
			&& std::strcmp(NetShare::OptionsText, "0,2,1,-2,-2,-2,-2,-3,") == 0);
		Check_Pictures("refresh: an empty row's pictures (fix)", pictures);
		set_pings();
	}
}

} // namespace

int main()
{
	Load_Strings();
	Install();
	TestFill();
	TestTexts();
	TestSelectColors();
	TestRefresh();

	SessionClass & session = SessionClass::Instance;
	for (NodeNameType *& node : session.PlayerRowNodes) {
		node = nullptr;
	}
	session.GameMode = 0;
	session.MPGameMode = nullptr;
	NetShare::ObserverRow = -1;
	NetShare::OpenSlot = nullptr;
	NetShare::ClosedSlot = nullptr;
	NetShare::EasyAISlot = nullptr;
	NetShare::NormalAISlot = nullptr;
	NetShare::HardAISlot = nullptr;
	NetShare::WaitingSlot = nullptr;
	NodeNameType::OpenObserverSlot = nullptr;
	NodeNameType::Array.Clear();
	WOL::GameTournament = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
