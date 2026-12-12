// VERIFIES 0x6557F0 (RadarClass::GetCrdOnRadar)
// VERIFIES 0x6C9740 (StorageClass::Add)
// VERIFIES 0x6915D0 (ScriptClass::IsOnAction)
// VERIFIES 0x6EC300 (TeamClass::IsMovingOffMap)
// VERIFIES 0x661350 (ColorDistance)
// VERIFIES 0x626200 (ClosestPaletteIndex)
// VERIFIES 0x6613A0 (ColorToHSV)
// VERIFIES 0x6D6410 (TacticalClass::GetCoveringCell)
// VERIFIES 0x6D4DB0 (TacticalClass::SetScreenText)
// VERIFIES 0x6AC7C0 (BuildType::Construct)
// VERIFIES 0x6ABAC0 (StripClass::HasCameos)
// VERIFIES 0x6A60A0 (SidebarClass::RepaintSidebar)
// VERIFIES 0x6A60E0 (SidebarClass::RepaintSidebarSoon)
// VERIFIES 0x6ABC60 (SidebarClass::GetObjectTabIdx by index)
// VERIFIES 0x6ABCD0 (SidebarClass::GetObjectTabIdx by BuildCat)
// VERIFIES 0x6D0F00 (TabClass::PingMissionTimer)
// VERIFIES 0x689670 (ScenarioClass::SetGlobalVariable)
// VERIFIES 0x689910 (ScenarioClass::SetLocalVariable)
// VERIFIES 0x726900 (TriggerClass::Disable)
// VERIFIES 0x6CE280 (CDTimerClass::Pause)
// VERIFIES 0x6CE2C0 (CDTimerClass::Resume)
// VERIFIES 0x6CE2D0 (DynamicVectorClass<SuperClass *>::Remove)
// VERIFIES 0x722AB0 (TiberiumClass::ClearSpreadCell)
// VERIFIES 0x642740 (CellToCoords)
// VERIFIES 0x637840 (TechnoClass::SelectPlanningNodeMembers)
// VERIFIES 0x70D4A0 (TechnoClass::BecomeUntargetable)
// The small callees the other ranges wait on. Expected values are worked
// out by hand from the pseudocode and the disassembly.
#include "fakes.h"

#include "airstrike/airstrikeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "color/colorstruct.h"
#include "game/globals.h"
#include "map/mapclass.h"
#include "planning/planningtokenclass.h"
#include "radar/radarclass.h"
#include "runtime/cellcoords.h"
#include "runtime/storageclass.h"
#include "scenario/scenarioclass.h"
#include "sidebar/sidebarclass.h"
#include "super/superclass.h"
#include "tactical/tacticalclass.h"
#include "team/scriptclass.h"
#include "team/scripttypeclass.h"
#include "team/teamclass.h"
#include "trigger/triggerclass.h"
#include "types/technotypeclass.h"
#include "types/tiberiumclass.h"
#include "rules/rulesclass.h"

#include <cstdio>
#include <vector>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void CheckIs(char const * what, int got, int expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %d, expected %d\n", what, got, expected);
		++failures;
	}
}

// A 512 x 512 map with cells only where the test asks for them.
struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(48)
	{
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
	}
	~Board()
	{
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
	}
	CellClass & At(int x, int y)
	{
		CellClass *& slot = Cells[static_cast<std::size_t>(y * 0x200 + x)];
		if (slot == nullptr) {
			slot = &Storage[Used++];
			slot->MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
		}
		return *slot;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	std::size_t Used = 0;
};

void TestRadar()
{
	RadarClass radar;
	radar.RadarSizeFactor = 0.5f;
	radar.unknown_1490 = 3;
	radar.unknown_1498 = 2;
	radar.unknown_rect_149C = RectangleStruct(0, 0, 10, 6);
	// Column: (3 * 256 - 512 + 1536) * 0.5 / 256 = 1792 / 512 = 3.5 -> 3;
	// row: (512 - 2 * 256 + 1536) * 0.5 / 256 = 1536 / 512 = 3.
	CoordStruct const coords{1536, 512, 99};
	Point2D point{-1, -1};
	Point2D * const answered = radar.GetCrdOnRadar(&point, &coords, false);
	Check("radar: answers the buffer", answered == &point);
	CheckIs("radar: column", point.X, 3);
	CheckIs("radar: row", point.Y, 3);
	// Far left and above: column (768 - 5120 + 0) / 512 = -8.5 -> -8, row
	// (5120 - 512 + 0) / 512 = 9.
	CoordStruct const far{0, 5120, 0};
	radar.GetCrdOnRadar(&point, &far, false);
	CheckIs("radar: negative column truncates toward zero", point.X, -8);
	CheckIs("radar: row past the picture", point.Y, 9);
	radar.GetCrdOnRadar(&point, &far, true);
	CheckIs("radar: column held at 0", point.X, 0);
	CheckIs("radar: row held at height - 1", point.Y, 5);
	// Right of the picture: column (768 - 0 + 8192) / 512 = 17.5 -> 17,
	// held at 9; row (0 - 512 + 8192) / 512 = 15, held at 5.
	CoordStruct const right{8192, 0, 0};
	radar.GetCrdOnRadar(&point, &right, true);
	CheckIs("radar: column held at width - 1", point.X, 9);
	CheckIs("radar: row held", point.Y, 5);
}

