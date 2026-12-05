// The co-operative campaign's setup dialog helpers (wave 18, lower range).
// VERIFIES 0x46F5E0
// VERIFIES 0x46F810
// VERIFIES 0x46F880
// VERIFIES 0x46F600
// VERIFIES 0x46F6D0
// VERIFIES 0x46F8F0
// VERIFIES 0x46FAC0
// VERIFIES 0x46FA20
// VERIFIES 0x46DCC0
// VERIFIES 0x46DD70
// VERIFIES 0x46DE20
//
// Expected values by hand from the disassembly. The dialog calls go to a
// small combo box model keyed by control id (as in the GDlgSupp test); the
// string table is "loaded" with no labels. The rows' nodes are the test's:
// two players (p0, p1, and p2 for row 3), the placeholders, and the
// computer players' slot values in the session's Config.AISlots. The
// GDlgSupp functions these helpers call (SelectSide, SelectColor,
// SelectStart and the control ids) are separately verified; what they do
// to the combos and the choice tables is asked of them here.
#include "coopcamp/coopcampdialog.h"

#include "game/globals.h"
#include "graphics/surface.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/gdlgsupp.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/pcx.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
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

// --- a combo box model -----------------------------------------------------

struct Item
{
	void const * Text = nullptr;
	std::intptr_t Data = 0;
};

struct Combo
{
	std::vector<Item> Items;
	std::intptr_t Selected = -1;
	bool Visible = true;
};

std::map<int, Combo> combos;
std::set<int> missing;                        // controls the dialog does not have
std::vector<int> asked;                       // GetDlgItem's ids, in order
std::vector<std::pair<int, int>> shows;       // ShowWindow: id, command
std::vector<std::pair<int, int>> enables;     // EnableWindow: id (-1 for no window), flag
std::vector<std::pair<int, int>> invalidated; // InvalidateRect: id, erase (-1 with a rectangle)
void * const Dialog = reinterpret_cast<void *>(static_cast<std::uintptr_t>(0xD1A0));

void * WindowOf(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
}

int IdOf(void * window)
{
	return window == nullptr ? -1 : static_cast<int>(reinterpret_cast<std::uintptr_t>(window) - 0x10000);
}

void * ItemHandler(void * dialog, int id)
{
	asked.push_back(id);
	if (dialog != Dialog || id == -1 || missing.count(id) != 0) {
		return nullptr;
	}
	return WindowOf(id);
}

int ShowHandler(void * window, int command)
{
	shows.push_back({IdOf(window), command});
	if (window == nullptr) {
		return 0;
	}
	Combo & combo = combos[IdOf(window)];
	bool const was = combo.Visible;
	combo.Visible = command != 0;
	return was ? 1 : 0;
}

std::intptr_t SendHandler(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (window == nullptr) {
		return -1;
	}
	Combo & combo = combos[IdOf(window)];
	switch (message) {
	case 0x14B:
		combo.Items.clear();
		combo.Selected = -1;
		return 0;
	case 0x4C2:
		combo.Items.push_back(Item{reinterpret_cast<void const *>(static_cast<std::uintptr_t>(lParam)), 0});
		return static_cast<std::intptr_t>(combo.Items.size() - 1);
	case 0x151:
		combo.Items.at(wParam).Data = lParam;
		return 0;
	case 0x14E:
		combo.Selected = static_cast<std::intptr_t>(wParam);
		return 0;
	case 0x146:
		return static_cast<std::intptr_t>(combo.Items.size());
	case 0x147:
		return combo.Selected;
	case 0x150:
		return wParam < combo.Items.size() ? combo.Items[wParam].Data : -1;
	default:
		return 0;
	}
}

int EnableHandler(void * window, int enable)
{
	enables.push_back({IdOf(window), enable});
	return 0;
}

int InvalidateHandler(void * window, void const * rect, int erase)
{
	invalidated.push_back({IdOf(window), rect == nullptr ? erase : -1});
	return 1;
}

