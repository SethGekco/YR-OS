// The tab layer's counter and command bar and a sidebar strip's set-up
// (wave 15g): TabDataClass::Clear and Update, the command bar's buttons
// added, removed and laid out, the thumb opened and closed, the funds
// blink, and StripClass::Init_Clear, Init_IO and RemoveButtons, on the
// wave 10a world. Expected values by hand from the disassembly; the
// gadget list and a real tool tip manager are read back.
// VERIFIES 0x4A2350
// VERIFIES 0x4A2600
// VERIFIES 0x6D0EC0
// VERIFIES 0x6D04D0
// VERIFIES 0x6D04A0
// VERIFIES 0x6D14F0
// VERIFIES 0x6D1610
// VERIFIES 0x6D1660
// VERIFIES 0x6D0FD0
// VERIFIES 0x6A81B0
// VERIFIES 0x6A8220
// VERIFIES 0x6A83E0
#include "w10a_world.h"
#include "w12u_shapespy.h"

#include "display/displayclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/sidebarpalette.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "scenario/scenarioclass.h"
#include "sidebar/sidebarclass.h"
#include "ui/shapebuttonclass.h"
#include "ui/tooltipmanager.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

bool Listed(GadgetClass * gadget)
{
	for (GadgetClass * at = DisplayClass::Buttons; at != nullptr; at = at->GetNext()) {
		if (at == gadget) {
			return true;
		}
	}
	return false;
}

int ListLength()
{
	int count = 0;
	for (GadgetClass * at = DisplayClass::Buttons; at != nullptr; at = at->GetNext()) {
		++count;
	}
	return count;
}

bool HasTip(ToolTipManager & tips, unsigned id)
{
	ToolTip tip;
	return tips.Find(id, &tip);
}

void AddTip(ToolTipManager & tips, unsigned id)
{
	ToolTip tip;
	tip.GadgetID = id;
	tip.Bounds = RectangleStruct{0, 0, 1, 1};
	tip.Text = "Tip:Test";
	tips.Add(tip);
}

void Place(ShapeButtonClass & button, unsigned id, int x)
{
	button.ID = id;
	button.X = x;
	button.Y = x + 1;
	button.Width = 20;
	button.Height = 10;
}