void TestStorage()
{
	StorageClass storage;
	storage.Tiberiums[0] = 1.5f;
	storage.Tiberiums[1] = 0.0f;
	storage.Tiberiums[2] = -2.0f;
	storage.Tiberiums[3] = 100.0f;
	StorageClass other;
	other.Tiberiums[0] = 2.25f;
	other.Tiberiums[1] = 7.0f;
	other.Tiberiums[2] = 2.0f;
	other.Tiberiums[3] = 0.5f;
	StorageClass copy;
	StorageClass * const answered = storage.Add(&copy, &other);
	Check("storage: answers the copy", answered == &copy);
	Check("storage: sums", storage.Tiberiums[0] == 3.75f && storage.Tiberiums[1] == 7.0f
		&& storage.Tiberiums[2] == 0.0f && storage.Tiberiums[3] == 100.5f);
	Check("storage: the copy holds the sums", copy.Tiberiums[0] == 3.75f && copy.Tiberiums[1] == 7.0f
		&& copy.Tiberiums[2] == 0.0f && copy.Tiberiums[3] == 100.5f);
	Check("storage: the other is unchanged", other.Tiberiums[0] == 2.25f && other.Tiberiums[3] == 0.5f);
}

void TestScriptAndTeam()
{
	static ScriptTypeClass scriptType;
	static ScriptClass script;
	script.Type = &scriptType;
	scriptType.ActionsCount = 3;
	script.CurrentMission = 0;
	Check("script: on action 0 of 3", script.IsOnAction());
	script.CurrentMission = 2;
	Check("script: on action 2 of 3", script.IsOnAction());
	script.CurrentMission = 3;
	Check("script: past the last action", !script.IsOnAction());
	script.CurrentMission = -1;
	Check("script: no action (unsigned compare)", !script.IsOnAction());
	Check("script: the step is not moved", script.CurrentMission == -1);

	// Usable cells with MapRect.Width 20 and VisibleRect (2, 2, 20, 20):
	// 24 < x + y <= 66, x - y < 24, y - x < 16.
	Board board;
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	RectangleStruct const savedMap = MapClass::Instance.MapRect;
	RectangleStruct const savedVisible = MapClass::Instance.VisibleRect;
	MapClass::Instance.MapRect = RectangleStruct(0, 0, 20, 20);
	MapClass::Instance.VisibleRect = RectangleStruct(2, 2, 20, 20);
	scenario.Waypoints[5] = CellStruct{20, 20}; // inside
	scenario.Waypoints[6] = CellStruct{1, 1};   // outside

	static TeamClass team;
	team.CurrentScript = &script;
	script.CurrentMission = 1;
	scriptType.ScriptActions[1] = ScriptActionNode{3, 6};
	team.IsMoving = true;
	Check("team: moving to a waypoint off the map", team.IsMovingOffMap());
	team.IsMoving = false;
	Check("team: not moving", !team.IsMovingOffMap());
	team.IsMoving = true;
	scriptType.ScriptActions[1] = ScriptActionNode{3, 5};
	Check("team: waypoint on the map", !team.IsMovingOffMap());
	scriptType.ScriptActions[1] = ScriptActionNode{4, 6};
	Check("team: another action", !team.IsMovingOffMap());
	scriptType.ScriptActions[1] = ScriptActionNode{3, 6};
	script.CurrentMission = 3;
	Check("team: script past its end", !team.IsMovingOffMap());
	script.CurrentMission = 1;
	Check("team: back on the action", team.IsMovingOffMap());

	team.CurrentScript = nullptr;
	MapClass::Instance.MapRect = savedMap;
	MapClass::Instance.VisibleRect = savedVisible;
	ScenarioClass::Instance = savedScenario;
}