void MakeCombo(int id, std::vector<std::intptr_t> const & data, bool visible = true)
{
	Combo & combo = combos[id];
	combo = Combo{};
	for (std::intptr_t value : data) {
		combo.Items.push_back(Item{nullptr, value});
	}
	combo.Visible = visible;
}

// The data of the combo's selected item, -99 for none.
std::intptr_t SelectedData(int id)
{
	Combo const & combo = combos[id];
	if (combo.Selected < 0 || combo.Selected >= static_cast<std::intptr_t>(combo.Items.size())) {
		return -99;
	}
	return combo.Items[combo.Selected].Data;
}

std::intptr_t AsData(void const * pointer)
{
	return static_cast<std::intptr_t>(reinterpret_cast<std::uintptr_t>(pointer));
}

struct Mode : MPGameModeClass
{
	int Slot10 = 6;
	std::set<unsigned> Refused;
	int vt_entry_28() override { return Slot10; }
	bool vt_entry_1C(unsigned side) override { return Refused.count(side) == 0; }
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

// --- the owner-draw dictionary and the PCX cache --------------------------

using DialogDict = Dictionary<void *, OwnerDrawDialogElement>;
DialogDict::Node DialogNodes[4];
DialogDict::Node * DialogBuckets[2];
int DialogNodesUsed = 0;

unsigned HashWindow(void * const & window)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(window));
}

OwnerDrawDialogElement & AddDialog(void * window)
{
	DialogDict::Node & node = DialogNodes[DialogNodesUsed++];
	node.Key = window;
	unsigned const bucket = HashWindow(window) & 1u;
	node.Next = DialogBuckets[bucket];
	DialogBuckets[bucket] = &node;
	++OwnerDraw::Dialogs.Count;
	return node.Value;
}

using PictureDict = Dictionary<Wstring, PCX::Entry>;
std::vector<PictureDict::Node *> PictureNodes;
PictureDict::Node * PictureBuckets[4];

unsigned HashName(Wstring const & name)
{
	return static_cast<unsigned>(std::strlen(name.PeekBuffer()));
}

BSurface * AddPicture(char const * name)
{
	auto * const node = new PictureDict::Node;
	node->Key = name;
	node->Value.Surface = new BSurface(2, 2);
	unsigned const bucket = HashName(node->Key) & 3u;
	node->Next = PictureBuckets[bucket];
	PictureBuckets[bucket] = node;
	++PCX::Instance.Pictures.Count;
	PictureNodes.push_back(node);
	return node->Value.Surface;
}

// --- the rows ----------------------------------------------------------------

NodeNameType openSlot, closedSlot, easySlot, normalSlot, hardSlot, waitingSlot, observerSlot;
NodeNameType p0, p1, p2;

void Player(NodeNameType & node, int country, int initialCountry, int color, int initialColor, int start,
	int initialStart)
{
	node.Country = country;
	node.InitialCountry = initialCountry;
	node.Color = color;
	node.InitialColor = initialColor;
	node.StartPoint = start;
	node.InitialStartPoint = initialStart;
}

// Rows: 0 p0, 1 p1, 2 hard AI, 3 open, 4 closed, 5 waiting, 6 the open
// observer row, 7 easy AI.
void StandardRows()
{
	SessionClass & session = SessionClass::Instance;
	NodeNameType * const rows[8] = {&p0, &p1, &hardSlot, &openSlot, &closedSlot, &waitingSlot, &observerSlot, &easySlot};
	for (int i = 0; i < 8; ++i) {
		session.PlayerRowNodes[i] = rows[i];
	}
	// p0: country 4, colour 3, start 2; p1: a random country, colour 3,
	// a start marked random but holding 2.
	Player(p0, 4, -1, 3, -1, 2, -1);
	Player(p1, 0, -2, 3, -1, 2, -2);
	AISlotsStruct & ai = session.Config.AISlots;
	ai.Countries[2] = 7;
	ai.Colors[2] = 5;
	ai.Starts[2] = 7;
	ai.Countries[7] = 9;
	ai.Colors[7] = 0;
	ai.Starts[7] = 0;
}