void TestCounter(ScenarioClass & scenario)
{
	TabDataClass data;
	data.TargetValue = 5;
	data.LastValue = 6;
	data.NeedsRedraw = true;
	data.ValueIncreased = true;
	data.ValueChanged = true;
	data.ValueDelta = 7;
	data.Clear();
	Check("clear: all zero", data.TargetValue == 0 && data.LastValue == 0 && !data.NeedsRedraw && !data.ValueIncreased
		&& !data.ValueChanged && data.ValueDelta == 0);

	static HouseTypeClass houseType;
	static HouseClass player;
	player.Type = &houseType;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass * const savedObserver = HouseClass::Observer;
	HouseClass::CurrentPlayer = &player;
	HouseClass::Observer = nullptr;
	TabClass & tab = TabClass::Instance;
	Unsorted::CurrentFrame = 321;
	scenario.MissionTimer.StartTime = -1;
	scenario.MissionTimer.TimeLeft = 0;

	// The money: 1000 against 0 shown: an eighth of the gap, 125, up.
	player.Balance = 1000;
	tab.unknown_bool_53A8 = false;
	data.Update(false);
	Check("money: an eighth of the way up", data.TargetValue == 1000 && data.LastValue == 125 && data.ValueChanged
		&& data.ValueIncreased && data.ValueDelta == 1 && data.NeedsRedraw && tab.unknown_bool_53A8);
	Check("money: the frame noted", TabDataClass::LastUpdateFrame == 321);
	// Down: an eighth of 1000 - 5000 is 500, at most 0x8F.
	data.LastValue = 5000;
	data.ValueChanged = false;
	data.Update(false);
	Check("money: down by at most 0x8F", data.LastValue == 5000 - 0x8F && data.ValueChanged && !data.ValueIncreased
		&& data.ValueDelta == 3);
	// A gap under 8: one.
	data.LastValue = 997;
	data.Update(false);
	Check("money: at least one", data.LastValue == 998 && data.ValueIncreased && data.ValueDelta == 1);
	// Forced: straight there, not changed.
	data.LastValue = 0;
	data.ValueChanged = true;
	data.Update(true);
	Check("money: forced", data.LastValue == 1000 && !data.ValueChanged);
	// Reached: nothing more (not even a redraw).
	data.NeedsRedraw = false;
	tab.unknown_bool_53A8 = false;
	data.Update(false);
	Check("money: reached, nothing", !data.NeedsRedraw && !tab.unknown_bool_53A8);
	// A mission timer on screen: redrawn each time.
	scenario.MissionTimer.TimeLeft = 30;
	data.Update(false);
	Check("money: the mission timer redraws", data.NeedsRedraw && !tab.unknown_bool_53A8);
	scenario.MissionTimer.TimeLeft = 0;
	// None: shown as 0.
	player.Balance = -5;
	data.NeedsRedraw = false;
	data.Update(true);
	Check("money: below 1 shown as 0", data.TargetValue == 0 && data.LastValue == 0 && data.NeedsRedraw);

	// Library Delta 6 (Phobos 0.5) CreditsIndicator.MaxStep=, .Smooth=.
	player.Balance = 5000;
	auto step = [&](Library::Id id, char const * maxStep, char const * smooth, int from) {
		CCINIClass ui;
		if (maxStep != nullptr) {
			ui.WriteString("Sidebar", "CreditsIndicator.MaxStep", maxStep);
		}
		if (smooth != nullptr) {
			ui.WriteString("Sidebar", "CreditsIndicator.Smooth", smooth);
		}
		Library::Clear();
		Library::Select(id);
		Library::Delta6::Read_Credits_UI(&ui);
		data.LastValue = from;
		data.Update(false);
		return data.LastValue - from;
	};
	CheckIs("delta5 MaxStep=10: gamemd's 0x8F", step(Library::Id::Delta5, "10", nullptr, 0), 0x8F);
	CheckIs("delta6, no keys: 0x8F", step(Library::Id::Delta6, nullptr, nullptr, 0), 0x8F);
	CheckIs("delta6 MaxStep=10: 10", step(Library::Id::Delta6, "10", nullptr, 0), 10);
	CheckIs("delta6 MaxStep=0: an eighth, no limit", step(Library::Id::Delta6, "0", nullptr, 0), 625);
	CheckIs("delta6 Smooth=no: MaxStep's 0x8F even near", step(Library::Id::Delta6, nullptr, "no", 4800), 0x8F);
	CheckIs("delta6 Smooth=no: no further than the money", step(Library::Id::Delta6, nullptr, "no", 4900), 100);
	CheckIs("delta6 MaxStep=0, Smooth=no: at once, down too", step(Library::Id::Delta6, "0", "no", 9000), -4000);
	Library::Delta6::Read_Credits_UI(nullptr);
	Library::Clear();
	player.Balance = -5;
	data.Update(true);

	// The observer sees the time played: the stopped clock's 7260 ticks
	// are 121 seconds.
	HouseClass::Observer = &player;
	scenario.ElapsedTimer.StartTime = -1;
	scenario.ElapsedTimer.TimeLeft = 7260;
	data.NeedsRedraw = false;
	data.Update(false);
	Check("observer: the seconds", data.TargetValue == 121 && data.LastValue == 121 && data.NeedsRedraw);
	data.NeedsRedraw = false;
	data.Update(false);
	Check("observer: the same, nothing", !data.NeedsRedraw);
	data.Update(true);
	Check("observer: forced", data.NeedsRedraw);
	HouseClass::CurrentPlayer = savedPlayer;
	HouseClass::Observer = savedObserver;
	player.Type = nullptr;
}