void TestColors()
{
	ColorStruct const a{10, 20, 30};
	ColorStruct const b{13, 15, 40};
	// 2 * 3 + 4 * 5 + 3 * 10 = 56.
	CheckIs("distance", ColorDistance(a, b), 56);
	CheckIs("distance is symmetric", ColorDistance(b, a), 56);
	CheckIs("distance to itself", ColorDistance(a, a), 0);
	// 2 * 255 + 4 * 255 + 3 * 255.
	CheckIs("largest distance", ColorDistance(ColorStruct{0, 0, 0}, ColorStruct{255, 255, 255}), 2295);

	static ColorStruct palette[256];
	for (int i = 0; i < 256; ++i) {
		palette[i] = ColorStruct{200, 200, 200};
	}
	palette[7] = ColorStruct{12, 20, 30};  // distance 4
	palette[9] = ColorStruct{10, 21, 30};  // distance 4: later, not taken
	palette[40] = ColorStruct{10, 20, 31}; // distance 3
	CheckIs("closest entry", ClosestPaletteIndex(palette, a), 40);
	palette[40] = ColorStruct{200, 200, 200};
	CheckIs("first of two equally near", ClosestPaletteIndex(palette, a), 7);
	static ColorStruct flat[256];
	for (int i = 0; i < 256; ++i) {
		flat[i] = ColorStruct{1, 2, 3};
	}
	CheckIs("all equal: the first", ClosestPaletteIndex(flat, a), 0);

	HSVColor hsv{9, 9, 9};
	ColorToHSV(ColorStruct{0, 0, 0}, &hsv);
	Check("black", hsv.Hue == 0 && hsv.Saturation == 0 && hsv.Value == 0);
	ColorToHSV(ColorStruct{90, 90, 90}, &hsv);
	Check("grey", hsv.Hue == 0 && hsv.Saturation == 0 && hsv.Value == 90);
	// Pure red: saturation 255; parts red 0, green 255, blue 255; largest
	// red, smallest green: angle 255 + 0x500 = 1535, / 6 = 255.
	ColorToHSV(ColorStruct{255, 0, 0}, &hsv);
	Check("red", hsv.Hue == 255 && hsv.Saturation == 255 && hsv.Value == 255);
	// Yellow (255, 255, 0): largest red (red <= green picks green, equal);
	// smallest blue != green: angle 0x100 - 0 = 256, / 6 = 42.
	ColorToHSV(ColorStruct{255, 255, 0}, &hsv);
	Check("yellow", hsv.Hue == 42 && hsv.Saturation == 255 && hsv.Value == 255);
	// Green (0, 200, 0): smallest is red (0), blue also 0: smallest == blue:
	// angle redPart + 0x100 = 255 + 256 = 511, / 6 = 85.
	ColorToHSV(ColorStruct{0, 200, 0}, &hsv);
	Check("green", hsv.Hue == 85 && hsv.Saturation == 255 && hsv.Value == 200);
	// Blue (0, 0, 128): largest blue, smallest red: angle greenPart + 0x300
	// = 255 + 768 = 1023, / 6 = 170.
	ColorToHSV(ColorStruct{0, 0, 128}, &hsv);
	Check("blue", hsv.Hue == 170 && hsv.Saturation == 255 && hsv.Value == 128);
	// (100, 50, 200): largest 200, smallest 50, spread 150; saturation
	// 150 * 255 / 200 = 191; redPart (51000 - 25500) / 150 = 170; largest
	// blue, smallest green != red: angle 0x500 - 170 = 1110, / 6 = 185.
	ColorToHSV(ColorStruct{100, 50, 200}, &hsv);
	Check("purple", hsv.Hue == 185 && hsv.Saturation == 191 && hsv.Value == 200);
	// (10, 200, 100): largest green, smallest red != blue: bluePart
	// (51000 - 25500) / 190 = 134; angle 0x300 - 134 = 634, / 6 = 105;
	// saturation 190 * 255 / 200 = 242.
	ColorToHSV(ColorStruct{10, 200, 100}, &hsv);
	Check("sea green", hsv.Hue == 105 && hsv.Saturation == 242 && hsv.Value == 200);
}

