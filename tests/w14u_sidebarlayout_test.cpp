// The sidebar's layout (wave 14b, upper range): the view rectangle from the
// options' screen size, the side's layout, the sidebar's place, and the
// map's InitGUI chain (SidebarClass, PowerClass, RadarClass): gadget
// places, draw positions, sizes and the tips in a real tool tip manager;
// the SIDEGDI shapes come from a seeded MixFileClass cache. Expected
// values by hand from the disassembly (the arithmetic is in the comments).
// VERIFIES 0x72AD90
// VERIFIES 0x6A5090
// VERIFIES 0x6A5130
// VERIFIES 0x654320
// VERIFIES 0x6403A0
// VERIFIES 0x6ABD30
#include "display/displayclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "mix/mixfileclass.h"
#include "power/powerclass.h"
#include "radar/radarclass.h"
#include "runtime/crc.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "tactical/tacticalclass.h"
#include "ui/tooltipmanager.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Is(RectangleStruct const & rect, int x, int y, int width, int height)
{
	return rect.X == x && rect.Y == y && rect.Width == width && rect.Height == height;
}

bool At(GadgetClass const & gadget, int x, int y)
{
	return gadget.X == x && gadget.Y == y;
}

// The tip of `id`: its rectangle, text (null or equal) and last byte.
bool HasTip(ToolTipManager & tips, unsigned id, RectangleStruct const & bounds, char const * text, bool last)
{
	ToolTip tip;
	if (!tips.Find(id, &tip)) {
		return false;
	}
	bool const textOk = text == nullptr ? tip.Text == nullptr : tip.Text != nullptr && std::strcmp(tip.Text, text) == 0;
	return textOk && Is(tip.Bounds, bounds.X, bounds.Y, bounds.Width, bounds.Height) && tip.Unknown_18 == last;
}

RectangleStruct BoundsOf(GadgetClass const & gadget)
{
	return RectangleStruct{gadget.X, gadget.Y, gadget.Width, gadget.Height};
}

GameOptionsClass & options = GameOptionsClass::Instance;
ScenarioClass * scenario = nullptr; // main's

void TestScreenViewBounds()
{
	options.ScreenWidth = 800;
	options.ScreenHeight = 600;
	options.SidebarMode = false;
	Unsorted::ArmageddonMode = false;
	RectangleStruct rect{-1, -1, -1, -1};
	Check("screen view: answers its argument", TacticalClass::ScreenViewBounds(&rect) == &rect);
	// Sidebar on the left: 168 from the left, 800 - 168 wide, 600 - 32 high.
	Check("screen view: sidebar on the left", Is(rect, 168, 0, 632, 568));
	options.SidebarMode = true;
	TacticalClass::ScreenViewBounds(&rect);
	Check("screen view: sidebar on the right", Is(rect, 0, 0, 632, 568));
	options.SidebarMode = false;
	Unsorted::ArmageddonMode = true;
	TacticalClass::ScreenViewBounds(&rect);
	Check("screen view: Armageddon", Is(rect, 0, 0, 632, 568));
	Unsorted::ArmageddonMode = false;
}

void TestSideLayout()
{
	DSurface::SidebarBounds = RectangleStruct{640, 158, 168, 274};
	scenario->PlayerSideIndex = 0;
	SidebarClass::SetSideLayout();
	// 158 + 8, then + 31, then + 30.
	Check("side 0: rows", SidebarClass::RepairButtonY == 166 && SidebarClass::TabButtonY == 197
		&& SidebarClass::StripTop == 227);
	Check("side 0: spacings", SidebarClass::SellButtonOffset == 0x40 && SidebarClass::TabButtonSpacing == 0x1D
		&& SidebarClass::CameoColumnSpacing == 0x3F);
	for (int side : {1, 2}) {
		scenario->PlayerSideIndex = side;
		SidebarClass::StripTop = 0;
		SidebarClass::SetSideLayout();
		// 158 + 7, then + 32, then + 30.
		Check("side 1, 2: rows", SidebarClass::RepairButtonY == 165 && SidebarClass::TabButtonY == 197
			&& SidebarClass::StripTop == 227);
		Check("side 1, 2: spacings", SidebarClass::SellButtonOffset == 0x34 && SidebarClass::TabButtonSpacing == 0x20
			&& SidebarClass::CameoColumnSpacing == 0x40);
	}
}