// --- the tests -----------------------------------------------------------

void TestIdsAndRowValues()
{
	using namespace CoopCampaignDialog;
	Check("name combo: rows 0 and 1", NameComboId(0) == 0x411 && NameComboId(1) == 0x412);
	Check("name combo: others -1", NameComboId(2) == -1 && NameComboId(7) == -1 && NameComboId(-1) == -1);

	StandardRows();
	Check("colour: a player", RowColor(0) == 3);
	p1.InitialColor = -2;
	Check("colour: a random player", RowColor(1) == -2);
	p1.InitialColor = -1;
	Check("colour: computer players' slots", RowColor(2) == 5 && RowColor(7) == 0);
	Check("colour: open, closed, waiting, observer -2",
		RowColor(3) == -2 && RowColor(4) == -2 && RowColor(5) == -2 && RowColor(6) == -2);
	Check("start: a player, and a random mark holding 2", RowStart(0) == 2 && RowStart(1) == 2);
	p1.StartPoint = -1;
	Check("start: random", RowStart(1) == -2);
	p1.StartPoint = 2;
	Check("start: computer players' slots", RowStart(2) == 7 && RowStart(7) == 0);
	Check("start: the placeholders -2", RowStart(3) == -2 && RowStart(4) == -2 && RowStart(5) == -2 && RowStart(6) == -2);
	if constexpr (Fixes::Enabled) {
		// FIX CoopRowColorNoNode, CoopRowStartNoNode: the executable reads
		// a row without a node through null.
		SessionClass::Instance.PlayerRowNodes[7] = nullptr;
		Check("no node: -2 (fix)", RowColor(7) == -2 && RowStart(7) == -2);
	}
	StandardRows();
}

void TestNameCombos()
{
	StandardRows();
	MakeCombo(0x411, {9, 9});
	MakeCombo(0x412, {9});
	asked.clear();
	CoopCampaignDialog::FillNameCombos(Dialog);
	Combo const & first = combos[0x411];
	Combo const & second = combos[0x412];
	Check("names: p0 alone, selected, shown", first.Items.size() == 1 && first.Items[0].Text == &p0
		&& first.Items[0].Data == AsData(&p0) && first.Selected == 0 && first.Visible);
	Check("names: p1 alone, selected, shown", second.Items.size() == 1 && second.Items[0].Text == &p1
		&& second.Items[0].Data == AsData(&p1) && second.Selected == 0 && second.Visible);
	// Each visible combo: asked once, again, and through the dialog.
	Check("names: only the two combos asked", asked == std::vector<int>({0x411, 0x411, 0x411, 0x412, 0x412, 0x412}));

	// A hidden combo is left alone.
	MakeCombo(0x411, {9, 9}, false);
	CoopCampaignDialog::FillNameCombos(Dialog);
	Check("names: a hidden combo untouched", combos[0x411].Items.size() == 2 && !combos[0x411].Visible
		&& combos[0x411].Selected == -1);
	// A row without a node: the combo is hidden and stays so (quirk).
	SessionClass::Instance.PlayerRowNodes[1] = nullptr;
	MakeCombo(0x412, {9});
	CoopCampaignDialog::FillNameCombos(Dialog);
	Check("names: no node, hidden for good", combos[0x412].Items.size() == 1 && !combos[0x412].Visible);
	StandardRows();
}

int const SideCombos[8] = {0x6A1, 0x510, 0x513, 0x51E, 0x514, 0x51F, 0x520, 0x521}; // column A

void MakeSideCombos()
{
	for (int id : SideCombos) {
		MakeCombo(id, {-3, -2, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9});
	}
	combos[SideCombos[4]].Visible = false; // row 4's combo is hidden
}