void TestTactical()
{
	Board board;
	static TacticalClass tactical;
	// Flat ground: stepping back from 6.5 cells away every cell stands at
	// the start's level, so the first step (cell start + 6) already shows
	// at or before the start only when ... it does not (6 > 0), and the
	// walk ends at the starting cell.
	CoordStruct const where{10 * 256 + 17, 12 * 256 + 200, 0};
	CellStruct cell{-1, -1};
	CellStruct * const answered = tactical.GetCoveringCell(&cell, &where);
	Check("covering: answers the buffer", answered == &cell);
	Check("covering: flat ground is the cell itself", cell.X == 10 && cell.Y == 12);
	// A cell 3 south-east, 6 levels up: its ground shows 6 * 128 = 768
	// leptons (3 cells) nearer in X and Y, exactly on the start. The walk
	// reaches cell (13, 15) at x = 13 * 256 + 255 (the step where both
	// coordinates first fall in it), shown at 13 * 256 + 255 - 768 = cell
	// 10: covered.
	board.At(13, 15).Level = 6;
	tactical.GetCoveringCell(&cell, &where);
	Check("covering: a high cell in front", cell.X == 13 && cell.Y == 15);
	// 5 levels: shown 2.5 cells nearer; in cell (13, 15) the smallest
	// shown X is 13 * 256 - 640 = 2688 = cell 10 (10.5), covered as well.
	board.At(13, 15).Level = 5;
	tactical.GetCoveringCell(&cell, &where);
	Check("covering: five levels still reach", cell.X == 13 && cell.Y == 15);
	// 4 levels: shown 2 cells nearer, never before cell 11.
	board.At(13, 15).Level = 4;
	tactical.GetCoveringCell(&cell, &where);
	Check("covering: four levels do not", cell.X == 10 && cell.Y == 12);
	// The bridge head bonus: with flag 0x1000 on the start and 0x100 on
	// the cell in front, 4 levels count as 8.
	board.At(10, 12).Flags = 0x1000;
	board.At(13, 15).Flags = 0x100;
	tactical.GetCoveringCell(&cell, &where);
	Check("covering: the bridge bonus", cell.X == 13 && cell.Y == 15);
	board.At(10, 12).Flags = 0;
	tactical.GetCoveringCell(&cell, &where);
	Check("covering: no bonus without the start's flag", cell.X == 10 && cell.Y == 12);

	// SetScreenText.
	static WideChar const text[] = u"Mission accomplished";
	tactical.SetScreenText(text, 77);
	Check("text: copied", tactical.ScreenText[0] == u'M' && tactical.ScreenText[19] == u'd'
		&& tactical.ScreenText[20] == 0);
	CheckIs("text: frame", tactical.EndGameGraphicsFrame, 77);
	tactical.SetScreenText(nullptr, 5);
	Check("text: null empties", tactical.ScreenText[0] == 0 && tactical.ScreenText[1] == u'i');
	CheckIs("text: the frame given, not -1", tactical.EndGameGraphicsFrame, 5);
	// A text longer than the buffer is cut at 63 characters.
	static WideChar longText[100];
	for (int i = 0; i < 99; ++i) {
		longText[i] = u'x';
	}
	longText[99] = 0;
	tactical.SetScreenText(longText, 9);
	Check("text: cut", tactical.ScreenText[62] == u'x' && tactical.ScreenText[63] == 0);
	CheckIs("text: frame after a long text", tactical.EndGameGraphicsFrame, 9);
}