void TestCommandBar()
{
	TabClass & tab = TabClass::Instance;
	ToolTipManager tips{};
	ToolTipManager * const savedTips = ToolTipManager::GameInstance;
	ToolTipManager::GameInstance = &tips;
	GadgetClass * const savedButtons = DisplayClass::Buttons;
	DisplayClass::Buttons = nullptr;
	Place(InitialValues::g_b0cc40, 0xF1, 600);
	Place(InitialValues::g_b0ccb0, 0xF0, 620);
	for (int i = 0; i < 25; ++i) {
		Place(ShapeButtonClass::Buttons[i], 300 + i, 10 * i);
	}
	// The names' slots: Guard 3, PlanningMode none, Stop 4, Team01 5,
	// Deploy 2, AttackMove 0, Beacon 1, Team02 6, Team03 7, TypeSelect 8,
	// Cheer 30 (out of range: no button).
	int const slotOf[11] = {3, -1, 4, 5, 2, 0, 1, 6, 7, 8, 30};
	for (int i = 0; i < 25; ++i) {
		ShapeButtonClass::ButtonSlots[i] = i < 11 ? slotOf[i] : -1;
	}
	TabClass::GuardIndex = 0;
	TabClass::PlanningModeIndex = 1;
	TabClass::StopIndex = 2;
	TabClass::Team01Index = 3;
	TabClass::DeployIndex = 4;
	TabClass::AttackMoveIndex = 5;
	TabClass::BeaconIndex = 6;
	TabClass::Team02Index = 7;
	TabClass::Team03Index = 8;
	TabClass::TypeSelectIndex = 9;
	TabClass::CheerIndex = 10;

	// The 25 buttons only.
	tab.AddCommandButtonsOnly();
	bool all = ListLength() == 25;
	for (ShapeButtonClass & button : ShapeButtonClass::Buttons) {
		all = all && Listed(&button);
	}
	Check("add only: the 25, not the thumb", all && !Listed(&InitialValues::g_b0ccb0) && tips.GetToolTipCount() == 0);
	DisplayClass::Instance.AddButton(&InitialValues::g_b0ccb0);
	tab.RemoveCommandButtons();
	Check("remove: the 25, the rest kept", ListLength() == 1 && Listed(&InitialValues::g_b0ccb0));
	DisplayClass::Instance.RemoveButton(&InitialValues::g_b0ccb0);

	// Opened: the closed thumb and its tip go, the bar comes (the 25, the
	// open thumb and their tips: AddCommandButtons, 0x6D1200; the buttons
	// of slots 0 to 8 have tips, 300 to 308).
	DisplayClass::Instance.AddButton(&InitialValues::g_b0cc40);
	AddTip(tips, 0xF1);
	AddTip(tips, 0x77);
	tab.ThumbActive = false;
	tab.MissionTimerPinged = false;
	tab.OpenThumb();
	Check("open: the closed thumb gone", !Listed(&InitialValues::g_b0cc40) && !HasTip(tips, 0xF1) && HasTip(tips, 0x77));
	Check("open: the bar", tab.ThumbActive && ListLength() == 26 && Listed(&InitialValues::g_b0ccb0)
		&& HasTip(tips, 300) && HasTip(tips, 303) && HasTip(tips, 308) && HasTip(tips, 0xF0) && !HasTip(tips, 309));
	Check("open: redrawn", tab.MissionTimerPinged);
	tab.MissionTimerPinged = false;
	tab.OpenThumb();
	Check("open: already, nothing", ListLength() == 26 && !tab.MissionTimerPinged);

	// Closed: the bar and its tips (by slot, and the open thumb's 0xF0)
	// go; the closed thumb comes back with its tip.
	tab.CloseThumb();
	Check("close: the bar gone", !tab.ThumbActive && ListLength() == 1 && Listed(&InitialValues::g_b0cc40)
		&& !HasTip(tips, 303) && !HasTip(tips, 300) && !HasTip(tips, 308) && !HasTip(tips, 0xF0) && HasTip(tips, 0x77));
	ToolTip closed;
	Check("close: the thumb's tip", tips.Find(0xF1, &closed) && closed.Text != nullptr
		&& std::strcmp(closed.Text, "Tip:ThumbClosed") == 0 && closed.Bounds.X == 600 && closed.Bounds.Y == 601
		&& closed.Bounds.Width == 20 && closed.Bounds.Height == 10);
	Check("close: redrawn", tab.MissionTimerPinged);
	tab.MissionTimerPinged = false;
	tab.CloseThumb();
	Check("close: already, nothing", ListLength() == 1 && !tab.MissionTimerPinged);

	// Removed with the tips: the 25, the open thumb, the slots' tips and
	// 0xF0's; other tips stay.
	tab.AddCommandButtonsOnly();
	DisplayClass::Instance.AddButton(&InitialValues::g_b0ccb0);
	AddTip(tips, 300);
	AddTip(tips, 305);
	AddTip(tips, 0xF0);
	tab.RemoveCommandButtonsAndTips();
	Check("remove with tips", ListLength() == 1 && Listed(&InitialValues::g_b0cc40) && !HasTip(tips, 300)
		&& !HasTip(tips, 305) && !HasTip(tips, 0xF0) && HasTip(tips, 0xF1) && HasTip(tips, 0x77));
	DisplayClass::Instance.RemoveButton(&InitialValues::g_b0cc40);

	// The funds blink: pinged, a 7 frame timer.
	Unsorted::CurrentFrame = 900;
	tab.MissionTimerPinged = false;
	tab.StartFundsBlink();
	Check("funds blink", tab.MissionTimerPinged && tab.InsufficientFundsBlinkTimer.StartTime == 900
		&& tab.InsufficientFundsBlinkTimer.TimeLeft == 7);

	DisplayClass::Buttons = savedButtons;
	ToolTipManager::GameInstance = savedTips;
}