void TestSides()
{
	SessionClass & session = SessionClass::Instance;
	StandardRows();

	// No game mode: the fallback is -2 and nothing is refused.
	session.GameMode = 3;
	session.MPGameMode = nullptr;
	MakeSideCombos();
	CoopCampaignDialog::SelectSides(Dialog);
	Check("sides: player, random player, AI slot", SelectedData(0x6A1) == 4 && SelectedData(0x510) == -2
		&& SelectedData(0x513) == 7);
	Check("sides: open and waiting take -2, observer -3, AI slot 9", SelectedData(0x51E) == -2
		&& SelectedData(0x51F) == -2 && SelectedData(0x520) == -3 && SelectedData(0x521) == 9);
	Check("sides: the hidden combo passed over", combos[0x514].Selected == -1 && !combos[0x514].Visible);
	Check("sides: the others shown again", combos[0x6A1].Visible && combos[0x521].Visible);

	// A LAN game with a mode: the fallback is the mode's slot 10 (6); the
	// mode refuses 4 and 9.
	Mode mode;
	mode.Refused = {4u, 9u};
	session.MPGameMode = &mode;
	MakeSideCombos();
	CoopCampaignDialog::SelectSides(Dialog);
	Check("mode: a refused player side becomes 6, stored", SelectedData(0x6A1) == 6 && p0.Country == 6
		&& p0.InitialCountry == -1);
	Check("mode: random allowed, AI 7 allowed", SelectedData(0x510) == -2 && SelectedData(0x513) == 7);
	Check("mode: open and waiting rows 6", SelectedData(0x51E) == 6 && SelectedData(0x51F) == 6);
	Check("mode: observer -3", SelectedData(0x520) == -3);
	Check("mode: a refused AI side becomes 6, stored", SelectedData(0x521) == 6
		&& session.Config.AISlots.Countries[7] == 6);

	// A skirmish with a mode: the fallback stays -2.
	session.GameMode = 5;
	StandardRows();
	MakeSideCombos();
	CoopCampaignDialog::SelectSides(Dialog);
	Check("skirmish: refused player -> random, stored", SelectedData(0x6A1) == -2 && p0.Country == 0
		&& p0.InitialCountry == -2);
	Check("skirmish: open row -2, refused AI -2", SelectedData(0x51E) == -2 && SelectedData(0x521) == -2
		&& session.Config.AISlots.Countries[7] == -2);

	session.MPGameMode = nullptr;
	session.GameMode = 0;
	StandardRows();
}

void ResetColorChoices()
{
	GDlgSupp::InitColorChoices();
	GDlgSupp::FillColorCombos(Dialog);
}

void TestColors()
{
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 0;
	StandardRows();
	// p0 and p1 both want colour 3; this computer's row is 1, which goes
	// first.
	session.OwnRow = 1;
	ResetColorChoices();
	CoopCampaignDialog::SelectColors(Dialog);
	GDlgSupp::Choice const * const colors = GDlgSupp::ColorChoices;
	Check("colours: own row 1 holds 3", colors[3].Owner == 1 && SelectedData(0x522) == 3);
	Check("colours: row 0 found 3 taken: random", SelectedData(0x6A2) == -2);
	Check("colours: AI slots hold 5 and 0", colors[5].Owner == 2 && colors[0].Owner == 7
		&& SelectedData(0x523) == 5 && SelectedData(0x528) == 0);
	Check("colours: nothing else held", colors[1].Owner == -1 && colors[2].Owner == -1 && colors[4].Owner == -1
		&& colors[6].Owner == -1 && colors[7].Owner == -1);
	Check("colours: the placeholder rows random", SelectedData(0x524) == -2 && SelectedData(0x527) == -2);

	// Without a row of its own, rows go in order: row 0 takes 3.
	session.OwnRow = -1;
	ResetColorChoices();
	CoopCampaignDialog::SelectColors(Dialog);
	Check("colours, no own row: row 0 holds 3", colors[3].Owner == 0 && SelectedData(0x6A2) == 3
		&& SelectedData(0x522) == -2);
	// Own row 7: the easy AI's 0 is held first either way; p0 then p1.
	session.OwnRow = 7;
	ResetColorChoices();
	CoopCampaignDialog::SelectColors(Dialog);
	Check("colours, own row 7", colors[0].Owner == 7 && colors[3].Owner == 0);
	session.OwnRow = 0;
}