void TestSidebar()
{
	int const savedFrame = Unsorted::CurrentFrame;
	// A redraw request of mode 0 only flags the tactical view.
	static TacticalClass view;
	TacticalClass * const savedView = TacticalClass::Instance;
	TacticalClass::Instance = &view;
	Unsorted::CurrentFrame = 500;

	BuildType cameo;
	cameo.ItemIndex = 4;
	cameo.FlashEndFrame = 9;
	cameo.Progress.Value = 30;
	cameo.Progress.HasChanged = true;
	cameo.Progress.Timer.StartTime = -1;
	cameo.Progress.Timer.TimeLeft = 8;
	cameo.Progress.Rate = 3;
	cameo.Progress.Step = 5;
	cameo.Construct();
	Check("cameo: the stage starts over", cameo.Progress.Value == 0 && !cameo.Progress.HasChanged
		&& cameo.Progress.Timer.StartTime == 500 && cameo.Progress.Timer.TimeLeft == 0
		&& cameo.Progress.Rate == 0 && cameo.Progress.Step == 1);
	Check("cameo: the item is left alone", cameo.ItemIndex == 4 && cameo.FlashEndFrame == 9);

	static TabClass map;
	Check("strip: empty", !map.Tabs[1].HasCameos());
	map.Tabs[1].CameoCount = 1;
	Check("strip: one cameo", map.Tabs[1].HasCameos());
	map.Tabs[1].CameoCount = -1;
	Check("strip: a negative count", !map.Tabs[1].HasCameos());
	map.Tabs[1].CameoCount = 0;

	// The constructors (SidebarClass 0x6A4E60 with each strip's
	// StripClass::Construct, TabClass 0x6CFE20) leave the sidebar and the
	// strips to be redrawn and the mission timer pinged.
	Check("constructed: the sidebar to be redrawn", map.SidebarNeedsRedraw && map.Tabs[1].NeedsRedraw);
	map.SidebarNeedsRedraw = false;
	for (StripClass & strip : map.Tabs) {
		strip.NeedsRedraw = false;
	}
	map.ActiveTabIndex = 2;
	view.Redrawing = false;
	map.RepaintSidebar(1);
	Check("repaint: another tab does nothing", !map.SidebarNeedsRedraw && !map.Tabs[1].NeedsRedraw
		&& !view.Redrawing);
	map.RepaintSidebar(2);
	Check("repaint: the active tab", map.SidebarNeedsRedraw && map.Tabs[2].NeedsRedraw && view.Redrawing);
	Check("repaint: the background flag is not set", !map.SidebarBackgroundNeedsRedraw);

	map.SidebarNeedsRedraw = false;
	map.Tabs[2].NeedsRedraw = false;
	map.unknown_53A0 = 400;
	view.Redrawing = false;
	map.RepaintSidebarSoon(0);
	Check("repaint soon: another tab does nothing", !map.SidebarNeedsRedraw && map.unknown_53A0 == 400
		&& !view.Redrawing);
	map.RepaintSidebarSoon(2);
	Check("repaint soon: the active tab", map.SidebarNeedsRedraw && map.Tabs[2].NeedsRedraw && view.Redrawing);
	CheckIs("repaint soon: two frames from now", map.unknown_53A0, 502);
	map.unknown_53A0 = 500;
	map.RepaintSidebarSoon(2);
	CheckIs("repaint soon: a frame not later than now moves", map.unknown_53A0, 502);
	map.unknown_53A0 = 501;
	map.RepaintSidebarSoon(2);
	CheckIs("repaint soon: a later frame stays", map.unknown_53A0, 501);

	view.Redrawing = false;
	Check("ping: constructed set", map.MissionTimerPinged);
	map.MissionTimerPinged = false;
	map.PingMissionTimer();
	Check("ping: flagged and redrawn", map.MissionTimerPinged && view.Redrawing);

	// The tab of an object kind.
	CheckIs("tab: infantry", SidebarClass::GetObjectTabIdx(AbstractType::Infantry, 0, 0), 2);
	CheckIs("tab: infantry type", SidebarClass::GetObjectTabIdx(AbstractType::InfantryType, 0, 0), 2);
	CheckIs("tab: unit", SidebarClass::GetObjectTabIdx(AbstractType::Unit, 0, 0), 3);
	CheckIs("tab: unit type", SidebarClass::GetObjectTabIdx(AbstractType::UnitType, 0, 0), 3);
	CheckIs("tab: aircraft", SidebarClass::GetObjectTabIdx(AbstractType::Aircraft, 0, 0), 3);
	CheckIs("tab: aircraft type", SidebarClass::GetObjectTabIdx(AbstractType::AircraftType, 0, 0), 3);
	CheckIs("tab: super", SidebarClass::GetObjectTabIdx(AbstractType::Super, 0, 0), 1);
	CheckIs("tab: super weapon type", SidebarClass::GetObjectTabIdx(AbstractType::SuperWeaponType, 0, 0), 1);
	CheckIs("tab: special", SidebarClass::GetObjectTabIdx(AbstractType::Special, 0, 0), 1);
	CheckIs("tab: anything else", SidebarClass::GetObjectTabIdx(AbstractType::Anim, 0, 0), -1);
	// A building asks ObjectTypeClass::IsBuildCat5, which answers 0 for a
	// negative index: tab 0.
	CheckIs("tab: building without a type", SidebarClass::GetObjectTabIdx(AbstractType::Building, -1, 0), 0);
	CheckIs("tab: building type without a type", SidebarClass::GetObjectTabIdx(AbstractType::BuildingType, -1, 0), 0);

	CheckIs("type tab: infantry type", SidebarClass::GetObjectTabIdx(AbstractType::InfantryType, 0, false), 2);
	CheckIs("type tab: unit type", SidebarClass::GetObjectTabIdx(AbstractType::UnitType, 0, false), 3);
	CheckIs("type tab: aircraft type", SidebarClass::GetObjectTabIdx(AbstractType::AircraftType, 5, false), 3);
	CheckIs("type tab: building type", SidebarClass::GetObjectTabIdx(AbstractType::BuildingType, 4, false), 0);
	CheckIs("type tab: defense", SidebarClass::GetObjectTabIdx(AbstractType::BuildingType, 5, false), 1);
	CheckIs("type tab: an object kind is not a type", SidebarClass::GetObjectTabIdx(AbstractType::Infantry, 5, false), -1);
	CheckIs("type tab: a unit is not a type", SidebarClass::GetObjectTabIdx(AbstractType::Unit, 5, false), -1);

	TacticalClass::Instance = savedView;
	Unsorted::CurrentFrame = savedFrame;
}