void TestPlaceSidebar()
{
	SidebarClass & sidebar = TabClass::Instance;
	RectangleStruct & bounds = DSurface::SidebarBounds;
	SidebarClass::StripTop = 227;

	// From the screen, sidebar on the right, side 1: the view is 0, 0,
	// 632 x 568, so X 632, Y 0x9E, 168 wide, 568 + 32 + 0 - 158 = 442
	// high. Rows: (442 - 227 - 0x12 - 7 + 158) / 50 = 348 / 50 = 6.
	options.SidebarMode = true;
	scenario->PlayerSideIndex = 1;
	bounds = RectangleStruct{1, 2, 3, 4};
	sidebar.PlaceSidebar(true);
	Check("from the screen: the bounds", Is(bounds, 632, 158, 168, 442));
	Check("from the screen: the strip", SidebarClass::StripHeight == 300 && SidebarClass::CameoRowSpacing == 50
		&& SidebarClass::unknown_B0B514 == 50);
	// 227 + 7 + 300; side 1: 0x2D apart.
	Check("from the screen: the scroll buttons", SidebarClass::ScrollButtonY == 534
		&& SidebarClass::ScrollButtonSpacing == 0x2D && SidebarClass::ScrollButtonX == 632 + 0x27);
	Check("from the screen: the columns", SidebarClass::CameoX == 632 + 0x16 && SidebarClass::RepairButtonX == 632 + 0x21
		&& SidebarClass::TabButtonX == 632 + 0x14);

	// From the screen with the sidebar on the left: the view starts at 168,
	// so X is 168 + 632 = 800.
	options.SidebarMode = false;
	sidebar.PlaceSidebar(true);
	Check("from the screen, left: X past the view", Is(bounds, 800, 158, 168, 442));

	// Not from the screen, sidebar on the left: the bounds stay; side 0:
	// rows (442 - 227 - 0x1A - 7 + 158) / 50 = 340 / 50 = 6.
	scenario->PlayerSideIndex = 0;
	bounds = RectangleStruct{632, 158, 168, 442};
	sidebar.PlaceSidebar(false);
	Check("left: the bounds stay", Is(bounds, 632, 158, 168, 442));
	Check("left, side 0: strip and scroll buttons", SidebarClass::StripHeight == 300 && SidebarClass::ScrollButtonY == 534
		&& SidebarClass::ScrollButtonSpacing == 0x2E);
	Check("left, side 0: the columns", SidebarClass::CameoX == 632 + 0x16 && SidebarClass::ScrollButtonX == 632 + 0x27
		&& SidebarClass::RepairButtonX == 632 + 0x14 && SidebarClass::TabButtonX == 632 + 0x1A);

	// Not from the screen, sidebar on the right: beside ViewBounds, 0, 0,
	// 640 x 400: X 640, 400 + 32 + 0 - 158 = 274 high. Rows: (274 - 227 -
	// 0x1A - 7 + 158) / 50 = 172 / 50 = 3.
	options.SidebarMode = true;
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
	sidebar.PlaceSidebar(false);
	Check("right: beside the view", Is(bounds, 640, 158, 168, 274));
	Check("right: strip and scroll buttons", SidebarClass::StripHeight == 150 && SidebarClass::ScrollButtonY == 384);
}

