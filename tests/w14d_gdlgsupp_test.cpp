// The multiplayer dialog's per-row functions (GDlgSupp.cpp), the
// helpers they wait on and the CD drive list (wave 14a, dialog pass).
// VERIFIES 0x4E34A0 (GDlgSupp::ShowPing)
// VERIFIES 0x4E3560 (GDlgSupp::SideIcon)
// VERIFIES 0x4E3690 (GDlgSupp::UpdateSideIcon)
// VERIFIES 0x4E3B90 (GDlgSupp::FillSideCombos)
// VERIFIES 0x4E3CE0 (GDlgSupp::SelectPlayerSide)
// VERIFIES 0x4E3F70 (GDlgSupp::SelectSide)
// VERIFIES 0x4E4820 (GDlgSupp::FillColorCombos)
// VERIFIES 0x4E48E0 (GDlgSupp::SelectPlayerColor)
// VERIFIES 0x4E49A0 (GDlgSupp::SelectColor)
// VERIFIES 0x4E4C20 (GDlgSupp::TakeSelectedColor)
// VERIFIES 0x4E5310 (GDlgSupp::FillStartCombos)
// VERIFIES 0x4E53D0 (GDlgSupp::SelectPlayerStart)
// VERIFIES 0x4E5480 (GDlgSupp::SelectStart)
// VERIFIES 0x4E5700 (GDlgSupp::TakeSelectedStart)
// VERIFIES 0x4E5B60 (GDlgSupp::FillTeamCombo)
// VERIFIES 0x4E5D60 (GDlgSupp::FillTeamCombos)
// VERIFIES 0x4E5E20 (GDlgSupp::SelectPlayerTeam)
// VERIFIES 0x4E5ED0 (GDlgSupp::SelectTeam)
// VERIFIES 0x4E6070 (CDDriveManagerClass::CDDriveManagerClass)
// VERIFIES 0x5E2F80 (NetShare::ChosenMode)
// VERIFIES 0x5E9B20 (NetShare::ComboItemData)
// VERIFIES 0x603D30 (OwnerDraw::SetStaticPCX)
// VERIFIES 0x6BA140 (PCX::GetSurface)
// VERIFIES 0x77D970 (WOL::IsTeamLockedGame)
//
// Expected values by hand from the disassembly. The string table is
// "loaded" with no labels, so every text is the MISSING:'label' string; the
// dialog calls go to a small combo box model keyed by control id.
#include "cddrive/cddrivemanagerclass.h"
#include "library/library.h"
#include "w31_hostcd.h"
#include "graphics/surface.h"
#include "housetype/housetypeclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/stringtable.h"
#include "ui/gdlgsupp.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/pcx.h"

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

std::string Narrow(void const * text)
{
	std::string out;
	if (text == nullptr) {
		return "<null>";
	}
	for (WideChar const * at = static_cast<WideChar const *>(text); *at != 0; ++at) {
		out += static_cast<char>(*at);
	}
	return out;
}

std::string Missing(char const * label)
{
	return std::string("MISSING:'") + label + "'";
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
	int Hides = 0;
};

std::map<int, Combo> combos;
void * const Dialog = reinterpret_cast<void *>(static_cast<std::uintptr_t>(0xD1A0));

void * WindowOf(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
}

int IdOf(void * window)
{
	return static_cast<int>(reinterpret_cast<std::uintptr_t>(window) - 0x10000);
}

void * ItemHandler(void * dialog, int id)
{
	return dialog == Dialog ? WindowOf(id) : nullptr;
}