void TestScenarioVariables()
{
	static ScenarioClass scenario;
	Check("global: starts clear", !scenario.GlobalVariables[3].Value && !scenario.VariablesChanged);
	Check("global: set answers the old value", !scenario.SetGlobalVariable(3, true));
	Check("global: set", scenario.GlobalVariables[3].Value && scenario.VariablesChanged);
	scenario.VariablesChanged = false;
	Check("global: the same value again", scenario.SetGlobalVariable(3, true));
	Check("global: no change, no flag", scenario.GlobalVariables[3].Value && !scenario.VariablesChanged);
	Check("global: cleared", scenario.SetGlobalVariable(3, false) && !scenario.GlobalVariables[3].Value
		&& scenario.VariablesChanged);
	scenario.VariablesChanged = false;
	Check("global: index 49", !scenario.SetGlobalVariable(49, true) && scenario.GlobalVariables[49].Value);
	scenario.VariablesChanged = false;
	Check("global: index 50 is refused", !scenario.SetGlobalVariable(50, true) && !scenario.VariablesChanged);
	Check("global: a negative index is refused", !scenario.SetGlobalVariable(static_cast<unsigned>(-1), true)
		&& !scenario.VariablesChanged);
	Check("global: the locals are untouched", !scenario.LocalVariables[0].Value);

	Check("local: set answers the old value", !scenario.SetLocalVariable(99, true));
	Check("local: set", scenario.LocalVariables[99].Value && scenario.VariablesChanged);
	scenario.VariablesChanged = false;
	Check("local: the same value again", scenario.SetLocalVariable(99, true) && !scenario.VariablesChanged);
	Check("local: index 100 is refused", !scenario.SetLocalVariable(100, true) && !scenario.VariablesChanged);
	Check("local: cleared", scenario.SetLocalVariable(99, false) && !scenario.LocalVariables[99].Value
		&& scenario.VariablesChanged);
}

void TestTrigger()
{
	static TriggerClass trigger;
	trigger.Enabled = true;
	trigger.Disable();
	Check("trigger: disabled", !trigger.Enabled);
	trigger.Disable();
	Check("trigger: stays disabled", !trigger.Enabled);
}

void TestSuperHelpers()
{
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 1000;
	CDTimerClass timer;
	timer.StartTime = 990;
	timer.TimeLeft = 25;
	SuperClass::PauseTimer(timer);
	Check("pause: keeps what is left", timer.StartTime == -1 && timer.TimeLeft == 15);
	SuperClass::PauseTimer(timer);
	Check("pause: a stopped timer is left alone", timer.StartTime == -1 && timer.TimeLeft == 15);
	timer.StartTime = 900;
	timer.TimeLeft = 100;
	SuperClass::PauseTimer(timer);
	Check("pause: run out exactly", timer.StartTime == -1 && timer.TimeLeft == 0);
	timer.StartTime = 900;
	timer.TimeLeft = 30;
	SuperClass::PauseTimer(timer);
	Check("pause: run out long ago", timer.StartTime == -1 && timer.TimeLeft == 0);

	timer.TimeLeft = 40;
	SuperClass::ResumeTimer(timer);
	Check("resume: starts now", timer.StartTime == 1000 && timer.TimeLeft == 40);
	Unsorted::CurrentFrame = 1010;
	SuperClass::ResumeTimer(timer);
	Check("resume: a running timer is left alone", timer.StartTime == 1000 && timer.TimeLeft == 40);

	DynamicVectorClass<SuperClass *> vector;
	SuperClass * const a = reinterpret_cast<SuperClass *>(0x1000);
	SuperClass * const b = reinterpret_cast<SuperClass *>(0x2000);
	SuperClass * const c = reinterpret_cast<SuperClass *>(0x3000);
	vector.AddItem(a);
	vector.AddItem(b);
	vector.AddItem(c);
	vector.AddItem(b);
	Check("remove: the first match", SuperClass::RemoveItem(vector, b) && vector.Count == 3
		&& vector.Items[0] == a && vector.Items[1] == c && vector.Items[2] == b);
	SuperClass * const missing = reinterpret_cast<SuperClass *>(0x4000);
	Check("remove: nothing to take", !SuperClass::RemoveItem(vector, missing) && vector.Count == 3);
	Check("remove: the last entry", SuperClass::RemoveItem(vector, b) && vector.Count == 2
		&& vector.Items[0] == a && vector.Items[1] == c);
	Check("remove: down to one", SuperClass::RemoveItem(vector, a) && vector.Count == 1 && vector.Items[0] == c);
	Check("remove: down to none", SuperClass::RemoveItem(vector, c) && vector.Count == 0);
	Check("remove: from an empty vector", !SuperClass::RemoveItem(vector, c));

	Unsorted::CurrentFrame = savedFrame;
}