void TestStarts()
{
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 0;
	StandardRows();
	session.OwnRow = 1; // no part here: rows go in order
	GDlgSupp::InitStartChoices();
	GDlgSupp::FillStartCombos(Dialog);
	CoopCampaignDialog::SelectStarts(Dialog);
	GDlgSupp::Choice const * const starts = GDlgSupp::StartChoices;
	Check("starts: row 0 holds 2, row 1 finds it taken", starts[2].Owner == 0 && SelectedData(0x6A3) == 2
		&& SelectedData(0x6A4) == -2);
	Check("starts: AI slots hold 7 and 0", starts[7].Owner == 2 && starts[0].Owner == 7 && SelectedData(0x6A5) == 7
		&& SelectedData(0x6AB) == 0);
	Check("starts: placeholder rows random", SelectedData(0x6A6) == -2 && SelectedData(0x6AA) == -2);
	session.OwnRow = 0;
}

void TestAcceptPictures()
{
	StandardRows();
	BSurface * const host = AddPicture("wolhost.pcx");
	BSurface * const accept = AddPicture("wolacpt.pcx");
	AddPicture("other.pcx");
	PictureDict & pictures = PCX::Instance.Pictures;
	pictures.Table = PictureBuckets;
	pictures.TableSize = 4;
	pictures.TableBits = 2;
	pictures.HashFunction = &HashName;
	DialogDict & dialogs = OwnerDraw::Dialogs;
	dialogs.Table = DialogBuckets;
	dialogs.TableSize = 2;
	dialogs.TableBits = 1;
	dialogs.HashFunction = &HashWindow;
	OwnerDrawDialogElement & icon0 = AddDialog(WindowOf(0x6D2));
	OwnerDrawDialogElement & icon1 = AddDialog(WindowOf(0x6D3));

	using CoopCampaignDialog::Accepted;
	for (bool & flag : Accepted) {
		flag = true;
	}
	// Row 3 is a player too; rows past 1 have no picture.
	SessionClass::Instance.PlayerRowNodes[3] = &p2;
	invalidated.clear();
	asked.clear();
	CoopCampaignDialog::ShowAcceptPictures(Dialog);
	Check("accept: the host picture on row 0", icon0.ControlImage == host && icon0.StaticDrawMode == 2);
	Check("accept: the accept picture on row 1", icon1.ControlImage == accept && icon1.StaticDrawMode == 2);
	Check("accept: two repaints", invalidated.size() == 2);
	Check("accept: only the two pictures asked", asked == std::vector<int>({0x6D2, 0x6D3}));

	Accepted[0] = false;
	CoopCampaignDialog::ShowAcceptPictures(Dialog);
	Check("accept: not accepted shows none", icon0.ControlImage == nullptr && icon1.ControlImage == accept);

	// Row 1 a computer player: its picture is not touched.
	Accepted[0] = true;
	Accepted[1] = false;
	SessionClass::Instance.PlayerRowNodes[1] = &hardSlot;
	CoopCampaignDialog::ShowAcceptPictures(Dialog);
	Check("accept: an AI row untouched", icon0.ControlImage == host && icon1.ControlImage == accept);
	// A missing control, and a row without a node.
	SessionClass::Instance.PlayerRowNodes[1] = &p1;
	missing = {0x6D3};
	SessionClass::Instance.PlayerRowNodes[0] = nullptr;
	icon0.ControlImage = nullptr;
	invalidated.clear();
	CoopCampaignDialog::ShowAcceptPictures(Dialog);
	Check("accept: no node, no control: nothing", invalidated.empty() && icon0.ControlImage == nullptr
		&& icon1.ControlImage == accept);
	missing.clear();
	for (bool & flag : Accepted) {
		flag = false;
	}
	StandardRows();
}