int ShowHandler(void * window, int command)
{
	Combo & combo = combos[IdOf(window)];
	bool const was = combo.Visible;
	combo.Visible = command != 0;
	if (command == 0) {
		++combo.Hides;
	}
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

// A combo with the given item data, nothing selected.
void MakeCombo(int id, std::vector<std::intptr_t> const & data, bool visible = true)
{
	Combo & combo = combos[id];
	combo = Combo{};
	for (std::intptr_t value : data) {
		combo.Items.push_back(Item{nullptr, value});
	}
	combo.Visible = visible;
}

std::vector<std::intptr_t> DataOf(int id)
{
	std::vector<std::intptr_t> out;
	for (Item const & item : combos[id].Items) {
		out.push_back(item.Data);
	}
	return out;
}

struct Mode : MPGameModeClass
{
	int Slot10 = 6;
	int Slot11 = -2;
	int vt_entry_28() override { return Slot10; }
	int vt_entry_2C() override { return Slot11; }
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

std::vector<std::pair<void *, int>> invalidated;

int InvalidateHandler(void * window, void const * rect, int erase)
{
	invalidated.push_back({window, rect == nullptr ? erase : -1});
	return 1;
}

using PictureDict = Dictionary<Wstring, PCX::Entry>;
std::vector<PictureDict::Node *> PictureNodes;
PictureDict::Node * PictureBuckets[4];

unsigned HashName(Wstring const & name)
{
	// Any hash will do for the model: the length of the name.
	return static_cast<unsigned>(std::strlen(name.PeekBuffer()));
}

BSurface * AddPicture(char const * name, unsigned char paletteMark)
{
	auto * const node = new PictureDict::Node;
	node->Key = name;
	node->Value.Surface = new BSurface(2, 2);
	node->Value.Palette.Entries[0].R = paletteMark;
	node->Value.Palette.Entries[255].B = paletteMark;
	unsigned const bucket = HashName(node->Key) & 3u;
	node->Next = PictureBuckets[bucket];
	PictureBuckets[bucket] = node;
	++PCX::Instance.Pictures.Count;
	PictureNodes.push_back(node);
	return node->Value.Surface;
}

// --- the tests -----------------------------------------------------------

void TestPCX(std::map<std::string, BSurface *> & pictures)
{
	PictureDict & dict = PCX::Instance.Pictures;
	Check("pcx: empty cache answers null", PCX::Instance.GetSurface("pingg.pcx", nullptr) == nullptr);
	dict.Table = PictureBuckets;
	dict.TableSize = 4;
	dict.TableBits = 2;
	dict.HashFunction = &HashName;
	char const * const names[] = {
		"pingg.pcx", "pingy.pcx", "pingr.pcx", "rani.pcx", "obsi.pcx", "usai.pcx", "japi.pcx", "frai.pcx",
		"geri.pcx", "gbri.pcx", "djbi.pcx", "arbi.pcx", "lati.pcx", "rusi.pcx", "yrii.pcx",
	};
	unsigned char mark = 10;
	for (char const * name : names) {
		pictures[name] = AddPicture(name, mark++);
	}
	BytePalette palette;
	palette.Entries[0].R = 99;
	Check("pcx: a miss answers null", PCX::Instance.GetSurface("nothere.pcx", &palette) == nullptr);
	Check("pcx: a miss leaves the palette", palette.Entries[0].R == 99);
	Check("pcx: a hit answers the surface", PCX::Instance.GetSurface("rani.pcx", &palette) == pictures["rani.pcx"]);
	Check("pcx: a hit copies the palette", palette.Entries[0].R == 13 && palette.Entries[255].B == 13);
	Check("pcx: the static holds the entry", PCX::LastFound.Surface == pictures["rani.pcx"]);
	Check("pcx: the static is cleared on the next call",
		PCX::Instance.GetSurface("nothere.pcx", nullptr) == nullptr && PCX::LastFound.Surface == nullptr
			&& PCX::LastFound.Palette.Entries[0].R == 13);
	// Two names of one length share a bucket: the walk compares the text.
	Check("pcx: a bucket neighbour", PCX::Instance.GetSurface("pingy.pcx", nullptr) == pictures["pingy.pcx"]
		&& PCX::Instance.GetSurface("pingr.pcx", nullptr) == pictures["pingr.pcx"]);
}

void TestHelpers()
{
	MakeCombo(0x300, {5, -1, 7});
	combos[0x300].Selected = 2;
	Check("item data: the selection", NetShare::ComboItemData(Dialog, 0x300, -1) == 7);
	Check("item data: by index", NetShare::ComboItemData(Dialog, 0x300, 0) == 5);
	Check("item data: -1 data reads 0", NetShare::ComboItemData(Dialog, 0x300, 1) == 0);
	Check("item data: CB_ERR reads 0", NetShare::ComboItemData(Dialog, 0x300, 9) == 0);

	MPGameModeClass::ModeList()->Clear();
	Check("chosen mode: none", NetShare::ChosenMode() == nullptr);
	static Mode first;
	static Mode second;
	first.MPModeIndex = 1;
	second.MPModeIndex = 5;
	MPGameModeClass::ModeList()->AddItem(&first);
	MPGameModeClass::ModeList()->AddItem(&second);
	SessionClass::Instance.Config.MPModeIndex = 5;
	Check("chosen mode: by index", NetShare::ChosenMode() == &second);
	SessionClass::Instance.Config.MPModeIndex = 3;
	Check("chosen mode: else the first", NetShare::ChosenMode() == &first);
	MPGameModeClass::ModeList()->Clear();

	SessionClass::Instance.GameMode = 3;
	WOL::GameFlags = 0x100;
	Check("team lock: not on a LAN", !WOL::IsTeamLockedGame());
	SessionClass::Instance.GameMode = 4;
	Check("team lock: internet with 0x100", WOL::IsTeamLockedGame());
	WOL::GameFlags = 0xFEFF;
	Check("team lock: internet without 0x100", !WOL::IsTeamLockedGame());
	WOL::GameFlags = 0;
	SessionClass::Instance.GameMode = 0;
}

void TestStaticPCX(std::map<std::string, BSurface *> & pictures)
{
	DialogDict & dict = OwnerDraw::Dialogs;
	invalidated.clear();
	OwnerDraw::SetStaticPCX(WindowOf(0x754), pictures["pingg.pcx"]);
	Check("static pcx: an empty dictionary does nothing", invalidated.empty());
	dict.Table = DialogBuckets;
	dict.TableSize = 2;
	dict.TableBits = 1;
	dict.HashFunction = &HashWindow;
	OwnerDrawDialogElement & ping0 = AddDialog(WindowOf(0x754));
	OwnerDrawDialogElement & icon2 = AddDialog(WindowOf(0x6DC));
	OwnerDraw::SetStaticPCX(WindowOf(0x755), pictures["pingg.pcx"]);
	Check("static pcx: an unknown window does nothing", invalidated.empty());
	OwnerDraw::SetStaticPCX(WindowOf(0x754), pictures["pingy.pcx"]);
	Check("static pcx: mode 2 and the picture",
		ping0.StaticDrawMode == 2 && ping0.ControlImage == pictures["pingy.pcx"]);
	Check("static pcx: invalidated whole, with erase", invalidated.size() == 1
		&& invalidated[0].first == WindowOf(0x754) && invalidated[0].second == 1);

	// ShowPing: row 0 -> 0x754; ping 1 is yellow, 2 red, 0 green, 3 none.
	GDlgSupp::ShowPing(Dialog, 0, 2);
	Check("ping: red", ping0.ControlImage == pictures["pingr.pcx"]);
	GDlgSupp::ShowPing(Dialog, 0, 0);
	Check("ping: green", ping0.ControlImage == pictures["pingg.pcx"]);
	GDlgSupp::ShowPing(Dialog, 0, 3);
	Check("ping: anything else shows nothing", ping0.ControlImage == nullptr && ping0.StaticDrawMode == 2);
	invalidated.clear();
	GDlgSupp::ShowPing(Dialog, 1, 0); // 0x755 is not in the dictionary
	Check("ping: row 1 is control 0x755 (not registered)", invalidated.empty());

	// SideIcon, every name.
	struct { int side; char const * name; } const sides[] = {
		{-2, "rani.pcx"}, {-3, "obsi.pcx"}, {0, "usai.pcx"}, {1, "japi.pcx"}, {2, "frai.pcx"}, {3, "geri.pcx"},
		{4, "gbri.pcx"}, {5, "djbi.pcx"}, {6, "arbi.pcx"}, {7, "lati.pcx"}, {8, "rusi.pcx"}, {9, "yrii.pcx"},
	};
	for (auto const & side : sides) {
		Check(side.name, GDlgSupp::SideIcon(side.side) == pictures[side.name]);
	}
	Check("side icon: -1 and 10 none", GDlgSupp::SideIcon(-1) == nullptr && GDlgSupp::SideIcon(10) == nullptr);
	// Library Alpha 1 (RockPatch 1.02): c10_flag.pcx; a missing file, none.
	BSurface * const flag10 = AddPicture("c10_flag.pcx", 99);
	Check("side icon 10 without the library: none", GDlgSupp::SideIcon(10) == nullptr);
	Library::Select(Library::Id::Alpha1);
	Check("alpha1 side icon 10: c10_flag.pcx", GDlgSupp::SideIcon(10) == flag10);
	Check("alpha1 side icon 77, no file: none", GDlgSupp::SideIcon(77) == nullptr);
	Library::Clear();

	// UpdateSideIcon: row 2's side combo is 0x513, its icon 0x6DC.
	MakeCombo(0x513, {-2, 4, 12});
	combos[0x513].Selected = 1;
	GDlgSupp::UpdateSideIcon(Dialog, 2);
	Check("side icon row 2: Britain", icon2.ControlImage == pictures["gbri.pcx"] && icon2.StaticDrawMode == 2);
	combos[0x513].Selected = 2; // 12 is outside -3..9: no mode gives -2
	SessionClass::Instance.MPGameMode = nullptr;
	GDlgSupp::UpdateSideIcon(Dialog, 2);
	Check("side icon row 2: out of range, no mode: random", icon2.ControlImage == pictures["rani.pcx"]);
	static Mode mode;
	mode.Slot10 = 7;
	SessionClass::Instance.MPGameMode = &mode;
	GDlgSupp::UpdateSideIcon(Dialog, 2);
	Check("side icon row 2: out of range: the mode's slot 10", icon2.ControlImage == pictures["lati.pcx"]);

	// SelectSide: the item with data 4 selected (hidden meanwhile), then the
	// icon of 0x513's row.
	combos[0x513].Visible = true;
	combos[0x513].Hides = 0;
	GDlgSupp::SelectSide(Dialog, 0x513, 4);
	Check("select side: item 1", combos[0x513].Selected == 1 && combos[0x513].Hides == 1 && combos[0x513].Visible);
	Check("select side: the icon follows", icon2.ControlImage == pictures["gbri.pcx"]);
	combos[0x513].Visible = false;
	GDlgSupp::SelectSide(Dialog, 0x513, -2);
	Check("select side: a hidden combo stays hidden", combos[0x513].Selected == 0 && !combos[0x513].Visible
		&& icon2.ControlImage == pictures["rani.pcx"]);

	// SelectPlayerSide: Side 3, Side2 -1 -> 3; Side2 -3 -> -3.
	MakeCombo(0x513, {-2, -3, 3, 4});
	SessionClass::Instance.Side = 3;
	SessionClass::Instance.Side2 = -1;
	GDlgSupp::SelectPlayerSide(Dialog, 2);
	Check("player side: Side", combos[0x513].Selected == 2 && icon2.ControlImage == pictures["geri.pcx"]);
	SessionClass::Instance.Side2 = -3;
	GDlgSupp::SelectPlayerSide(Dialog, 2);
	Check("player side: Side2 observer", combos[0x513].Selected == 1 && icon2.ControlImage == pictures["obsi.pcx"]);
	SessionClass::Instance.Side2 = -2;
	GDlgSupp::SelectPlayerSide(Dialog, 2);
	Check("player side: Side2 random", combos[0x513].Selected == 0 && icon2.ControlImage == pictures["rani.pcx"]);
	SessionClass::Instance.MPGameMode = nullptr;

	dict.Table = nullptr;
	dict.Count = 0;
	dict.TableSize = 0;
	dict.TableBits = 0;
	dict.HashFunction = nullptr;
}

NodeNameType observerNode{};   // SpectatorFlag 0xFFFFFFFF
NodeNameType playerNode{};     // a player
NodeNameType placeholderNode{}; // the open observer slot

void SetRows()
{
	for (NodeNameType *& node : SessionClass::Instance.PlayerRowNodes) {
		node = &playerNode;
	}
	observerNode.SpectatorFlag = 0xFFFFFFFFu;
	playerNode.SpectatorFlag = 0;
	placeholderNode.SpectatorFlag = 0;
	NodeNameType::OpenObserverSlot = &placeholderNode;
	SessionClass::Instance.PlayerRowNodes[1] = &observerNode;
	SessionClass::Instance.PlayerRowNodes[3] = &placeholderNode;
}

void TestSideCombos()
{
	SetRows();
	HouseTypeClass::Array.Clear();
	// The name combos FillSideCombos asks are the controls 0 to 7: control
	// 5 holds the placeholder's address, so row 5 gets the observer combo.
	for (int id = 0; id < 8; ++id) {
		MakeCombo(id, {0});
		combos[id].Selected = 0;
	}
	combos[5].Items[0].Data = static_cast<std::intptr_t>(reinterpret_cast<std::uintptr_t>(&placeholderNode));
	GDlgSupp::FillSideCombos(Dialog);
	Check("side combos: row 5 observer", DataOf(0x51F) == std::vector<std::intptr_t>{-3}
		&& Narrow(combos[0x51F].Items[0].Text) == Missing("GUI:Observer"));
	Check("side combos: row 0 random only (no countries)", DataOf(0x6A1) == std::vector<std::intptr_t>{-2}
		&& Narrow(combos[0x6A1].Items[0].Text) == Missing("GUI:RandomEx"));
	Check("side combos: row 3 is not an observer here", DataOf(0x51E) == std::vector<std::intptr_t>{-2});
	NodeNameType::OpenObserverSlot = nullptr;
	combos[5].Items[0].Data = 0;
	GDlgSupp::FillSideCombos(Dialog);
	Check("side combos: a null placeholder matches nothing", DataOf(0x51F) == std::vector<std::intptr_t>{-2});
}

std::vector<int> ColorOwners()
{
	std::vector<int> out;
	for (GDlgSupp::Choice const & choice : GDlgSupp::ColorChoices) {
		out.push_back(choice.Owner);
	}
	return out;
}

std::vector<int> StartOwners()
{
	std::vector<int> out;
	for (GDlgSupp::Choice const & choice : GDlgSupp::StartChoices) {
		out.push_back(choice.Owner);
	}
	return out;
}

void TestColorCombos()
{
	SetRows();
	GDlgSupp::InitColorChoices();
	// Campaign mode: every row a plain colour combo of random + 8 colours.
	SessionClass::Instance.GameMode = 0;
	GDlgSupp::FillColorCombos(Dialog);
	Check("colour combos: row 1 plain off the network", combos[0x522].Items.size() == 9);
	SessionClass::Instance.GameMode = 3;
	GDlgSupp::FillColorCombos(Dialog);
	Check("colour combos: observer row random only", DataOf(0x522) == std::vector<std::intptr_t>{-2});
	Check("colour combos: placeholder row random only", DataOf(0x524) == std::vector<std::intptr_t>{-2});
	Check("colour combos: player row full", combos[0x6A2].Items.size() == 9 && combos[0x528].Items.size() == 9);

	// SelectColor on row 2 (0x523): colour 4 taken by the row.
	combos[0x523].Visible = true;
	combos[0x523].Hides = 0;
	GDlgSupp::SelectColor(Dialog, 0x523, 4);
	Check("select colour: held by row 2", ColorOwners() == std::vector<int>{-1, -1, -1, -1, 2, -1, -1, -1, -1});
	Check("select colour: refilled, the row's own selected", combos[0x523].Selected == 5
		&& DataOf(0x523)[5] == 4 && combos[0x523].Visible);
	Check("select colour: gone from another row", combos[0x6A2].Items.size() == 8);
	// A second choice frees the first.
	GDlgSupp::SelectColor(Dialog, 0x523, 6);
	Check("select colour: the old one freed", ColorOwners() == std::vector<int>{-1, -1, -1, -1, -1, -1, 2, -1, -1});
	// Random (-2) frees and holds nothing.
	GDlgSupp::SelectColor(Dialog, 0x523, -2);
	Check("select colour: random holds nothing", ColorOwners() == std::vector<int>(9, -1));
	Check("select colour: random selected", combos[0x523].Selected == 0);

	// SelectPlayerColor: Color 1 (Color2 -1) on row 0.
	SessionClass::Instance.Color = 1;
	SessionClass::Instance.Color2 = -1;
	GDlgSupp::SelectPlayerColor(Dialog, 0);
	Check("player colour: Color", GDlgSupp::ColorChoices[1].Owner == 0);
	SessionClass::Instance.Color2 = -2;
	GDlgSupp::SelectPlayerColor(Dialog, 0);
	Check("player colour: Color2 random frees", GDlgSupp::ColorChoices[1].Owner == -1);
	// Row 1 is an observer but not the placeholder: the AND test fails,
	// so the session's colour is looked for (and the observer's combo has
	// only random).
	SessionClass::Instance.Color2 = -1;
	SessionClass::Instance.Color = 2;
	GDlgSupp::SelectPlayerColor(Dialog, 1);
	Check("player colour: an observer row finds no colour 2", ColorOwners() == std::vector<int>(9, -1));
	// The placeholder with the observer flag: colour 8 (the combo was
	// refilled with random only, so 8 is not found either).
	placeholderNode.SpectatorFlag = 0xFFFFFFFFu;
	MakeCombo(0x524, {-2, 8});
	GDlgSupp::SelectPlayerColor(Dialog, 3);
	Check("player colour: the observer placeholder takes 8", GDlgSupp::ColorChoices[8].Owner == 3);
	placeholderNode.SpectatorFlag = 0;

	// TakeSelectedColor: row 7 (0x528) has item 3 (colour 2) selected.
	GDlgSupp::InitColorChoices();
	GDlgSupp::ColorChoices[5].Owner = 7;
	MakeCombo(0x528, {-2, 0, 1, 2});
	combos[0x528].Selected = 3;
	GDlgSupp::TakeSelectedColor(Dialog, 0x528);
	Check("take colour: 2 held, 5 freed", ColorOwners() == std::vector<int>{-1, -1, 7, -1, -1, -1, -1, -1, -1});
	if constexpr (Fixes::Enabled) {
		// FIX GDlgTakeChoiceBound: nothing selected in row 0's (refilled)
		// combo: CB_ERR is not written anywhere (the executable writes
		// before the table).
		combos[0x6A2].Selected = -1;
		GDlgSupp::TakeSelectedColor(Dialog, 0x6A2);
		Check("take colour: nothing selected writes nothing", ColorOwners() == std::vector<int>{-1, -1, 7, -1, -1, -1, -1, -1, -1});
	}
	SessionClass::Instance.GameMode = 0;
}

void TestStartCombos()
{
	SetRows();
	GDlgSupp::InitStartChoices();
	SessionClass::Instance.GameMode = 4;
	GDlgSupp::FillStartCombos(Dialog);
	Check("start combos: observer rows random only", DataOf(0x6A4) == std::vector<std::intptr_t>{-2}
		&& DataOf(0x6A6) == std::vector<std::intptr_t>{-2});
	Check("start combos: row 6 is 0x6AA", combos[0x6AA].Items.size() == 9);
	GDlgSupp::SelectStart(Dialog, 0x6AA, 3);
	Check("select start: row 6 holds 3", StartOwners() == std::vector<int>{-1, -1, -1, 6, -1, -1, -1, -1, -1});
	GDlgSupp::SelectStart(Dialog, 0x6AA, 0);
	Check("select start: 3 freed", StartOwners() == std::vector<int>{6, -1, -1, -1, -1, -1, -1, -1, -1});
	// SelectPlayerStart: -2 normally, 8 for the observer placeholder.
	GDlgSupp::SelectPlayerStart(Dialog, 6);
	Check("player start: random", StartOwners() == std::vector<int>(9, -1) && combos[0x6AA].Selected == 0);
	placeholderNode.SpectatorFlag = 0xFFFFFFFFu;
	MakeCombo(0x6A6, {-2, 8});
	GDlgSupp::SelectPlayerStart(Dialog, 3);
	Check("player start: observer 8", GDlgSupp::StartChoices[8].Owner == 3);
	placeholderNode.SpectatorFlag = 0;
	// TakeSelectedStart on row 7 (0x6AB).
	MakeCombo(0x6AB, {-2, 1, 2});
	combos[0x6AB].Selected = 2;
	GDlgSupp::TakeSelectedStart(Dialog, 0x6AB);
	Check("take start: 2 held by row 7", GDlgSupp::StartChoices[2].Owner == 7);
	SessionClass::Instance.GameMode = 0;
}

void TestTeamCombos()
{
	SetRows();
	GDlgSupp::InitTeamChoices();
	for (GDlgSupp::Choice & choice : GDlgSupp::TeamChoices) {
		choice.Owner = -1;
	}
	// Off the network the chosen mode decides about "none".
	MPGameModeClass::ModeList()->Clear();
	static Mode mode;
	mode.MPModeIndex = 2;
	mode.Slot11 = -2;
	MPGameModeClass::ModeList()->AddItem(&mode);
	SessionClass::Instance.GameMode = 5;
	MakeCombo(0x76D, {}, true);
	GDlgSupp::FillTeamCombo(Dialog, 0x76D);
	Check("team combo: none then A..D", DataOf(0x76D) == std::vector<std::intptr_t>{-2, 0, 1, 2, 3});
	Check("team combo: the texts", Narrow(combos[0x76D].Items[0].Text) == Missing("GUI:NoneAsSymbols")
		&& Narrow(combos[0x76D].Items[1].Text) == Missing("LETTER_A")
		&& Narrow(combos[0x76D].Items[4].Text) == Missing("LETTER_D"));
	Check("team combo: first selected, shown", combos[0x76D].Selected == 0 && combos[0x76D].Visible);
	mode.Slot11 = 0;
	GDlgSupp::FillTeamCombo(Dialog, 0x76D);
	Check("team combo: a mode with teams has no none", DataOf(0x76D) == std::vector<std::intptr_t>{0, 1, 2, 3});
	// On the network the session's mode decides; none without one.
	SessionClass::Instance.GameMode = 3;
	SessionClass::Instance.MPGameMode = nullptr;
	GDlgSupp::FillTeamCombo(Dialog, 0x76D);
	Check("team combo: no session mode, no none", DataOf(0x76D) == std::vector<std::intptr_t>{0, 1, 2, 3});
	mode.Slot11 = -1;
	SessionClass::Instance.MPGameMode = &mode;
	GDlgSupp::FillTeamCombo(Dialog, 0x76D);
	Check("team combo: the session's mode", DataOf(0x76D) == std::vector<std::intptr_t>{-2, 0, 1, 2, 3});
	// A team-locked internet game hides the combo and 0x794.
	SessionClass::Instance.GameMode = 4;
	WOL::GameFlags = 0x100;
	combos[0x794].Visible = true;
	GDlgSupp::FillTeamCombo(Dialog, 0x76D);
	Check("team combo: locked hides both", !combos[0x76D].Visible && !combos[0x794].Visible);
	WOL::GameFlags = 0;

	// FillTeamCombos: observer rows get none only.
	SessionClass::Instance.GameMode = 3;
	GDlgSupp::FillTeamCombos(Dialog);
	Check("team combos: observer row", DataOf(0x76E) == std::vector<std::intptr_t>{-2}
		&& Narrow(combos[0x76E].Items[0].Text) == Missing("GUI:NoneAsSymbols"));
	Check("team combos: player row", DataOf(0x774) == std::vector<std::intptr_t>{-2, 0, 1, 2, 3});

	// SelectTeam: team 2 on row 7 marks the choice; the old one stays.
	GDlgSupp::TeamChoices[0].Owner = 7;
	combos[0x774].Visible = true;
	GDlgSupp::SelectTeam(Dialog, 0x774, 2);
	Check("select team: held, the old one kept", GDlgSupp::TeamChoices[2].Owner == 7
		&& GDlgSupp::TeamChoices[0].Owner == 7 && combos[0x774].Selected == 3 && combos[0x774].Visible);
	GDlgSupp::SelectTeam(Dialog, 0x774, -2);
	Check("select team: none marks nothing", combos[0x774].Selected == 0 && GDlgSupp::TeamChoices[4].Owner == -1);
	// SelectPlayerTeam: -1 (not in the combo: nothing selected changes).
	combos[0x774].Selected = 2;
	GDlgSupp::SelectPlayerTeam(Dialog, 7);
	Check("player team: -1 is not found", combos[0x774].Selected == 2);
	placeholderNode.SpectatorFlag = 0xFFFFFFFFu;
	MakeCombo(0x770, {-2, 4});
	GDlgSupp::SelectPlayerTeam(Dialog, 3);
	Check("player team: observer 4", combos[0x770].Selected == 1 && GDlgSupp::TeamChoices[4].Owner == 3);
	placeholderNode.SpectatorFlag = 0;
	// Locked: the combo stays hidden.
	SessionClass::Instance.GameMode = 4;
	WOL::GameFlags = 0x100;
	combos[0x774].Visible = true;
	combos[0x794].Visible = true;
	GDlgSupp::SelectTeam(Dialog, 0x774, 1);
	Check("select team: locked hides", !combos[0x774].Visible && !combos[0x794].Visible);
	WOL::GameFlags = 0;
	SessionClass::Instance.GameMode = 0;
	SessionClass::Instance.MPGameMode = nullptr;
	MPGameModeClass::ModeList()->Clear();
}

std::vector<std::string> probed;
std::vector<char> cdLetters;

unsigned DriveType(char const * root)
{
	probed.push_back(root);
	for (char letter : cdLetters) {
		if (root[0] == letter) {
			return 5;
		}
	}
	return 3;
}

void TestCDDrives()
{
	// The static instance was made with no handler: the host's CD drives
	// (none natively; under Wine the system answers).
	Check("cd: the instance found the host's", W31HoldsHostCDDrives(CDDriveManagerClass::Instance));
	Platform::DriveTypeHandler = &DriveType;
	cdLetters = {'e', 'x'};
	probed.clear();
	CDDriveManagerClass two;
	Check("cd: two drives", two.Count == 2 && two.Drives[0] == 4 && two.Drives[1] == 23 && two.Drives[2] == -1);
	Check("cd: c to z probed", probed.size() == 24 && probed.front() == "c:\\" && probed.back() == "z:\\");
	cdLetters = {'b'};
	probed.clear();
	CDDriveManagerClass floppyOnly;
	Check("cd: then a and b", floppyOnly.Count == 1 && floppyOnly.Drives[0] == 1 && probed.size() == 26
		&& probed[24] == "a:\\");
	cdLetters = {};
	CDDriveManagerClass none;
	Check("cd: none", none.Count == 0 && none.unknown_6C == 0);
	Platform::DriveTypeHandler = nullptr;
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
	Platform::InvalidateRectHandler = InvalidateHandler;

	std::map<std::string, BSurface *> pictures;
	TestPCX(pictures);
	TestHelpers();
	TestStaticPCX(pictures);
	TestSideCombos();
	TestColorCombos();
	TestStartCombos();
	TestTeamCombos();
	TestCDDrives();

	for (PictureDict::Node * node : PictureNodes) {
		delete node->Value.Surface;
		delete node;
	}
	// No table and no size: what PCX's destructor (at exit) can run on.
	PCX::Instance.Pictures.Table = nullptr;
	PCX::Instance.Pictures.Count = 0;
	PCX::Instance.Pictures.TableSize = 0;
	NodeNameType::OpenObserverSlot = nullptr;
	for (NodeNameType *& node : SessionClass::Instance.PlayerRowNodes) {
		node = nullptr;
	}
	Platform::DialogItemHandler = nullptr;
	Platform::ShowWindowHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	Platform::InvalidateRectHandler = nullptr;
	StringTable::Unload();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w14d_gdlgsupp: all passed\n");
	return 0;
}