void TestTiberium()
{
	TiberiumClass ** const savedItems = TiberiumClass::Array.Items;
	int const savedCount = TiberiumClass::Array.Count;
	static TiberiumClass ore;
	static TiberiumClass gems;
	static TiberiumClass * list[2] = {&ore, &gems};
	// ToSurfaceIndex with a map 10 wide: (7 - 10 - 1 + 9) * 10 +
	// ((7 - 9 - 1 + 10) >> 1) = 50 + 3 = 53.
	RectangleStruct const savedMap = MapClass::Instance.MapRect;
	MapClass::Instance.MapRect = RectangleStruct(0, 0, 10, 10);
	CellStruct const cell{7, 9};
	int const index = ToSurfaceIndex(cell);
	CheckIs("tiberium: the cell's index", index, 53);
	static bool oreCells[8192];
	static bool gemCells[8192];
	for (int i = 0; i < 8192; ++i) {
		oreCells[i] = true;
		gemCells[i] = true;
	}
	ore.SpreadLogic.CellIndexesWithTiberium = oreCells;
	gems.SpreadLogic.CellIndexesWithTiberium = gemCells;
	TiberiumClass::Array.Items = list;
	TiberiumClass::Array.Count = 2;
	TiberiumClass::ClearSpreadCell(cell);
	bool onlyThatOne = true;
	for (int i = 0; i < 8192; ++i) {
		if (oreCells[i] != (i != index) || gemCells[i] != (i != index)) {
			onlyThatOne = false;
		}
	}
	Check("tiberium: the cell's byte is cleared in every type", onlyThatOne);
	// No types: nothing happens.
	oreCells[index] = true;
	TiberiumClass::Array.Count = 0;
	TiberiumClass::ClearSpreadCell(cell);
	Check("tiberium: no types", oreCells[index]);
	ore.SpreadLogic.CellIndexesWithTiberium = nullptr;
	gems.SpreadLogic.CellIndexesWithTiberium = nullptr;
	TiberiumClass::Array.Items = savedItems;
	TiberiumClass::Array.Count = savedCount;
	MapClass::Instance.MapRect = savedMap;
}

void TestCellToCoords()
{
	CoordStruct coords{1, 2, 3};
	CellStruct const cell{5, -2};
	CoordStruct * const answered = CellToCoords(&coords, cell, 416);
	Check("cell to coords: answers the buffer", answered == &coords);
	Check("cell to coords: the middle of the cell", coords.X == 5 * 256 + 128 && coords.Y == -2 * 256 + 128
		&& coords.Z == 416);
}

// A techno whose selection only notes that it was asked.
struct Selectable : FakeTechno
{
	bool Select() override
	{
		++Asked;
		IsSelected = true;
		return true;
	}
	int Asked = 0;
};

void TestPlanningSelect()
{
	bool const savedMode = PlanningNodeClass::PlanningModeActive;
	static Selectable owner;
	static Selectable first;
	static Selectable second;
	second.IsSelected = true;
	PlanningMemberClass members[2];
	members[0].Owner = &first;
	members[1].Owner = &second;
	PlanningNodeClass * const early = new PlanningNodeClass;
	PlanningNodeClass * const last = new PlanningNodeClass;
	PlanningMemberClass earlyMember;
	static Selectable earlyOwner;
	earlyMember.Owner = &earlyOwner;
	early->PlanningMembers.AddItem(&earlyMember);
	for (PlanningMemberClass & member : members) {
		last->PlanningMembers.AddItem(&member);
	}
	PlanningTokenClass * const token = new PlanningTokenClass(&owner);
	token->PlanningNodes.AddItem(early);
	token->PlanningNodes.AddItem(last);

	PlanningNodeClass::PlanningModeActive = true;
	owner.SelectPlanningNodeMembers();
	Check("plan: no token, nothing", first.Asked == 0 && !PlanningNodeClass::SelectingMembers);
	owner.SetPlanningToken(token);
	PlanningNodeClass::PlanningModeActive = false;
	owner.SelectPlanningNodeMembers();
	Check("plan: outside planning mode, nothing", first.Asked == 0);
	PlanningNodeClass::PlanningModeActive = true;
	PlanningNodeClass::SelectingMembers = true;
	owner.SelectPlanningNodeMembers();
	Check("plan: already at work, nothing", first.Asked == 0 && PlanningNodeClass::SelectingMembers);
	PlanningNodeClass::SelectingMembers = false;
	owner.SelectPlanningNodeMembers();
	Check("plan: the last node's unselected members", first.Asked == 1 && first.IsSelected && second.Asked == 0);
	Check("plan: not the earlier node's", earlyOwner.Asked == 0);
	Check("plan: the flag is cleared again", !PlanningNodeClass::SelectingMembers);
	// A token without nodes.
	token->PlanningNodes.Count = 0;
	first.IsSelected = false;
	owner.SelectPlanningNodeMembers();
	Check("plan: no nodes, nothing", first.Asked == 1);

	// (The nodes and the token are left alone: their destructors are the
	// planning code's own and want members made by it.)
	owner.SetPlanningToken(nullptr);
	early->PlanningMembers.Clear();
	last->PlanningMembers.Clear();
	second.IsSelected = false;
	PlanningNodeClass::PlanningModeActive = savedMode;
}

// TechnoTypeClass is abstract (WhatAmI); a concrete kind for the tests.
class PlainTechnoType : public TechnoTypeClass
{
public:
	PlainTechnoType() = default;
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
};

