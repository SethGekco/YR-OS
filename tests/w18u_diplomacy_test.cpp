// The diplomacy dialog's rows (wave 18b, upper range):
// RadarClass::Refresh_Diplomacy_Row (0x658330), RadarClass::
// Refresh_Diplomacy_Dialog (0x658640) and the owner-draw message 0x4E6
// (OwnerDraw::SendFlag4E6, 0x603DD0).
//
// Expected values by hand from the disassembly. The dialog's controls are
// handles made from their ids (WindowOf); the Win32 stand-ins record what
// each control is sent (the text of message 0x4B2 copied), shown and
// enabled. The flags are seen through the owner-draw dictionary (a static
// control's ControlImage, as tests/w14d_gdlgsupp_test.cpp sets it up) and
// the PCX cache's pictures. The colours come from schemes whose base
// colours are simple HSV values: hue 0 at full saturation and value is
// pure red (COLORREF 0x0000FF), hue 85 pure green (0x00FF00), and no
// saturation a grey of the value.
// VERIFIES 0x658330
// VERIFIES 0x658640
// VERIFIES 0x603DD0
#include "convert/colorscheme.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "radar/radarclass.h"
#include "runtime/dictionary.h"
#include "runtime/wstring.h"
#include "session/sessionclass.h"
#include "ui/ownerdraw.h"
#include "ui/pcx.h"

#include <cstdint>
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

// A control's handle: its id moved up (id -1 included).
void * WindowOf(int id)
{
	return reinterpret_cast<void *>(static_cast<std::intptr_t>(0x100000 + id));
}

int Dialog = 0;

struct Sent
{
	void * Window;
	unsigned Message;
	std::uintptr_t WParam;
	std::intptr_t LParam;
	std::u16string Text; // message 0x4B2's
};

std::vector<int> asked; // the ids asked of the dialog
bool otherDialog = false;
std::vector<Sent> sent;
std::vector<std::pair<void *, int>> shown;
std::vector<std::pair<void *, int>> enabled;

void * ItemHandler(void * dialog, int id)
{
	otherDialog = otherDialog || dialog != &Dialog;
	asked.push_back(id);
	return WindowOf(id);
}

std::intptr_t SendHandler(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	Sent entry{window, message, wParam, lParam, {}};
	if (message == 0x4B2) {
		entry.Text = reinterpret_cast<WideChar const *>(lParam);
	}
	sent.push_back(entry);
	return 0;
}

int ShowHandler(void * window, int command)
{
	shown.push_back({window, command});
	return 0;
}

int EnableHandler(void * window, int enable)
{
	enabled.push_back({window, enable});
	return 0;
}

void Clear()
{
	asked.clear();
	otherDialog = false;
	sent.clear();
	shown.clear();
	enabled.clear();
}

// The last text control `id` was given, "?" without one.
std::u16string TextOf(int id)
{
	std::u16string text = u"?";
	for (Sent const & entry : sent) {
		if (entry.Window == WindowOf(id) && entry.Message == 0x4B2) {
			text = entry.Text;
		}
	}
	return text;
}

// The last colour control `id` was given, -1 without one.
std::intptr_t ColourOf(int id)
{
	std::intptr_t colour = -1;
	for (Sent const & entry : sent) {
		if (entry.Window == WindowOf(id) && entry.Message == 0x498) {
			colour = entry.LParam;
		}
	}
	return colour;
}

// Control `id`'s messages of kind `message` as (wParam, lParam) pairs.
std::vector<std::pair<std::uintptr_t, std::intptr_t>> MessagesTo(int id, unsigned message)
{
	std::vector<std::pair<std::uintptr_t, std::intptr_t>> found;
	for (Sent const & entry : sent) {
		if (entry.Window == WindowOf(id) && entry.Message == message) {
			found.push_back({entry.WParam, entry.LParam});
		}
	}
	return found;
}

using Pair = std::pair<std::uintptr_t, std::intptr_t>;
using Pairs = std::vector<Pair>;

bool Asked(int id)
{
	for (int each : asked) {
		if (each == id) {
			return true;
		}
	}
	return false;
}