void TestEnable()
{
	SessionClass & session = SessionClass::Instance;
	StandardRows();
	session.PlayerRowNodes[3] = &p2;
	session.OwnRow = 0;
	using Pairs = std::vector<std::pair<int, int>>;

	enables.clear();
	CoopCampaignDialog::EnableOtherRows(Dialog, 0x101); // the low byte: 1
	Check("others: rows 1 and 3", enables == Pairs({{0x412, 1}, {0x510, 1}, {0x522, 1}, {0x6A4, 1},
		{-1, 1}, {0x51E, 1}, {0x524, 1}, {0x6A6, 1}}));
	enables.clear();
	CoopCampaignDialog::EnableOtherRows(Dialog, 0x100); // the low byte: 0
	Check("others: disabled", enables.size() == 8 && enables[0] == std::make_pair(0x412, 0)
		&& enables[7] == std::make_pair(0x6A6, 0));
	session.OwnRow = 3;
	enables.clear();
	CoopCampaignDialog::EnableOtherRows(Dialog, 1);
	Check("others: own row 3, rows 0 and 1", enables == Pairs({{0x411, 1}, {0x6A1, 1}, {0x6A2, 1}, {0x6A3, 1},
		{0x412, 1}, {0x510, 1}, {0x522, 1}, {0x6A4, 1}}));

	// The own row; the handle is not the network name.
	std::strcpy(session.Handle, "Alpha");
	WideChar const bravo[] = {'B', 'r', 'a', 'v', 'o', 0};
	WideChar const alpha[] = {'A', 'l', 'p', 'h', 'a', 0};
	std::memcpy(Game::NetworkText, bravo, sizeof(bravo));
	session.OwnRow = 1;
	enables.clear();
	invalidated.clear();
	CoopCampaignDialog::EnableOwnRow(Dialog, 1);
	Check("own: row 1's four", enables == Pairs({{0x412, 1}, {0x510, 1}, {0x522, 1}, {0x6A4, 1}})
		&& invalidated.empty());
	// The handle is the network name: control 0x732 too, repainted.
	std::memcpy(Game::NetworkText, alpha, sizeof(alpha));
	enables.clear();
	CoopCampaignDialog::EnableOwnRow(Dialog, 0x200);
	Check("own: and 0x732", enables == Pairs({{0x412, 0}, {0x510, 0}, {0x522, 0}, {0x6A4, 0}, {0x732, 0}})
		&& invalidated == Pairs({{0x732, 0}}));
	missing = {0x732};
	enables.clear();
	invalidated.clear();
	CoopCampaignDialog::EnableOwnRow(Dialog, 1);
	Check("own: no 0x732 control", enables.size() == 4 && invalidated.empty());
	missing.clear();
	// Row 3 has no name combo; no row at all asks for nothing that exists.
	session.OwnRow = 3;
	enables.clear();
	CoopCampaignDialog::EnableOwnRow(Dialog, 1);
	Check("own: row 3", enables == Pairs({{-1, 1}, {0x51E, 1}, {0x524, 1}, {0x6A6, 1}, {0x732, 1}}));
	session.OwnRow = -1;
	enables.clear();
	CoopCampaignDialog::EnableOwnRow(Dialog, 1);
	Check("own: no row", enables == Pairs({{-1, 1}, {-1, 1}, {-1, 1}, {-1, 1}, {0x732, 1}}));
	Game::NetworkText[0] = 0;
	session.Handle[0] = '\0';
	session.OwnRow = 0;
	StandardRows();
}