void TestBecomeUntargetable()
{
	static PlainTechnoType type;
	static FakeTechno victim;
	static FakeTechno bystander;
	static FakeTechno shooter;
	static FakeTechno other;
	static FakeTechno striker;
	static FakeAircraft patrol;
	static FakeAircraft hunter;
	static TeamClass team;
	static TeamClass otherTeam;

	shooter.Target = &victim;
	other.Target = &bystander;
	striker.Target = &victim;
	striker.TypePtr = &type;
	static AirstrikeClass strike(&striker);
	striker.Airstrike = &strike;
	strike.Target = &victim;
	patrol.Target = &victim;
	patrol.CurrentMission = Mission::Patrol;
	patrol.MissionStatus = 7;
	patrol.IsLocked = true;
	hunter.Target = &victim;
	hunter.CurrentMission = Mission::Hunt;
	hunter.MissionStatus = 7;
	hunter.IsLocked = true;
	// The default constructor does not list a team; the walk is over
	// TeamClass::Array.
	int const savedTeams = TeamClass::Array.Count;
	TeamClass::Array.AddItem(&team);
	TeamClass::Array.AddItem(&otherTeam);
	team.QueuedFocus = &victim;
	team.Focus = &bystander;
	otherTeam.QueuedFocus = &bystander;
	otherTeam.Focus = &victim;
	victim.Health = 10;
	victim.IsAlive = true;

	TechnoClass::BecomeUntargetable(&victim);
	Check("untargetable: the shooter drops it", shooter.TargetsSet == 1 && shooter.LastTargetSet == nullptr);
	Check("untargetable: another target is kept", other.TargetsSet == 0);
	Check("untargetable: an air strike on a live techno keeps it", striker.TargetsSet == 0);
	Check("untargetable: a patrolling aircraft restarts", patrol.TargetsSet == 1 && patrol.MissionStatus == 0
		&& !patrol.IsLocked);
	Check("untargetable: another mission keeps its status", hunter.TargetsSet == 1 && hunter.MissionStatus == 7
		&& hunter.IsLocked);
	Check("untargetable: teams forget it", team.QueuedFocus == nullptr && team.Focus == &bystander
		&& otherTeam.QueuedFocus == &bystander && otherTeam.Focus == nullptr);

	// A dead victim: the air strike's owner lets go too.
	victim.IsAlive = false;
	TechnoClass::BecomeUntargetable(&victim);
	Check("untargetable: an air strike on a dead techno lets go", striker.TargetsSet == 1);
	victim.IsAlive = true;
	victim.Health = 0;
	TechnoClass::BecomeUntargetable(&victim);
	Check("untargetable: no health left", striker.TargetsSet == 2);
	victim.Health = 10;

	// A suspended mission comes back first (slot 126), which hands the
	// old target over; the victim is then no longer the target.
	shooter.TargetsSet = 0;
	shooter.Target = &victim;
	shooter.CurrentMission = Mission::Attack;
	shooter.SuspendedMission = Mission::Guard;
	shooter.LastTarget = &bystander;
	TechnoClass::BecomeUntargetable(&victim);
	Check("untargetable: the mission is brought back", shooter.CurrentMission == Mission::Guard
		&& shooter.SuspendedMission == Mission::None);
	Check("untargetable: the old target is handed back, then the victim dropped",
		shooter.TargetsSet == 2 && shooter.LastTargetSet == nullptr);

	// Null: technos aiming at nothing are told to drop nothing.
	other.Target = nullptr;
	other.TargetsSet = 0;
	TechnoClass::BecomeUntargetable(nullptr);
	Check("untargetable: null matches the idle", other.TargetsSet == 1 && other.LastTargetSet == nullptr);

	for (FakeTechno * techno : {&shooter, &other, &striker}) {
		techno->Target = nullptr;
		techno->LastTarget = nullptr;
	}
	striker.Airstrike = nullptr;
	strike.Target = nullptr;
	patrol.Target = nullptr;
	hunter.Target = nullptr;
	team.Focus = nullptr;
	otherTeam.QueuedFocus = nullptr;
	while (TeamClass::Array.Count > savedTeams) {
		TeamClass::Array.RemoveItem(TeamClass::Array.Count - 1);
	}
}

} // namespace

int main()
{
	// The type destructors announce the death (wave 12t), and
	// RulesClass::PointerGotInvalid hears it: rules that outlive every
	// type, never deleted.
	RulesClass::Instance = new RulesClass;
	TestRadar();
	TestStorage();
	TestScriptAndTeam();
	TestColors();
	TestTactical();
	TestSidebar();
	TestScenarioVariables();
	TestTrigger();
	TestSuperHelpers();
	TestTiberium();
	TestCellToCoords();
	TestPlanningSelect();
	TestBecomeUntargetable();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