bool Has(std::vector<std::pair<void *, int>> const & list, int id, int value)
{
	for (auto const & entry : list) {
		if (entry.first == WindowOf(id) && entry.second == value) {
			return true;
		}
	}
	return false;
}

// --- the owner-draw dictionary and the PCX cache (as w14d_gdlgsupp_test) ---

using DialogDict = Dictionary<void *, OwnerDrawDialogElement>;
DialogDict::Node DialogNodes[8];
DialogDict::Node * DialogBuckets[2];
int DialogNodesUsed = 0;

unsigned HashWindow(void * const & window)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(window));
}

OwnerDrawDialogElement & AddFlag(int id)
{
	DialogDict::Node & node = DialogNodes[DialogNodesUsed++];
	node.Key = WindowOf(id);
	unsigned const bucket = HashWindow(node.Key) & 1u;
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

// --- the houses -------------------------------------------------------------

ColorScheme * Scheme(char const * name, unsigned char hue, unsigned char saturation, unsigned char value)
{
	ColorScheme * const scheme = new ColorScheme; // kept; lists itself in Array
	scheme->ID = static_cast<char *>(std::malloc(std::strlen(name) + 1));
	std::strcpy(scheme->ID, name);
	scheme->ShadeCount = 1;
	scheme->BaseColor = ColorStruct{hue, saturation, value};
	return scheme;
}

void Name(HouseClass & house, char16_t const * name)
{
	for (int i = 0;; ++i) {
		house.UIName[i] = name[i];
		if (name[i] == 0) {
			break;
		}
	}
}

int IndexOf(ColorScheme const * scheme)
{
	return ColorScheme::Array.FindItemIndex(const_cast<ColorScheme *>(scheme));
}

struct Scene
{
	Scene()
	{
		usa.Multiplay = true;
		usa.TypeIndex = 0;
		japan.Multiplay = true;
		japan.TypeIndex = 1;
		passive.Multiplay = true;
		passive.MultiplayPassive = true;
		plain.Multiplay = false;
		red = Scheme("Red", 0, 255, 255);
		green = Scheme("Green", 85, 255, 255);
		Scheme("Grey", 0, 0, 100);
		Scheme("LightGrey", 0, 0, 192);
		Scheme("Grey", 0, 0, 50)->ShadeCount = 53; // another shade count: not taken

		HouseClass * const all[6] = {&ann, &bob, &pass, &cy, &obs, &odd};
		for (int i = 0; i < 6; ++i) {
			all[i]->ArrayIndex = i;
			all[i]->Type = &usa;
			all[i]->ColorSchemeIndex = IndexOf(red);
			items[i] = all[i];
		}
		items[6] = nullptr;
		Name(ann, u"Ann");
		Name(bob, u"Bob");
		Name(cy, u"Cy");
		Name(obs, u"Obs");
		Name(odd, u"Odd");
		bob.Type = &japan;
		bob.ColorSchemeIndex = IndexOf(green);
		pass.Type = &passive;
		odd.Type = &plain;
		// Bob (the player) is allied with Ann, not she with him; Cy with
		// Bob, not he with Cy.
		bob.Allies = 1u << 0;
		cy.Allies = 1u << 1;
		cy.Defeated = true;
		cy.IsGiverUpper = true;
		// Ann's kills: 3 + 4 units, 5 + 6 buildings; the totals between the
		// lists are not counted.
		ann.KilledUnitsOfHouses[0] = 3;
		ann.KilledUnitsOfHouses[19] = 4;
		ann.TotalKilledUnits = 1000;
		ann.KilledBuildingsOfHouses[0] = 5;
		ann.KilledBuildingsOfHouses[19] = 6;
		ann.TotalKilledBuildings = 2000;
		bob.KilledUnitsOfHouses[7] = 42;
	}

	void Install()
	{
		HouseClass::ArrayItems = items;
		HouseClass::ArrayCount = 7;
		HouseClass::CurrentPlayer = &bob;
		HouseClass::Observer = &obs;
		SessionClass::Instance.GameMode = 3; // the player's house is CurrentPlayer
		SessionClass::Instance.MultiplayerObserver = 0;
	}

	// Kept: the type destructor tells the rules (RulesClass::Instance).
	HouseTypeClass & usa = *new HouseTypeClass;
	HouseTypeClass & japan = *new HouseTypeClass;
	HouseTypeClass & passive = *new HouseTypeClass;
	HouseTypeClass & plain = *new HouseTypeClass;
	ColorScheme * red = nullptr;
	ColorScheme * green = nullptr;
	HouseClass & ann = *new HouseClass; // kept: the executable's houses live on
	HouseClass & bob = *new HouseClass;
	HouseClass & pass = *new HouseClass;
	HouseClass & cy = *new HouseClass;
	HouseClass & obs = *new HouseClass;
	HouseClass & odd = *new HouseClass;
	HouseClass & stranger = *new HouseClass; // in no list
	HouseClass * items[7] = {};
};

constexpr std::intptr_t Red = 0x0000FF;
constexpr std::intptr_t Green = 0x00FF00;
constexpr std::intptr_t Grey = 0x646464;
constexpr std::intptr_t LightGrey = 0xC0C0C0;

void TestFlag()
{
	Clear();
	OwnerDraw::SendFlag4E6(WindowOf(0x6CF), true);
	OwnerDraw::SendFlag4E6(WindowOf(0x6D0), false);
	Check("4E6: the flag as lParam", sent.size() == 2 && MessagesTo(0x6CF, 0x4E6) == Pairs{Pair{0, 1}}
		&& MessagesTo(0x6D0, 0x4E6) == Pairs{Pair{0, 0}});
}

void TestRows(Scene & s, BSurface * usai, BSurface * japi, BSurface * obsi)
{
	s.Install();
	RadarClass & radar = RadarClass::Instance;

	// No house: both texts emptied, nothing else.
	Clear();
	radar.Refresh_Diplomacy_Row(&Dialog, 2, nullptr);
	Check("none: the two texts emptied", asked == std::vector<int>({0x413, 0x41B}) && sent.size() == 2
		&& TextOf(0x413).empty() && TextOf(0x41B).empty() && !otherDialog);
	// Not a multiplayer country: the same.
	Clear();
	radar.Refresh_Diplomacy_Row(&Dialog, 5, &s.odd);
	Check("no multiplayer country: emptied", asked == std::vector<int>({0x416, 0x41E}) && sent.size() == 2
		&& TextOf(0x416).empty() && TextOf(0x41E).empty());

	// Ann on row 1: her name and kills in red, her flag, the player
	// allied with her (checked), she not with him (0x4E6 with 0); the
	// second box untouched.
	OwnerDrawDialogElement & flag1 = AddFlag(0x6DB);
	Clear();
	radar.Refresh_Diplomacy_Row(&Dialog, 1, &s.ann);
	Check("ann: the controls asked in order", asked == std::vector<int>({0x412, 0x6DB, 0x6CF, 0x41A}));
	Check("ann: the name in red", TextOf(0x412) == u"Ann" && ColourOf(0x412) == Red);
	Check("ann: colour before text", sent.size() >= 2 && sent[0].Message == 0x498 && sent[1].Message == 0x4B2);
	Check("ann: the kills of both lists, not the totals", TextOf(0x41A) == u"18" && ColourOf(0x41A) == Red);
	Check("ann: her flag", flag1.ControlImage == usai && flag1.StaticDrawMode == 2);
	Check("ann: checked, then 0x4E6 not allied back", MessagesTo(0x6CF, 0xF1) == Pairs{Pair{1, 0}}
		&& MessagesTo(0x6CF, 0x4E6) == Pairs{Pair{0, 0}});
	Check("ann: nothing hidden or disabled", shown.empty() && enabled.empty());

	// Cy on row 3: defeated (grey, the box hidden, 0x4E6 still sent:
	// allied with the player) and gone (the second box hidden).
	OwnerDrawDialogElement & flag3 = AddFlag(0x6DD);
	Clear();
	radar.Refresh_Diplomacy_Row(&Dialog, 3, &s.cy);
	Check("cy: grey", TextOf(0x414) == u"Cy" && ColourOf(0x414) == Grey && ColourOf(0x41C) == Grey
		&& TextOf(0x41C) == u"0");
	Check("cy: the alliance box hidden, not checked", Has(shown, 0x6D1, 0) && MessagesTo(0x6D1, 0xF1).empty()
		&& MessagesTo(0x6D1, 0x4E6) == Pairs{Pair{0, 1}});
	Check("cy: the second box hidden", Has(shown, 0x6D8, 0) && shown.size() == 2 && enabled.empty());
	Check("cy: his flag", flag3.ControlImage == usai);

	// The observer on row 4: light grey, the observer's flag.
	OwnerDrawDialogElement & flag4 = AddFlag(0x6DE);
	Clear();
	radar.Refresh_Diplomacy_Row(&Dialog, 4, &s.obs);
	Check("observer: light grey", TextOf(0x415) == u"Obs" && ColourOf(0x415) == LightGrey);
	Check("observer: the observer's flag", flag4.ControlImage == obsi);
	Check("observer: not allied either way", MessagesTo(0x6D2, 0xF1) == Pairs{Pair{0, 0}}
		&& MessagesTo(0x6D2, 0x4E6) == Pairs{Pair{0, 0}});

	// A multiplayer observer at this computer: the alliance box disabled
	// (and still checked), the second box checked and disabled; row 0 has
	// neither alliance box nor second box, but id -1 is asked for the
	// second.
	SessionClass::Instance.MultiplayerObserver = 1;
	Clear();
	radar.Refresh_Diplomacy_Row(&Dialog, 2, &s.ann);
	Check("observing: the alliance box disabled", Has(enabled, 0x6D0, 0) && MessagesTo(0x6D0, 0xF1) == Pairs{Pair{1, 0}});
	Check("observing: the second box checked and disabled", MessagesTo(0x6D7, 0xF1) == Pairs{Pair{1, 0}}
		&& Has(enabled, 0x6D7, 0) && enabled.size() == 2);
	Clear();
	radar.Refresh_Diplomacy_Row(&Dialog, 0, &s.bob);
	Check("observing, row 0: id -1 for the second box", Asked(-1) && !Asked(0x6D6) && MessagesTo(-1, 0xF1) == Pairs{Pair{1, 0}}
		&& Has(enabled, -1, 0) && enabled.size() == 1);
	Check("row 0: the player in green, his flag", TextOf(0x411) == u"Bob" && ColourOf(0x411) == Green
		&& TextOf(0x419) == u"42");
	SessionClass::Instance.MultiplayerObserver = 0;
	(void)japi;
}

void TestDialog(Scene & s, BSurface * usai, BSurface * japi)
{
	s.Install();
	RadarClass & radar = RadarClass::Instance;
	OwnerDrawDialogElement & flag0 = AddFlag(0x6DA);
	OwnerDrawDialogElement & flag2 = AddFlag(0x6DC);
	flag2.ControlImage = nullptr;

	// Every house on the row of its index but the passive one (row 2) and
	// the empty slot; then Bob (house 1, the player's) on row 0 and Ann on
	// row 1.
	Clear();
	radar.Refresh_Diplomacy_Dialog(&Dialog);
	std::vector<int> names;
	for (int id : asked) {
		if (id >= 0x411 && id <= 0x418) {
			names.push_back(id);
		}
	}
	Check("dialog: the rows in order, then the swap", names == std::vector<int>({0x411, 0x412, 0x414, 0x415, 0x416, 0x411, 0x412}));
	Check("dialog: row 2 untouched", !Asked(0x413) && !Asked(0x41B) && !Asked(0x6DC) && flag2.ControlImage == nullptr);
	Check("dialog: the player on row 0", TextOf(0x411) == u"Bob" && ColourOf(0x411) == Green && flag0.ControlImage == japi);
	Check("dialog: the first house on the player's row", TextOf(0x412) == u"Ann" && ColourOf(0x412) == Red
		&& TextOf(0x41A) == u"18");
	Check("dialog: the others", TextOf(0x414) == u"Cy" && TextOf(0x415) == u"Obs" && TextOf(0x416).empty());
	// Row 1's alliance box: Bob himself first (allied with himself both
	// ways), then Ann.
	Check("dialog: row 1's box", MessagesTo(0x6CF, 0xF1) == Pairs({Pair{1, 0}, Pair{1, 0}})
		&& MessagesTo(0x6CF, 0x4E6) == Pairs({Pair{0, 1}, Pair{0, 0}}));

	// The player's house first: row 0 is drawn three times with it.
	HouseClass * const savedFirst = s.items[0];
	s.items[0] = &s.bob;
	s.items[1] = &s.ann;
	Clear();
	radar.Refresh_Diplomacy_Dialog(&Dialog);
	names.clear();
	for (int id : asked) {
		if (id >= 0x411 && id <= 0x418) {
			names.push_back(id);
		}
	}
	Check("player first: row 0 again twice", names == std::vector<int>({0x411, 0x412, 0x414, 0x415, 0x416, 0x411, 0x411})
		&& TextOf(0x411) == u"Bob" && TextOf(0x412) == u"Ann");
	s.items[0] = savedFirst;
	s.items[1] = &s.bob;

	// No house of the player's (the executable reads before the list):
	// the rows only, no swap.
	HouseClass::CurrentPlayer = &s.stranger;
	Clear();
	radar.Refresh_Diplomacy_Dialog(&Dialog);
	names.clear();
	for (int id : asked) {
		if (id >= 0x411 && id <= 0x418) {
			names.push_back(id);
		}
	}
	Check("no player: the rows, no swap", names == std::vector<int>({0x411, 0x412, 0x414, 0x415, 0x416})
		&& TextOf(0x411) == u"Ann" && TextOf(0x412) == u"Bob");
	HouseClass::CurrentPlayer = &s.bob;

	// No houses at all: nothing.
	HouseClass::ArrayCount = 0;
	Clear();
	radar.Refresh_Diplomacy_Dialog(&Dialog);
	Check("no houses: nothing asked", asked.empty() && sent.empty());
	(void)usai;
}

} // namespace