void TestShowControls()
{
	using Pairs = std::vector<std::pair<int, int>>;
	int const order[] = {0x732, 0x72F, 0x798, 0x799, 0x79A, 0x79B, 0x77E, 0x6D2, 0x6D3, 0x411, 0x412, 0x6DA, 0x6DB,
		0x6A1, 0x510, 0x6A2, 0x522, 0x6A3, 0x6A4, 0x6D1, 0x5A8, 0x71C, 0x468};
	Pairs expected;
	for (int id : order) {
		expected.push_back({id, id == 0x71C ? 0 : 5});
	}
	shows.clear();
	invalidated.clear();
	CoopCampaignDialog::ShowControls(Dialog, 5);
	Check("show: every control, 0x71C the other way", shows == expected);
	Check("show: 0x732 repainted", invalidated == Pairs({{0x732, 0}}));
	shows.clear();
	CoopCampaignDialog::ShowControls(Dialog, 0);
	Check("hide: 0x71C shown", shows.size() == expected.size() && shows[21] == std::make_pair(0x71C, 1)
		&& shows[0] == std::make_pair(0x732, 0) && shows[22] == std::make_pair(0x468, 0));
	shows.clear();
	CoopCampaignDialog::ShowControls(Dialog, 3);
	Check("any other command: 0x71C hidden", shows[21] == std::make_pair(0x71C, 0) && shows[20] == std::make_pair(0x5A8, 3));
	// Missing controls are passed over (0x732 without its repaint).
	missing = {0x732, 0x798, 0x71C};
	shows.clear();
	invalidated.clear();
	CoopCampaignDialog::ShowControls(Dialog, 5);
	Check("show: missing ones passed over", shows.size() == expected.size() - 3 && invalidated.empty()
		&& shows[0] == std::make_pair(0x72F, 5) && shows[1] == std::make_pair(0x799, 5)
		&& shows.back() == std::make_pair(0x468, 5));
	missing.clear();
}

} // namespace

int main()
{
	StringTable::IsLoaded = true;
	StringTable::Labels = new CSFLabel[1]{};
	StringTable::LabelCount = 0;
	Platform::DialogItemHandler = ItemHandler;
	Platform::ShowWindowHandler = ShowHandler;
	Platform::SendMessageHandler = SendHandler;
	Platform::EnableWindowHandler = EnableHandler;
	Platform::InvalidateRectHandler = InvalidateHandler;
	NetShare::OpenSlot = &openSlot;
	NetShare::ClosedSlot = &closedSlot;
	NetShare::EasyAISlot = &easySlot;
	NetShare::NormalAISlot = &normalSlot;
	NetShare::HardAISlot = &hardSlot;
	NetShare::WaitingSlot = &waitingSlot;
	NodeNameType::OpenObserverSlot = &observerSlot;

	TestIdsAndRowValues();
	TestNameCombos();
	TestSides();
	TestColors();
	TestStarts();
	TestAcceptPictures();
	TestEnable();
	TestShowControls();

	for (PictureDict::Node * node : PictureNodes) {
		delete node->Value.Surface;
		delete node;
	}
	PCX::Instance.Pictures.Table = nullptr;
	PCX::Instance.Pictures.TableSize = 0;
	PCX::Instance.Pictures.Count = 0;
	OwnerDraw::Dialogs.Table = nullptr;
	OwnerDraw::Dialogs.TableSize = 0;
	OwnerDraw::Dialogs.Count = 0;
	NetShare::OpenSlot = nullptr;
	NetShare::ClosedSlot = nullptr;
	NetShare::EasyAISlot = nullptr;
	NetShare::NormalAISlot = nullptr;
	NetShare::HardAISlot = nullptr;
	NetShare::WaitingSlot = nullptr;
	NodeNameType::OpenObserverSlot = nullptr;
	for (NodeNameType *& node : SessionClass::Instance.PlayerRowNodes) {
		node = nullptr;
	}
	Platform::DialogItemHandler = nullptr;
	Platform::ShowWindowHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	Platform::EnableWindowHandler = nullptr;
	Platform::InvalidateRectHandler = nullptr;
	StringTable::Unload();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_coopdialog: all passed\n");
	return 0;
}