void TestLayout()
{
	TabClass & tab = TabClass::Instance;
	// The bar from X 100, 200 wide (right edge 300); a button 30 wide from
	// X 110, 40 a slot further; Y 500.
	RectangleStruct bar{100, 0, 200, 20};
	RectangleStruct cell{110, 0, 30, 20};
	RectangleStruct * const savedBar = TabClass::unknown_B0FC64;
	RectangleStruct * const savedCell = TabClass::unknown_B0FC68;
	TabClass::unknown_B0FC64 = &bar;
	TabClass::unknown_B0FC68 = &cell;
	int const savedStep = TabClass::CommandButtonStep;
	int const savedY = TabClass::CommandButtonY;
	TabClass::CommandButtonStep = 40;
	TabClass::CommandButtonY = 500;
	ShapeSpy::Palette palette;
	ConvertClass * const savedPal = FileSystem::SIDEBAR_PAL;
	FileSystem::SIDEBAR_PAL = palette.Get();
	ShapeSpy::Sprite shape0(24, 18, 1);
	ShapeSpy::Sprite shape1(26, 19, 1);
	ShapeSpy::Sprite shape2(28, 20, 1);
	TabClass::CommandButtonShapes[0] = shape0.Get();
	TabClass::CommandButtonShapes[1] = shape1.Get();
	TabClass::CommandButtonShapes[2] = shape2.Get();
	// A shape left on a button (not owned) is cleared first.
	ShapeSpy::Sprite stale(5, 5, 1);
	ShapeButtonClass::Buttons[5].ShapeData = stale.Get();
	ShapeButtonClass::Buttons[5].IsShapeLoaded = false;
	ShapeButtonClass::Buttons[5].Width = 5;
	// Names 0, 1, 2 at slots 0, 2, 5 (X 110, 190, 310: the last runs past
	// the bar); the rest none.
	for (int & slot : ShapeButtonClass::ButtonSlots) {
		slot = -1;
	}
	ShapeButtonClass::ButtonSlots[0] = 0;
	ShapeButtonClass::ButtonSlots[1] = 2;
	ShapeButtonClass::ButtonSlots[2] = 5;
	TabClass::PlanningModeIndex = 1;
	TabClass::Team01Index = 0;
	TabClass::Team03Index = 0;
	ShapeButtonClass::Buttons[0].IsOn = true;
	ShapeButtonClass::Buttons[0].ToggleType = 2;
	tab.LayoutCommandButtons();
	ShapeButtonClass const & first = ShapeButtonClass::Buttons[0];
	ShapeButtonClass const & second = ShapeButtonClass::Buttons[2];
	Check("layout: the first", first.ID == 0xD6 && first.X == 110 && first.Y == 500 && first.ShapeData == shape0.Get()
		&& first.Width == 24 && first.Height == 18 && first.Drawer == palette.Get() && !first.IsOn
		&& first.ToggleType == 0);
	Check("layout: the team button's flags", first.Flags == 0x55);
	Check("layout: the second, the planning toggle", second.ID == 0xD7 && second.X == 190 && second.Y == 500
		&& second.ShapeData == shape1.Get() && second.Flags == 5 && second.ToggleType == 1 && second.UseFlash);
	Check("layout: past the bar, no shape", ShapeButtonClass::Buttons[5].ShapeData == nullptr
		&& ShapeButtonClass::Buttons[5].Width == 0);

	for (SHPStruct *& shape : TabClass::CommandButtonShapes) {
		shape = nullptr;
	}
	for (ShapeButtonClass & button : ShapeButtonClass::Buttons) {
		button.SetShape(nullptr, 0, 0);
		button.Drawer = nullptr;
	}
	for (int & slot : ShapeButtonClass::ButtonSlots) {
		slot = -1;
	}
	FileSystem::SIDEBAR_PAL = savedPal;
	TabClass::CommandButtonStep = savedStep;
	TabClass::CommandButtonY = savedY;
	TabClass::unknown_B0FC64 = savedBar;
	TabClass::unknown_B0FC68 = savedCell;
}