void TestInitGUI()
{
	ToolTipManager tips{};
	ToolTipManager::GameInstance = &tips;
	BSurface sidebarSurface(168, 400);
	DSurface::Sidebar = &sidebarSurface;
	DisplayClass::InfoWindow = nullptr;
	SessionClass::Instance.GameMode = 0;

	// The layout of TestPlaceSidebar's last case, side 0: the sidebar at
	// 640, 158, 168 x 274 beside the view 0, 0, 640 x 400, with the
	// sidebar on the right.
	options.SidebarMode = true;
	scenario->PlayerSideIndex = 0;
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
	DSurface::SidebarBounds = RectangleStruct{640, 158, 168, 274};
	SidebarClass::SetSideLayout(); // rows 166 and 197, StripTop 227

	// The radar's buttons and gadget.
	ShapeButtonClass & diplomacy = InitialValues::g_b04978;
	ShapeButtonClass & optionsButton = InitialValues::g_b04910;
	RadarClass::DiplomacyButtonPlace = Point2D{10, 20};
	RadarClass::OptionsButtonPlace = Point2D{30, 40};
	diplomacy.Width = 20;
	diplomacy.Height = 10;
	optionsButton.Width = 22;
	optionsButton.Height = 12;
	RadarClass::Instance.unknown_11F0 = 5;
	RadarClass::Instance.unknown_11F4 = 6;
	RTacticalClass::Instance.Height = 120;
	RadarClass::Instance.unknown_bool_14DA = false;
	diplomacy.NeedsRedraw = false;
	RTacticalClass::Instance.NeedsRedraw = false;

	// The sidebar's buttons.
	for (int i = 0; i < 4; ++i) {
		SidebarClass::TabButtons[i].Width = 29;
		SidebarClass::TabButtons[i].Height = 20;
	}
	InitialValues::SidebarClass_ToggleRepairButton.Width = 30;
	InitialValues::SidebarClass_ToggleRepairButton.Height = 25;
	InitialValues::g_b07df8.Width = 31;
	InitialValues::g_b07df8.Height = 26;
	InitialValues::g_b0b328.Width = 40;
	InitialValues::g_b0b328.Height = 15;
	InitialValues::g_b0b408.Width = 41;
	InitialValues::g_b0b408.Height = 16;
	SBGadgetClass::Instance.NeedsRedraw = false;
	for (int strip = 0; strip < 4; ++strip) {
		SelectClass::Buttons[strip * 60 + 6].X = -1; // past the 3 rows: left alone
		SelectClass::Buttons[strip * 60 + 6].Y = -1;
	}

	// An old cameo tip past the visible slots and one of another id.
	ToolTip old;
	old.GadgetID = 1010;
	tips.Add(old);
	ToolTip other;
	other.GadgetID = 0x500;
	tips.Add(other);

	// The SIDEGDI shapes: three cached members.
	static char shapes[3];
	MixFileClass::CacheNode * const savedRoot = MixFileClass::CacheRoot;
	MixFileClass::CacheRoot = nullptr;
	MixFileClass::CacheNode nodes[3];
	char const * const names[3] = {"SIDEGDI1.SHP", "SIDEGDI2.SHP", "SIDEGDI3.SHP"};
	for (int i = 0; i < 3; ++i) {
		CRCEngine crc;
		nodes[i].ID = static_cast<int>(crc(names[i], static_cast<int>(std::strlen(names[i]))));
		nodes[i].Data = &shapes[i];
		MixFileClass::CacheInsert(&nodes[i], &MixFileClass::CacheRoot);
	}
	SidebarClass::GDIShapes[0] = nullptr;
	SidebarClass::GDIShapes[1] = nullptr;
	SidebarClass::GDIShapes[2] = nullptr;

	TabClass::Instance.InitGUI();

	Check("shapes loaded", SidebarClass::GDIShapes[0] == &shapes[0] && SidebarClass::GDIShapes[1] == &shapes[1]
		&& SidebarClass::GDIShapes[2] == &shapes[2]);
	// PlaceSidebar(false): beside the view; columns 640 + 0x14, 0x1A,
	// 0x16, 0x27; strip 150 high, scroll buttons at 227 + 7 + 150, 0x2E
	// apart.
	Check("placed", Is(DSurface::SidebarBounds, 640, 158, 168, 274) && SidebarClass::StripHeight == 150);

	// The radar (shift 640, the view's width).
	Check("radar: diplomacy button", At(diplomacy, 650, 20) && diplomacy.DrawPosition.X == -640 && diplomacy.NeedsRedraw);
	Check("radar: options button", At(optionsButton, 670, 40) && optionsButton.DrawPosition.X == -640);
	Check("radar: its gadget", At(RTacticalClass::Instance, 645, 6) && RTacticalClass::Instance.NeedsRedraw);
	Check("radar: flagged", RadarClass::Instance.unknown_bool_14DA);
	Check("radar: tips", HasTip(tips, 0xF2, RectangleStruct{650, 20, 20, 10}, "Tip:BriefingButton", false)
		&& HasTip(tips, 0xF3, RectangleStruct{670, 40, 22, 12}, "Tip:OptionsButton", false));

	// The power bar: 640 + 5 (side 0), 158 + 0x45, 8 x 150.
	Check("power: tip", HasTip(tips, 999, RectangleStruct{645, 227, 8, 150}, nullptr, false));

	// The background gadget: below the radar gadget (6 + 120), at the
	// view's right (0 + 640), the sidebar surface's width and 400 - 126.
	SBGadgetClass const & background = SBGadgetClass::Instance;
	Check("background: place and size", At(background, 640, 126) && background.Width == 168
		&& background.Height == 274 && background.NeedsRedraw);

	// The buttons.
	ShapeButtonClass const & repair = InitialValues::SidebarClass_ToggleRepairButton;
	ShapeButtonClass const & sell = InitialValues::g_b07df8;
	Check("repair button", At(repair, 660, 166) && repair.DrawPosition.X == -640 && repair.NeedsRedraw);
	Check("sell button", At(sell, 660 + 0x40, 166) && sell.DrawPosition.X == -640);
	bool tabs = true;
	for (int i = 0; i < 4; ++i) {
		tabs = tabs && At(SidebarClass::TabButtons[i], 0x1D * i + 666, 197)
			&& SidebarClass::TabButtons[i].DrawPosition.X == -640;
	}
	Check("tab buttons", tabs);
	Check("scroll buttons", At(InitialValues::g_b0b328, 679, 384) && At(InitialValues::g_b0b408, 679 + 0x2E, 384)
		&& InitialValues::g_b0b328.DrawPosition.X == -640 && InitialValues::g_b0b408.DrawPosition.X == -640);

	// The select buttons: 3 rows of 2, 0x3F apart from 640 + 0x16, 50
	// apart from 227 + 1, in every strip.
	bool cameos = true;
	for (int strip = 0; strip < 4; ++strip) {
		for (int slot = 0; slot < 6; ++slot) {
			SelectClass const & button = SelectClass::Buttons[strip * 60 + slot];
			cameos = cameos && At(button, 0x3F * (slot % 2) + 662, 50 * (slot / 2) + 228) && button.NeedsRedraw;
		}
		cameos = cameos && At(SelectClass::Buttons[strip * 60 + 6], -1, -1);
	}
	Check("select buttons", cameos);

	// The tips: the four tabs' (no text), the first strip's six slots'
	// (last byte set), the old cameo tip gone, sell, repair and the two
	// scroll buttons'.
	bool tabTips = true;
	for (int i = 0; i < 4; ++i) {
		tabTips = tabTips && HasTip(tips, 0xCB + i, BoundsOf(SidebarClass::TabButtons[i]), nullptr, false);
	}
	Check("tab tips", tabTips);
	bool cameoTips = true;
	for (int i = 0; i < 6; ++i) {
		cameoTips = cameoTips && HasTip(tips, 1000 + i, BoundsOf(SelectClass::Buttons[i]), nullptr, true);
	}
	Check("cameo tips", cameoTips && !tips.Find(1006, nullptr) && !tips.Find(1010, nullptr));
	Check("sell and repair tips", HasTip(tips, 0x66, BoundsOf(sell), "TXT_SELL_MODE", false)
		&& HasTip(tips, 0x65, BoundsOf(repair), "TXT_REPAIR_MODE", false));
	Check("scroll tips", HasTip(tips, 0xC8, BoundsOf(InitialValues::g_b0b408), nullptr, false)
		&& HasTip(tips, 0xC9, BoundsOf(InitialValues::g_b0b328), nullptr, false));
	// 2 radar + 1 power + 4 tabs + 6 cameos + 4 buttons, and 0x500.
	Check("tip count", tips.GetToolTipCount() == 18 && tips.Find(0x500, nullptr));

	// Again in a multiplayer game with the sidebar on the left: the
	// diplomacy tip; the shapes are not looked up again while the first
	// is set; nothing moves right.
	SessionClass::Instance.GameMode = 3;
	options.SidebarMode = false;
	SidebarClass::GDIShapes[1] = nullptr;
	TabClass::Instance.InitGUI();
	Check("again: the shapes left alone", SidebarClass::GDIShapes[0] == &shapes[0] && SidebarClass::GDIShapes[1] == nullptr);
	Check("again: diplomacy tip", HasTip(tips, 0xF2, RectangleStruct{10, 20, 20, 10}, "Tip:DiplomacyButton", false));
	Check("again: radar gadget unshifted", At(RTacticalClass::Instance, 5, 6) && diplomacy.DrawPosition.X == 0);
	Check("again: background at the left", At(SBGadgetClass::Instance, 0, 126));

	// Without a tool tip manager the power and sidebar parts add none
	// (the radar's part needs one: not run here).
	MixFileClass::CacheRoot = savedRoot;
	SessionClass::Instance.GameMode = 0;
	DSurface::Sidebar = nullptr;
	ToolTipManager::GameInstance = nullptr;
	RTacticalClass::Instance.Height = 0;
	for (int strip = 0; strip < 4; ++strip) {
		SelectClass::Buttons[strip * 60 + 6].X = 0;
		SelectClass::Buttons[strip * 60 + 6].Y = 0;
	}
}

} // namespace

int main()
{
	static ScenarioClass theScenario;
	scenario = &theScenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = scenario;
	TestScreenViewBounds();
	TestSideLayout();
	TestPlaceSidebar();
	TestInitGUI();
	ScenarioClass::Instance = savedScenario;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