int main()
{
	Platform::DialogItemHandler = ItemHandler;
	Platform::SendMessageHandler = SendHandler;
	Platform::ShowWindowHandler = ShowHandler;
	Platform::EnableWindowHandler = EnableHandler;
	Platform::InvalidateRectHandler = [](void *, void const *, int) { return 1; };

	DialogDict & dialogs = OwnerDraw::Dialogs;
	dialogs.Table = DialogBuckets;
	dialogs.TableSize = 2;
	dialogs.TableBits = 1;
	dialogs.HashFunction = &HashWindow;
	PictureDict & pictures = PCX::Instance.Pictures;
	pictures.Table = PictureBuckets;
	pictures.TableSize = 4;
	pictures.TableBits = 2;
	pictures.HashFunction = &HashName;
	BSurface * const usai = AddPicture("usai.pcx");
	BSurface * const japi = AddPicture("japi.pcx");
	BSurface * const obsi = AddPicture("obsi.pcx");

	static Scene scene;
	TestFlag();
	TestRows(scene, usai, japi, obsi);
	TestDialog(scene, usai, japi);

	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;
	HouseClass::CurrentPlayer = nullptr;
	HouseClass::Observer = nullptr;
	SessionClass::Instance.GameMode = 0;
	dialogs.Table = nullptr;
	dialogs.Count = 0;
	dialogs.TableSize = 0;
	dialogs.TableBits = 0;
	dialogs.HashFunction = nullptr;
	for (PictureDict::Node * node : PictureNodes) {
		delete node->Value.Surface;
		delete node;
	}
	pictures.Table = nullptr;
	pictures.Count = 0;
	pictures.TableSize = 0;
	pictures.TableBits = 0;
	pictures.HashFunction = nullptr;
	Platform::DialogItemHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	Platform::ShowWindowHandler = nullptr;
	Platform::EnableWindowHandler = nullptr;
	Platform::InvalidateRectHandler = nullptr;

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