void TestStrip(ScenarioClass & scenario)
{
	static StripClass strip;
	strip.unknown_3D = strip.unknown_3E = strip.unknown_3F = 9;
	strip.unknown_40 = 0;
	strip.TopRowIndex = 4;
	strip.unknown_4C = 5;
	strip.CameoCount = 6;
	strip.Cameos[74].ItemIndex = 3;
	strip.Cameos[74].ItemType = AbstractType::Unit;
	strip.Cameos[74].FlashEndFrame = 8;
	strip.Cameos[0].Progress.Value = 11;
	strip.Cameos[0].Progress.Rate = 2;
	strip.Cameos[0].Progress.Timer.TimeLeft = 4;
	Unsorted::CurrentFrame = 77;
	strip.Init_Clear();
	Check("clear: the strip", strip.unknown_3D == 0 && strip.unknown_3E == 0 && strip.unknown_3F == 0
		&& strip.unknown_40 == 0xFFFFFFFFu && strip.TopRowIndex == 0 && strip.unknown_4C == 0 && strip.CameoCount == 0);
	Check("clear: the cameos", strip.Cameos[74].ItemIndex == 0 && strip.Cameos[74].ItemType == AbstractType::None
		&& strip.Cameos[74].FlashEndFrame == 0 && strip.Cameos[0].Progress.Value == 0
		&& strip.Cameos[0].Progress.Rate == 0 && strip.Cameos[0].Progress.Timer.TimeLeft == 0
		&& strip.Cameos[0].Progress.Timer.StartTime == 77);

	// Two rows of two for the second tab: (125 - 0 - 0x12 - 7 + 0) / 50 =
	// 2 rows on the Soviet side; buttons 60 to 63 at the tab's place.
	scenario.PlayerSideIndex = 1;
	RectangleStruct const savedBounds = DSurface::SidebarBounds;
	DSurface::SidebarBounds = RectangleStruct{0, 0, 168, 125};
	int const savedTop = SidebarClass::StripTop;
	int const savedColumn = SidebarClass::CameoColumnSpacing;
	int const savedRow = SidebarClass::CameoRowSpacing;
	SidebarClass::StripTop = 0;
	SidebarClass::CameoColumnSpacing = 64;
	SidebarClass::CameoRowSpacing = 50;
	Point2D const savedLocation = TabClass::Instance.Tabs[1].Location;
	TabClass::Instance.Tabs[1].Location = Point2D{20, 30};
	SelectClass::Buttons[64].ID = 0x55;
	strip.Init_IO(1);
	SelectClass const & b0 = SelectClass::Buttons[60];
	SelectClass const & b3 = SelectClass::Buttons[63];
	Check("io: the index", strip.Index == 1);
	Check("io: the first button", b0.ID == 0xCA && b0.X == 20 && b0.Y == 31 && b0.Width == 0x3C && b0.Height == 0x30
		&& b0.Strip == &strip && b0.Slot == 0);
	Check("io: the second row, second column", b3.X == 84 && b3.Y == 81 && b3.Slot == 3 && b3.Strip == &strip);
	Check("io: the rest untouched", SelectClass::Buttons[64].ID == 0x55);
	// The Allied side keeps 8 pixels more: (125 - 0x1A - 7) / 50 = 1 row.
	scenario.PlayerSideIndex = 0;
	SelectClass::Buttons[2].ID = 0x55;
	strip.Init_IO(0);
	Check("io: one row on the Allied side", SelectClass::Buttons[0].ID == 0xCA && SelectClass::Buttons[1].ID == 0xCA
		&& SelectClass::Buttons[2].ID == 0x55);

	// Its 60 buttons leave the gadget list.
	GadgetClass * const savedButtons = DisplayClass::Buttons;
	DisplayClass::Buttons = nullptr;
	DisplayClass::Instance.AddButton(&SelectClass::Buttons[60]);
	DisplayClass::Instance.AddButton(&SelectClass::Buttons[119]);
	DisplayClass::Instance.AddButton(&SelectClass::Buttons[0]);
	DisplayClass::Instance.AddButton(&SelectClass::Buttons[120]);
	strip.Index = 1;
	strip.RemoveButtons();
	Check("remove: the strip's own", ListLength() == 2 && Listed(&SelectClass::Buttons[0])
		&& Listed(&SelectClass::Buttons[120]));
	DisplayClass::Instance.RemoveButton(&SelectClass::Buttons[0]);
	DisplayClass::Instance.RemoveButton(&SelectClass::Buttons[120]);
	for (SelectClass & button : SelectClass::Buttons) {
		button.Strip = nullptr;
	}
	DisplayClass::Buttons = savedButtons;
	TabClass::Instance.Tabs[1].Location = savedLocation;
	DSurface::SidebarBounds = savedBounds;
	SidebarClass::StripTop = savedTop;
	SidebarClass::CameoColumnSpacing = savedColumn;
	SidebarClass::CameoRowSpacing = savedRow;
}

} // namespace

int main()
{
	static World world;
	TestCounter(world.Scenario);
	TestCommandBar();
	TestLayout();
	TestStrip(world.Scenario);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
