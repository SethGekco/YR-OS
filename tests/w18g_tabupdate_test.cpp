// The map object's update from the scroll layer down to the sidebar's
// strips (wave 18g): ScrollClass::Update, TabClass::Update,
// SidebarClass::Update and StripClass::AI, on the wave 10a world.
// Expected values by hand from the disassembly.
//
// The callees that were seams are converted since wave 18b: the command
// bar's TypeSelect button (Game::TypeSelect 0x732950, seen by the last
// selection command it leaves, 2), the sidebar tab's object
// (Game::SetSidebarTabObject 0x734250, TechnoClass::SidebarTabObjects) and
// a factory's hold (FactoryClass::IsOnHold 0x4C9C50, its OnHold flag). The command bar's other
// commands (UICmnds.cpp, wave 17b) are real: what they do to recorders (as
// w17u_uicommands_test's) is what is checked. The sounds go through
// VocClass::PlayGlobal with the voices off and the EVA has no stream, so
// neither is seen. The sidebar's update ends with the power bar's, which
// ends with the radar's (real since wave 18g): each radar update lets the
// voices speak again (VoxClass::Enable), one off DisableCount, which
// counts them (as w15g_power_test).
// VERIFIES 0x6922E0
// VERIFIES 0x6D0680
// VERIFIES 0x6A7780
// VERIFIES 0x6A8B30
#include "w10a_world.h"
#include "w12a_typerules.h"
#include "w15g_tabstage.h"

#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "convert/colorscheme.h"
#include "display/displayclass.h"
#include "event/eventclass.h"
#include "factory/factoryclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "game/typeselecting.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "planning/planningtokenclass.h"
#include "platform/keyboard.h"
#include "power/powerclass.h"
#include "runtime/pending.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"
#include "ui/shapebuttonclass.h"
#include "ui/tooltipmanager.h"
#include "ui/wwmouseclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>
#include <vector>

using namespace W10a;

namespace {

World * world = nullptr;
HouseClass * player = nullptr;
HouseTypeClass * country = nullptr;

int const Frame = 123;

// The mouse: what the scroll layer's TrackMouse asks, and whether the
// tab layer had queued its event by then.
struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void ShowCursor() override {}
	void GetCoords(Point2D * buffer) const override
	{
		++Asked;
		QueuedBefore = EventClass::OutList.Count != 0;
		*buffer = Point2D{0, 0};
	}
	mutable int Asked = 0;
	mutable bool QueuedBefore = false;
};

Mouse * mouse = nullptr;

// A selected object and team member: a foot of the kind Aircraft (no Unit
// or Infantry cast) that answers yes and records what it is asked, as
// w17u_uicommands_test's recorders. Select and Deselect put it into the
// selection and take it out.
struct Member : FakeFoot
{
	Member() : FakeFoot(AbstractType::Aircraft) {}
	bool IsControllable() const override { return true; }
	bool IsActive() const override { return true; }
	bool vt_entry_310() const override { return true; }
	bool CanDeploySlashUnload() const override { return true; }
	bool CanAttackOnTheMove() const override { return true; }
	CellClass * GetCellAgain() const override { return nullptr; }
	bool ClickedEvent(EventType type) override
	{
		Events.push_back(type);
		return true;
	}
	bool ClickedMission(Mission mission, AbstractClass *, AbstractClass *, AbstractClass *) override
	{
		Missions.push_back(mission);
		return true;
	}
	bool Select() override
	{
		++Selects;
		IsSelected = true;
		ObjectClass * const self = this;
		ObjectClass::CurrentObjects.AddItem(self);
		return true;
	}
	void Deselect() override
	{
		IsSelected = false;
		ObjectClass * const self = this;
		int const index = ObjectClass::CurrentObjects.FindItemIndex(self);
		if (index >= 0) {
			ObjectClass::CurrentObjects.RemoveItem(index);
		}
	}
	void Forget()
	{
		Events.clear();
		Missions.clear();
		Selects = 0;
		Group = -1;
		IsSelected = false;
		InLimbo = false;
	}
	std::vector<EventType> Events;
	std::vector<Mission> Missions;
	int Selects = 0;
};

void ClearOut()
{
	EventClass::OutList.Count = 0;
	EventClass::OutList.Head = 0;
	EventClass::OutList.Tail = 0;
}

EventClass const & Out(int index)
{
	return EventClass::OutList[index];
}

bool Listed(GadgetClass const * gadget)
{
	for (GadgetClass * at = DisplayClass::Buttons; at != nullptr; at = at->GetNext()) {
		if (at == gadget) {
			return true;
		}
	}
	return false;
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

void Expired(CDTimerClass & timer)
{
	timer.StartTime = -1;
	timer.TimeLeft = 0;
}

// Every strip at rest (nothing pending, sliding, staged, listed or built),
// no tab button flashing, the redraw flags clear and the event queue
// empty.
void Calm()
{
	TabClass & tab = TabClass::Instance;
	for (int k = 0; k < 4; ++k) {
		StripClass & strip = tab.Tabs[k];
		strip.Index = k;
		strip.AllowedToDraw = false;
		strip.NeedsRedraw = false;
		strip.unknown_3D = 0;
		strip.unknown_3E = 0;
		strip.unknown_3F = 0;
		strip.unknown_40 = 0xFFFFFFFFu;
		strip.TopRowIndex = 0;
		strip.unknown_48 = 0;
		strip.unknown_4C = 0;
		strip.CameoCount = 0;
		strip.Progress = StageClass{};
		for (BuildType & cameo : strip.Cameos) {
			cameo.ItemIndex = 0;
			cameo.ItemType = AbstractType::None;
			cameo.CurrentFactory = nullptr;
			cameo.unknown_10 = 0;
			cameo.Progress = StageClass{};
		}
		ShapeButtonClass & button = SidebarClass::TabButtons[k];
		button.FlashDelay = 0;
		button.FlashCounter = 0;
		button.IsToFlash = false;
	}
	tab.unknown_53A0 = 0;
	tab.SidebarNeedsRedraw = false;
	tab.SidebarBackgroundNeedsRedraw = false;
	SidebarClass::ActiveStripChanged = false;
	world->Tactical.Redrawing = false;
	HouseClass::Observer = nullptr;
	ClearOut();
}

// The redraws a changed strip asks for: the sidebar, the shown strip
// (ActiveTabIndex), this one, the background and the strip's surface.
bool RedrawnFor(StripClass const & strip)
{
	TabClass const & tab = TabClass::Instance;
	return strip.NeedsRedraw && tab.SidebarNeedsRedraw && tab.Tabs[tab.ActiveTabIndex].NeedsRedraw
		&& tab.SidebarBackgroundNeedsRedraw && SidebarClass::ActiveStripChanged && world->Tactical.Redrawing;
}

bool NotRedrawn(StripClass const & strip)
{
	TabClass const & tab = TabClass::Instance;
	return !strip.NeedsRedraw && !tab.SidebarNeedsRedraw && !SidebarClass::ActiveStripChanged;
}

int const NoKey = 0;
Point2D const Nowhere{0, 0};

// The scroll slide, a row per pending step (4 rows of 2 cameos shown;
// CameoRowSpacing 50, a step of 20).
void TestScroll()
{
	TabClass & tab = TabClass::Instance;
	StripClass & strip = tab.Tabs[2];
	Calm();
	Check("quiet: nothing changed", !strip.AI(NoKey, Nowhere) && NotRedrawn(strip));

	// No more cameos than shown: the pending steps dropped.
	strip.CameoCount = 8;
	strip.unknown_48 = 2;
	Check("scroll, all shown: dropped", !strip.AI(NoKey, Nowhere) && strip.unknown_48 == 0 && strip.unknown_3F == 0);

	// Down: one step taken, the slide from 50 by 20.
	strip.CameoCount = 20;
	strip.unknown_48 = 2;
	bool changed = strip.AI(NoKey, Nowhere);
	Check("down: a step begun", changed && strip.unknown_48 == 1 && strip.unknown_3E == 1 && strip.unknown_3F == 1
		&& strip.unknown_4C == 30 && strip.TopRowIndex == 0);
	Check("down: redrawn", RedrawnFor(strip) && tab.Tabs[0].NeedsRedraw);
	Calm();
	strip.CameoCount = 20;
	strip.unknown_48 = 1;
	strip.unknown_3E = 1;
	strip.unknown_3F = 1;
	strip.unknown_4C = 30;
	Check("down: sliding", strip.AI(NoKey, Nowhere) && strip.unknown_4C == 10 && strip.unknown_3F == 1
		&& strip.unknown_48 == 1);
	Check("down: the row reached", strip.AI(NoKey, Nowhere) && strip.unknown_3F == 0 && strip.unknown_4C == 0
		&& strip.TopRowIndex == 1 && strip.unknown_48 == 1);
	Check("down: the next step", strip.AI(NoKey, Nowhere) && strip.unknown_48 == 0 && strip.unknown_4C == 30
		&& strip.unknown_3F == 1);
	// At the bottom ((6 + 4) * 2 of 20): dropped.
	Calm();
	strip.CameoCount = 20;
	strip.TopRowIndex = 6;
	strip.unknown_48 = 1;
	Check("down at the bottom: dropped", !strip.AI(NoKey, Nowhere) && strip.unknown_48 == 0 && strip.TopRowIndex == 6);

	// Up: the row at once, then the slide up from 0 by 20.
	strip.TopRowIndex = 2;
	strip.unknown_48 = static_cast<unsigned>(-2);
	Check("up: a step begun", strip.AI(NoKey, Nowhere) && strip.unknown_48 == static_cast<unsigned>(-1)
		&& strip.unknown_3E == 0 && strip.unknown_3F == 1 && strip.TopRowIndex == 1 && strip.unknown_4C == 20);
	Check("up: sliding", strip.AI(NoKey, Nowhere) && strip.unknown_4C == 40);
	Check("up: the row reached", strip.AI(NoKey, Nowhere) && strip.unknown_3F == 0 && strip.unknown_4C == 0
		&& strip.TopRowIndex == 1);
	Check("up: the next step", strip.AI(NoKey, Nowhere) && strip.TopRowIndex == 0 && strip.unknown_48 == 0
		&& strip.unknown_4C == 20);
	Calm();
	strip.CameoCount = 20;
	strip.unknown_48 = static_cast<unsigned>(-1);
	Check("up at the top: dropped", !strip.AI(NoKey, Nowhere) && strip.unknown_48 == 0 && strip.unknown_3F == 0);

	// The observer: a player a row, half the rows (2), the players
	// counted.
	HouseClass::Observer = player;
	tab.DiplomacyNumHouses = 5; // ObserverRowCount
	strip.CameoCount = 0;
	strip.unknown_48 = 1;
	Check("observer: a step down", strip.AI(NoKey, Nowhere) && strip.unknown_48 == 0 && strip.unknown_4C == 30
		&& strip.unknown_3F == 1);
	Calm();
	HouseClass::Observer = player;
	strip.TopRowIndex = 3;
	strip.unknown_48 = 1;
	Check("observer: at the bottom (3 + 2 of 5)", !strip.AI(NoKey, Nowhere) && strip.unknown_48 == 0);
	tab.DiplomacyNumHouses = 2;
	strip.TopRowIndex = 0;
	strip.unknown_48 = 1;
	Check("observer: all shown", !strip.AI(NoKey, Nowhere) && strip.unknown_48 == 0);
	tab.DiplomacyNumHouses = 0;
	Calm();
}

// The strip's own stage, and the sidebar's redraw deadline.
void TestStage()
{
	TabClass & tab = TabClass::Instance;
	StripClass & strip = tab.Tabs[2];
	Calm();
	strip.unknown_40 = 0;
	strip.Progress.Rate = 3;
	strip.Progress.Step = 2;
	strip.Progress.Value = 2;
	Expired(strip.Progress.Timer);
	Check("stage: a step", strip.AI(NoKey, Nowhere) && strip.Progress.Value == 4 && strip.Progress.HasChanged
		&& strip.Progress.Timer.StartTime == Frame && strip.Progress.Timer.TimeLeft == 3);
	Check("stage: waiting", !strip.AI(NoKey, Nowhere) && !strip.Progress.HasChanged && strip.Progress.Value == 4);
	strip.Progress.Value = 5;
	Expired(strip.Progress.Timer);
	Check("stage: done at 7", strip.AI(NoKey, Nowhere) && strip.Progress.Value == 0 && strip.Progress.Rate == 0
		&& strip.Progress.Timer.TimeLeft == 0 && strip.Progress.Timer.StartTime == Frame
		&& strip.unknown_40 == 0xFFFFFFFFu);
	strip.Progress.Rate = 3;
	Expired(strip.Progress.Timer);
	// Stopped (-1): not run, HasChanged left as the last step set it.
	Check("stage: stopped (-1)", !strip.AI(NoKey, Nowhere) && strip.Progress.Value == 0 && strip.Progress.HasChanged
		&& strip.Progress.Rate == 3);
	Calm();

	tab.unknown_53A0 = Frame + 1;
	Check("deadline ahead: changed", strip.AI(NoKey, Nowhere) && RedrawnFor(strip));
	Calm();
	tab.unknown_53A0 = Frame;
	Check("deadline now: not", !strip.AI(NoKey, Nowhere));
	Calm();
}

// The first two tabs flash while a superweapon of the player's should
// flash or a building is done; the flash is no change of the strip's.
void TestFlash(FakeBuilding & building, FakeUnit & unit)
{
	TabClass & tab = TabClass::Instance;
	Calm();
	static SuperWeaponTypeClass * const kind = new SuperWeaponTypeClass;
	static SuperClass * const weapon = new SuperClass;
	weapon->Type = kind;
	weapon->IsReady = true;
	kind->FlashSidebarTabFrames = -1;
	SuperClass * supers[2] = {nullptr, weapon};
	LentArray<SuperClass *> lent(player->Supers, supers, 2);

	// Frame 123: 7 frames to the next tenth, starting unflashed (frame 130
	// is in an odd tenth).
	StripClass & first = tab.Tabs[0];
	first.CameoCount = 2;
	first.Cameos[0].ItemType = AbstractType::Special;
	first.Cameos[0].ItemIndex = 0; // no weapon there
	first.Cameos[1].ItemType = AbstractType::Special;
	first.Cameos[1].ItemIndex = 1;
	ShapeButtonClass & firstButton = SidebarClass::TabButtons[0];
	Check("flash: not a change", !first.AI(NoKey, Nowhere));
	Check("flash: the tab button", firstButton.FlashDelay == 10 && firstButton.FlashCounter == 17
		&& !firstButton.IsToFlash);
	Check("flash: the background redrawn", tab.SidebarBackgroundNeedsRedraw && world->Tactical.Redrawing
		&& !tab.SidebarNeedsRedraw);
	// The weapon not ready: stopped.
	weapon->IsReady = false;
	first.AI(NoKey, Nowhere);
	Check("flash: stopped", firstButton.FlashDelay == 0 && firstButton.FlashCounter == 0);
	weapon->IsReady = true;

	// The second tab: a factory holding a finished building.
	FactoryClass * const factory = new FactoryClass;
	factory->Object = &building;
	factory->Production.Value = FactoryClass::StepCount;
	StripClass & second = tab.Tabs[1];
	second.CameoCount = 1;
	second.Cameos[0].ItemType = AbstractType::BuildingType;
	second.Cameos[0].CurrentFactory = factory;
	ShapeButtonClass & secondButton = SidebarClass::TabButtons[1];
	second.AI(NoKey, Nowhere);
	Check("flash: a finished building", secondButton.FlashDelay == 10 && secondButton.FlashCounter == 17);
	// A finished unit, or a building not finished: no flash.
	factory->Object = &unit;
	second.AI(NoKey, Nowhere);
	Check("flash: not for a unit", secondButton.FlashDelay == 0);
	factory->Object = &building;
	factory->Production.Value = FactoryClass::StepCount - 1;
	second.AI(NoKey, Nowhere);
	Check("flash: not before it is done", secondButton.FlashDelay == 0);

	// The third tab never flashes or stops.
	StripClass & third = tab.Tabs[2];
	third.CameoCount = 1;
	third.Cameos[0] = second.Cameos[0];
	factory->Production.Value = FactoryClass::StepCount;
	SidebarClass::TabButtons[2].FlashDelay = 5;
	third.AI(NoKey, Nowhere);
	Check("flash: not the third tab's", SidebarClass::TabButtons[2].FlashDelay == 5);
	factory->Object = nullptr; // kept: its destructor would abandon the building
	Calm();
}

// What the factories finished, with unknown_3D set.
void TestFinished(FakeBuilding & building, FakeUnit & unit, FakeUnit & boat)
{
	TabClass & tab = TabClass::Instance;
	StripClass & strip = tab.Tabs[2];
	Calm();
	// The finished building's type: no defense (BuildCat 0), so the
	// building becomes the first tab's object.
	static BuildingTypeClass * const kind = new BuildingTypeClass; // kept
	BuildingTypeClass * const savedType = building.Type;
	building.Type = kind;
	TechnoClass::SidebarTabObjects[0] = nullptr;
	TechnoClass::SidebarTabObjects[1] = nullptr;

	FactoryClass * factories[5];
	for (FactoryClass *& factory : factories) {
		factory = new FactoryClass; // kept: no object for the destructor
		factory->IsDifferent = true;
		factory->Production.Value = FactoryClass::StepCount;
	}
	factories[0]->Object = &unit;
	factories[1]->Object = &building;
	factories[2]->Object = &boat;
	factories[3]->Object = &unit;
	factories[3]->Production.Value = 10; // not done
	factories[4]->Object = &unit;
	factories[4]->IsDifferent = false; // nothing new
	strip.CameoCount = 5;
	for (int i = 0; i < 5; ++i) {
		strip.Cameos[i].CurrentFactory = factories[i];
		strip.Cameos[i].unknown_10 = 3;
	}
	strip.unknown_3D = 1;
	Unsorted::CurrentFrame = Frame;
	CellStruct const zero{InitialValues::g_b07dd8, InitialValues::g_b07dda};
	bool const changed = strip.AI(NoKey, Nowhere);
	Check("finished: changed", changed && RedrawnFor(strip));
	Check("finished: two placed", EventClass::OutList.Count == 2);
	Check("finished: the unit's Place event", Out(0).Type == EventType::Place && Out(0).HouseIndex == 2
		&& Out(0).Place.RTTIType == static_cast<int>(AbstractType::Unit) && Out(0).Place.HeapID == -1
		&& Out(0).Place.IsNaval == 0 && Out(0).Place.Location == zero && Out(0).Frame == static_cast<unsigned>(Frame));
	Check("finished: the boat's, naval", Out(1).Type == EventType::Place && Out(1).Place.IsNaval == 1);
	Check("finished: the placed cameos cleared", strip.Cameos[0].unknown_10 == 0 && strip.Cameos[2].unknown_10 == 0
		&& strip.Cameos[1].unknown_10 == 3 && strip.Cameos[3].unknown_10 == 3 && strip.Cameos[4].unknown_10 == 3);
	Check("finished: the building to the tab", TechnoClass::SidebarTabObjects[0] == &building
		&& TechnoClass::SidebarTabObjects[1] == nullptr);
	TechnoClass::SidebarTabObjects[0] = nullptr;
	Check("finished: the changes taken", !factories[0]->IsDifferent && !factories[1]->IsDifferent
		&& !factories[3]->IsDifferent && !factories[4]->IsDifferent);

	// Only a change not done: changed, nothing placed.
	Calm();
	strip.CameoCount = 5;
	for (int i = 0; i < 5; ++i) {
		strip.Cameos[i].CurrentFactory = factories[i];
	}
	strip.unknown_3D = 1;
	factories[3]->IsDifferent = true;
	Check("finished: a change only", strip.AI(NoKey, Nowhere) && EventClass::OutList.Count == 0
		&& TechnoClass::SidebarTabObjects[0] == nullptr);
	// unknown_3D clear: the factories not asked.
	factories[0]->IsDifferent = true;
	strip.unknown_3D = 0;
	Check("finished: not looked at", !strip.AI(NoKey, Nowhere) && factories[0]->IsDifferent
		&& EventClass::OutList.Count == 0);
	for (FactoryClass * factory : factories) {
		factory->Object = nullptr;
		factory->IsDifferent = false;
	}
	building.Type = savedType;
	Calm();
}

// The cameos being built (unknown_10 1) follow their factories.
void TestBuilding()
{
	TabClass & tab = TabClass::Instance;
	StripClass & strip = tab.Tabs[2];
	Calm();
	FactoryClass * const idle = new FactoryClass; // rate 0
	FactoryClass * const holding = new FactoryClass;
	FactoryClass * const suspended = new FactoryClass;
	FactoryClass * const running = new FactoryClass;
	holding->Production.Rate = 5;
	suspended->Production.Rate = 5;
	suspended->IsSuspended = true;
	running->Production.Rate = 5;
	holding->OnHold = true;

	strip.CameoCount = 7;
	for (int i = 0; i < 7; ++i) {
		BuildType & cameo = strip.Cameos[i];
		cameo.unknown_10 = 1;
		cameo.Progress.Rate = 2;
		cameo.Progress.Step = 3;
		cameo.Progress.Value = 20;
		cameo.Progress.HasChanged = true;
		Expired(cameo.Progress.Timer);
	}
	strip.Cameos[0].Progress.Value = 10;
	strip.Cameos[1].Progress.Value = 0x33;
	strip.Cameos[2].CurrentFactory = idle;
	strip.Cameos[3].CurrentFactory = holding;
	strip.Cameos[4].CurrentFactory = suspended;
	strip.Cameos[5].CurrentFactory = running;
	strip.Cameos[5].Progress.Timer.StartTime = Frame;
	strip.Cameos[5].Progress.Timer.TimeLeft = 4;
	strip.Cameos[6].unknown_10 = 2;

	Check("building: changed", strip.AI(NoKey, Nowhere) && RedrawnFor(strip));
	StageClass const & a = strip.Cameos[0].Progress;
	Check("building: a step", a.Value == 13 && a.HasChanged && a.Rate == 2 && a.Timer.StartTime == Frame
		&& a.Timer.TimeLeft == 2);
	StageClass const & b = strip.Cameos[1].Progress;
	Check("building: past 0x34, stopped", b.Value == 0x36 && b.HasChanged && b.Rate == 0 && b.Timer.TimeLeft == 0
		&& b.Timer.StartTime == Frame);
	bool stopped = true;
	for (int i = 2; i <= 4; ++i) {
		StageClass const & c = strip.Cameos[i].Progress;
		stopped = stopped && c.Value == 0 && c.Rate == 0 && !c.HasChanged && c.Timer.StartTime == Frame
			&& c.Timer.TimeLeft == 0;
	}
	Check("building: no rate, on hold or suspended: waiting at 0", stopped);
	StageClass const & e = strip.Cameos[5].Progress;
	Check("building: its timer running", e.Value == 20 && !e.HasChanged && e.Rate == 2);
	StageClass const & f = strip.Cameos[6].Progress;
	Check("building: another state untouched", f.Value == 20 && f.HasChanged);
	Calm();
}

// The observer's rows, while the strip is drawn for the observer.
void TestObserverRows()
{
	TabClass & tab = TabClass::Instance;
	StripClass & strip = tab.Tabs[3];
	Calm();
	static char light[] = "LightGrey";
	static char grey[] = "Grey";
	static char own[] = "Own"; // every scheme of the game has a name (_stricmp reads it)
	static ColorScheme * const ownScheme = new ColorScheme; // kept: the array holds them
	static ColorScheme * const greyScheme = new ColorScheme;
	static ColorScheme * const lightScheme = new ColorScheme;
	ownScheme->ID = own;
	greyScheme->ID = grey;
	lightScheme->ID = light;
	static HouseClass * const red = new HouseClass;
	static HouseClass * const beaten = new HouseClass;
	red->Type = country;
	beaten->Type = country;
	red->ColorSchemeIndex = ownScheme->ArrayIndex - 1;
	red->KilledUnitsOfHouses[0] = 2;
	red->KilledUnitsOfHouses[19] = 1;
	red->KilledBuildingsOfHouses[5] = 3;
	red->OwnedAircraft = 1;
	red->OwnedInfantry = 2;
	red->OwnedBuildings = 3;
	red->OwnedUnits = 4;
	red->Balance = 700;
	beaten->Defeated = true;
	beaten->Balance = -50;
	beaten->KilledBuildingsOfHouses[0] = 4;
	player->Balance = 30;

	HouseClass::Observer = player;
	strip.AllowedToDraw = true;
	tab.DiplomacyNumHouses = 4;
	tab.DiplomacyHouses[0] = red;
	tab.DiplomacyHouses[1] = nullptr;
	tab.DiplomacyHouses[2] = beaten;
	tab.DiplomacyHouses[3] = player;
	for (int row = 0; row < 4; ++row) {
		tab.DiplomacyKills[row] = 0;
		tab.DiplomacyOwned[row] = 0;
		tab.DiplomacyPowerDrain[row] = 0;
		tab.DiplomacyColors[row] = nullptr;
	}
	tab.DiplomacyKills[1] = 99; // an empty row is not touched
	tab.unknown_550C = 1;
	Check("rows: changed", strip.AI(NoKey, Nowhere) && RedrawnFor(strip));
	Check("rows: the first", tab.DiplomacyKills[0] == 6 && tab.DiplomacyOwned[0] == 10
		&& tab.DiplomacyPowerDrain[0] == 700 && tab.DiplomacyColors[0] == ownScheme);
	Check("rows: no house, untouched", tab.DiplomacyKills[1] == 99 && tab.DiplomacyColors[1] == nullptr);
	Check("rows: the defeated, grey, no credits", tab.DiplomacyKills[2] == 4 && tab.DiplomacyPowerDrain[2] == 0
		&& tab.DiplomacyColors[2] == greyScheme);
	Check("rows: the observer, light grey", tab.DiplomacyPowerDrain[3] == 30 && tab.DiplomacyColors[3] == lightScheme);
	Check("rows: the ladder flag cleared (not an internet game)", tab.unknown_550C == 0);

	// The same again: nothing.
	Calm();
	HouseClass::Observer = player;
	strip.AllowedToDraw = true;
	Check("rows: unchanged", !strip.AI(NoKey, Nowhere));
	// A colour alone differing: that row redone.
	tab.DiplomacyColors[2] = ownScheme;
	Check("rows: a colour", strip.AI(NoKey, Nowhere) && tab.DiplomacyColors[2] == greyScheme);
	// More credits: redone.
	Calm();
	HouseClass::Observer = player;
	strip.AllowedToDraw = true;
	red->Balance = 800;
	Check("rows: the credits", strip.AI(NoKey, Nowhere) && tab.DiplomacyPowerDrain[0] == 800);
	// Not drawn, or not the observer: not looked at.
	Calm();
	HouseClass::Observer = player;
	red->Balance = 900;
	Check("rows: not drawn", !strip.AI(NoKey, Nowhere) && tab.DiplomacyPowerDrain[0] == 800);
	HouseClass::Observer = nullptr;
	strip.AllowedToDraw = true;
	Check("rows: not the observer", !strip.AI(NoKey, Nowhere) && tab.DiplomacyPowerDrain[0] == 800);
	tab.DiplomacyNumHouses = 0;
	player->Balance = 0;
	Calm();
}

// The sidebar's update, the strips at rest.
void TestSidebar()
{
	TabClass & tab = TabClass::Instance;
	DisplayClass & display = DisplayClass::Instance;
	int const savedDisable = VoxClass::DisableCount;
	VoxClass::DisableCount = 100;
	auto const radar = [] { return 100 - VoxClass::DisableCount; };
	// The stage's radar spy holds the radar in mode 4, whose update runs
	// the transmission instead (no VoxClass::Enable): mode 0 here.
	int const savedMode = RadarClass::Instance.unknown_14B0;
	RadarClass::Instance.unknown_14B0 = 0;
	Calm();

	// Armageddon with the sidebar hidden: no strip, no activation; only the
	// power bar's update and the radar's.
	tab.IsSidebarActive = false;
	Unsorted::ArmageddonMode = true;
	tab.Tabs[1].CameoCount = 20;
	tab.Tabs[1].unknown_48 = 1;
	tab.SidebarClass::Update(NoKey, Nowhere);
	Check("armageddon: no strip, not shown", tab.Tabs[1].unknown_48 == 1 && !tab.IsSidebarActive && radar() == 1);
	Unsorted::ArmageddonMode = false;
	tab.IsSidebarActive = true;
	// The strips' updates (the strip in the sidebar's frame).
	tab.SidebarClass::Update(NoKey, Nowhere);
	Check("strips: updated", tab.Tabs[1].unknown_48 == 0 && tab.Tabs[1].unknown_4C == 30 && radar() == 2);
	Calm();

	// The animation over the strips.
	static SHPStruct animation{};
	animation.Frames = 2;
	void * const savedAnimation = SidebarClass::unknown_B0B478;
	SidebarClass::unknown_B0B478 = &animation;
	tab.unknown_5398 = 1;
	tab.unknown_5394 = 1;
	tab.SidebarClass::Update(NoKey, Nowhere);
	Check("animation: a frame on", tab.unknown_5394 == 2 && tab.unknown_5398 == 1);
	tab.SidebarClass::Update(NoKey, Nowhere);
	Check("animation: past the last, done", tab.unknown_5394 == 0 && tab.unknown_5398 == 0);
	tab.unknown_5398 = -1;
	tab.unknown_5394 = 1;
	tab.SidebarClass::Update(NoKey, Nowhere);
	Check("animation: a frame back", tab.unknown_5394 == 0 && tab.unknown_5398 == -1);
	tab.SidebarClass::Update(NoKey, Nowhere);
	Check("animation: back past 0, done", tab.unknown_5394 == 0 && tab.unknown_5398 == 0);
	SidebarClass::unknown_B0B478 = savedAnimation;

	// The player's buildings: the first one redraws; none left, the cursor
	// set to the normal one.
	tab.unknown_bool_5514 = false;
	player->OwnedBuildings = 1;
	tab.SidebarClass::Update(NoKey, Nowhere);
	Check("buildings: some", tab.unknown_bool_5514 && tab.SidebarNeedsRedraw && world->Tactical.Redrawing);
	tab.SidebarNeedsRedraw = false;
	display.MouseCursorLastIndex = 77;
	tab.SidebarClass::Update(NoKey, Nowhere);
	Check("buildings: the same, nothing", !tab.SidebarNeedsRedraw && display.MouseCursorLastIndex == 77);
	player->OwnedBuildings = 0;
	tab.SidebarClass::Update(NoKey, Nowhere);
	Check("buildings: none, the normal cursor", !tab.unknown_bool_5514 && tab.SidebarNeedsRedraw
		&& display.MouseCursorLastIndex == 0);
	tab.SidebarNeedsRedraw = false;

	// The sell and repair buttons (the player has a building).
	player->OwnedBuildings = 1;
	tab.unknown_bool_5514 = true;
	display.SellMode = false;
	display.RepairMode = false;
	display.CurrentBuildingType = nullptr;
	int const sell = 0x8066;
	tab.SidebarClass::Update(sell, Nowhere);
	Check("sell: on", display.SellMode && !display.RepairMode);
	int const repair = 0x8065;
	tab.SidebarClass::Update(repair, Nowhere);
	Check("repair: on, sell off", display.RepairMode && !display.SellMode);
	// The buttons follow the modes: the sell button turned off, the repair
	// button kept.
	InitialValues::g_b07df8.IsOn = true;
	InitialValues::SidebarClass_ToggleRepairButton.IsOn = true;
	tab.SidebarClass::Update(NoKey, Nowhere);
	Check("buttons: sell off, repair kept", !InitialValues::g_b07df8.IsOn
		&& InitialValues::SidebarClass_ToggleRepairButton.IsOn);
	display.RepairMode = false;
	tab.SidebarClass::Update(NoKey, Nowhere);
	Check("buttons: repair off", !InitialValues::SidebarClass_ToggleRepairButton.IsOn);
	player->OwnedBuildings = 0;
	tab.unknown_bool_5514 = false;

	// A tab button: its strip shows (its first 8 cameo buttons listed).
	GadgetClass * const savedButtons = DisplayClass::Buttons;
	DisplayClass::Buttons = nullptr;
	tab.ActiveTabIndex = 0;
	tab.Tabs[0].AllowedToDraw = true;
	SidebarClass::TabButtons[0].IsOn = true;
	SidebarClass::TabButtons[2].IsOn = false;
	display.AddButton(&SelectClass::Buttons[0]);
	display.AddButton(&SelectClass::Buttons[59]);
	tab.Tabs[2].CameoCount = 9;
	InitialValues::g_b0b328.Disabled = true;
	InitialValues::g_b0b408.Disabled = true;
	int const third = 0x80CD;
	tab.SidebarClass::Update(third, Nowhere);
	Check("tab: the third shown", tab.ActiveTabIndex == 2 && tab.Tabs[2].AllowedToDraw && !tab.Tabs[0].AllowedToDraw
		&& SidebarClass::TabButtons[2].IsOn && !SidebarClass::TabButtons[0].IsOn);
	Check("tab: the old buttons off the list", !Listed(&SelectClass::Buttons[0]) && !Listed(&SelectClass::Buttons[59]));
	Check("tab: the new ones listed", Listed(&SelectClass::Buttons[120]) && Listed(&SelectClass::Buttons[127])
		&& !Listed(&SelectClass::Buttons[128]));
	Check("tab: the background, the scroll buttons", tab.SidebarBackgroundNeedsRedraw
		&& !InitialValues::g_b0b328.Disabled && !InitialValues::g_b0b408.Disabled);
	tab.SidebarBackgroundNeedsRedraw = false;
	tab.SidebarClass::Update(third, Nowhere);
	Check("tab: the same one, nothing", tab.ActiveTabIndex == 2 && !tab.SidebarBackgroundNeedsRedraw);
	for (int i = 0; i < 8; ++i) {
		display.RemoveButton(&SelectClass::Buttons[120 + i]);
	}
	DisplayClass::Buttons = savedButtons;

	// The scroll buttons (Shift or not): a page down while rows below hold
	// cameos; a page up unless at the top; a row each for the observer.
	StripClass & shown = tab.Tabs[2];
	shown.CameoCount = 20;
	InitialValues::g_b0b328.IsPressed = true;
	int const down = 0x8000 | static_cast<int>(InitialValues::g_b0b328.ID);
	tab.SidebarClass::Update(down, Nowhere);
	Check("scroll down: a page", shown.unknown_48 == 4 && !InitialValues::g_b0b328.IsPressed);
	shown.unknown_48 = 0;
	shown.TopRowIndex = 6;
	int const shiftDown = down | 0x4000;
	tab.SidebarClass::Update(shiftDown, Nowhere);
	Check("scroll down at the bottom: nothing", shown.unknown_48 == 0);
	int const up = 0x8000 | static_cast<int>(InitialValues::g_b0b408.ID);
	tab.SidebarClass::Update(up, Nowhere);
	Check("scroll up: a page", shown.unknown_48 == static_cast<unsigned>(-4));
	shown.unknown_48 = 0;
	shown.TopRowIndex = 0;
	tab.SidebarClass::Update(up, Nowhere);
	Check("scroll up at the top: nothing", shown.unknown_48 == 0);
	HouseClass::Observer = player;
	tab.DiplomacyNumHouses = 3;
	tab.SidebarClass::Update(down, Nowhere);
	Check("scroll down, observer: a row (2 + 0 < 3)", shown.unknown_48 == 1);
	shown.unknown_48 = 0;
	shown.TopRowIndex = 1;
	tab.SidebarClass::Update(down, Nowhere);
	Check("scroll down, observer: at the bottom", shown.unknown_48 == 0);
	tab.SidebarClass::Update(up, Nowhere);
	Check("scroll up, observer: a row", shown.unknown_48 == static_cast<unsigned>(-1));
	tab.DiplomacyNumHouses = 0;
	HouseClass::Observer = nullptr;
	tab.ActiveTabIndex = 0;
	Calm();

	// A tab button's flash flipping: the sidebar redrawn.
	ShapeButtonClass & fourth = SidebarClass::TabButtons[3];
	fourth.FlashDelay = 5;
	fourth.FlashCounter = 1;
	tab.SidebarClass::Update(NoKey, Nowhere);
	Check("tab flash: redrawn", fourth.IsToFlash && fourth.FlashCounter == 5 && tab.SidebarNeedsRedraw
		&& SidebarClass::ActiveStripChanged && tab.SidebarBackgroundNeedsRedraw && world->Tactical.Redrawing);
	tab.SidebarNeedsRedraw = false;
	tab.SidebarBackgroundNeedsRedraw = false;
	SidebarClass::ActiveStripChanged = false;
	tab.SidebarClass::Update(NoKey, Nowhere);
	Check("tab flash: counting, no redraw", fourth.FlashCounter == 4 && !tab.SidebarNeedsRedraw);
	Calm();
	VoxClass::DisableCount = savedDisable;
	RadarClass::Instance.unknown_14B0 = savedMode;
}

// The tab layer's update: the funds blink, the bottom strip's cursor, the
// command bar's buttons and thumbs, the credits, then the sidebar's.
void TestTab(Member & first, Member & second)
{
	TabClass & tab = TabClass::Instance;
	DisplayClass & display = DisplayClass::Instance;
	Calm();

	// The blink's last frame: pinged.
	tab.MissionTimerPinged = false;
	tab.InsufficientFundsBlinkTimer.StartTime = -1;
	tab.InsufficientFundsBlinkTimer.TimeLeft = 2;
	tab.Update(NoKey, Nowhere);
	Check("blink: not yet", !tab.MissionTimerPinged);
	tab.InsufficientFundsBlinkTimer.TimeLeft = 1;
	tab.Update(NoKey, Nowhere);
	Check("blink: pinged", tab.MissionTimerPinged && world->Tactical.Redrawing);
	tab.InsufficientFundsBlinkTimer.TimeLeft = 0;
	tab.MissionTimerPinged = false;

	// Over the bottom strip (the view's width, 30 rows): the normal cursor.
	auto const cursorAt = [&](int x, int y) {
		DisplayClass::CursorShown = false;
		display.MouseCursorIndex = 5;
		Point2D const at{x, y};
		tab.Update(NoKey, at);
		return display.MouseCursorIndex == 0 && DisplayClass::CursorShown;
	};
	Check("strip: its corner", cursorAt(0, 370));
	Check("strip: its far corner", cursorAt(639, 399));
	Check("strip: right of it", !cursorAt(640, 380));
	Check("strip: below it", !cursorAt(10, 400));
	Check("strip: above it", !cursorAt(10, 369));
	DisplayClass::CursorShown = true;

	// The command bar's buttons (key 0x80D6 + index).
	ObjectClass::CurrentObjects.Clear();
	static FakeObject * const thing = new FakeObject(AbstractType::Terrain);
	ObjectClass * const object = thing;
	ObjectClass::CurrentObjects.AddItem(object);
	Game::SelectionCommandFlag = false;
	tab.Update(0x80D6, Nowhere);
	Check("attack move: begun", Game::SelectionCommandFlag);
	ObjectClass::CurrentObjects.Clear();
	Game::SelectionCommandFlag = false;

	display.PlaceBeaconMode = true;
	display.RepairMode = true;
	tab.Update(0x80D7, Nowhere);
	Check("beacon: cancelled", !display.PlaceBeaconMode && !display.RepairMode);

	world->Rules.MaximumCheerRate = 1;
	TechnoClass::CheerFrame = 0;
	tab.Update(0x80D8, Nowhere);
	Check("cheer: queued", EventClass::OutList.Count == 1 && Out(0).Type == EventType::AllCheer && Out(0).HouseIndex == 2
		&& TechnoClass::CheerFrame == Frame);
	ClearOut();

	first.Forget();
	second.Forget();
	first.Select();
	tab.Update(0x80D9, Nowhere);
	Check("deploy: asked", first.Events.size() == 1 && first.Events[0] == EventType::Deploy);
	tab.Update(0x80DA, Nowhere);
	Check("guard: asked", first.Missions.size() == 1 && first.Missions[0] == Mission::Area_Guard);
	first.Events.clear();
	tab.Update(0x80DC, Nowhere);
	Check("stop: asked", first.Events.size() == 1 && first.Events[0] == EventType::Idle);

	// The planning button (slot 5): on enters (nothing for an observer
	// session), off leaves (the plan committed).
	SessionClass::Instance.MultiplayerObserver = 1;
	PlanningNodeClass::PlanningModeActive = true;
	ShapeButtonClass::ButtonSlots[5] = 5;
	ShapeButtonClass::Buttons[5].IsOn = true;
	tab.Update(0x80DB, Nowhere);
	Check("planning, on: entered (an observer: nothing)", PlanningNodeClass::PlanningModeActive
		&& EventClass::OutList.Count == 0);
	ShapeButtonClass::Buttons[5].IsOn = false;
	tab.Update(0x80DB, Nowhere);
	Check("planning, off: left", !PlanningNodeClass::PlanningModeActive && EventClass::OutList.Count == 1
		&& Out(0).Type == EventType::PlanCommit);
	ClearOut();
	// No button in its slot: off.
	PlanningNodeClass::PlanningModeActive = true;
	ShapeButtonClass::ButtonSlots[5] = -1;
	tab.Update(0x80DB, Nowhere);
	Check("planning, no button: left", !PlanningNodeClass::PlanningModeActive);
	ClearOut();
	SessionClass::Instance.MultiplayerObserver = 0;

	// The team buttons (Team01 at 7): an empty team made of the selection;
	// a team not all selected selected; a selected team centred on.
	tab.Update(0x80DE, Nowhere);
	Check("team 2, empty: made", first.Group == 1 && second.Group == -1);
	first.Deselect();
	TechnoClass::TeamSelectNumber = 0;
	tab.Update(0x80DE, Nowhere);
	Check("team 2, not selected: selected", first.Selects == 2 && first.IsSelected
		&& ObjectClass::CurrentObjects.Count == 1);
	Unsorted::ArmageddonMode = true; // nothing clamped when centring
	MapClass::Instance.RedrawBitfield = 0;
	unsigned char const redraws = MapClass::Instance.Redraws;
	tab.Update(0x80DE, Nowhere);
	Check("team 2, selected: centred on", MapClass::Instance.RedrawBitfield == 1
		&& MapClass::Instance.Redraws == static_cast<unsigned char>(redraws + 1) && first.Selects == 2);
	Unsorted::ArmageddonMode = false;
	// With Ctrl: cleared; Ctrl on another button: nothing.
	tab.Update(0xC0D6, Nowhere);
	Check("ctrl, not a team: nothing", first.Group == 1);
	tab.Update(0xC0DE, Nowhere);
	Check("ctrl, team 2: cleared", first.Group == -1);
	first.Deselect();
	ObjectClass::CurrentObjects.Clear();

	Game::LastSelectionCommand = 0;
	tab.Update(0x80E0, Nowhere);
	Check("type select: run", Game::LastSelectionCommand == 2);
	Game::LastSelectionCommand = 0;
	Game::TypeSelectWholeMap = false;
	tab.Update(0x80EE, Nowhere);
	tab.Update(0x80EF, Nowhere);
	Check("no command past the last", Game::LastSelectionCommand == 0 && EventClass::OutList.Count == 0);

	// The thumbs.
	ToolTipManager tips{};
	ToolTipManager * const savedTips = ToolTipManager::GameInstance;
	ToolTipManager::GameInstance = &tips;
	GadgetClass * const savedButtons = DisplayClass::Buttons;
	DisplayClass::Buttons = nullptr;
	tab.ThumbActive = false;
	tab.MissionTimerPinged = false;
	display.AddButton(&InitialValues::g_b0cc40);
	AddTip(tips, 0xF1);
	SessionClass::Instance.MultiplayerObserver = 1;
	tab.Update(0x80F1, Nowhere);
	Check("open thumb, observer: nothing", !tab.ThumbActive && Listed(&InitialValues::g_b0cc40) && HasTip(tips, 0xF1));
	SessionClass::Instance.MultiplayerObserver = 0;
	tab.Update(0x80F1, Nowhere);
	Check("open thumb: the bar", tab.ThumbActive && !Listed(&InitialValues::g_b0cc40) && !HasTip(tips, 0xF1)
		&& Listed(&InitialValues::g_b0ccb0) && Listed(&ShapeButtonClass::Buttons[0]) && HasTip(tips, 300)
		&& HasTip(tips, 0xF0) && tab.MissionTimerPinged);
	tab.MissionTimerPinged = false;
	tab.Update(0x80F1, Nowhere);
	Check("open thumb, open: nothing", !tab.MissionTimerPinged);
	tab.Update(0x80F0, Nowhere);
	ToolTip closed;
	Check("close thumb: the bar gone", !tab.ThumbActive && !Listed(&InitialValues::g_b0ccb0)
		&& !Listed(&ShapeButtonClass::Buttons[0]) && !HasTip(tips, 300) && !HasTip(tips, 0xF0));
	Check("close thumb: the closed one back", Listed(&InitialValues::g_b0cc40) && tips.Find(0xF1, &closed)
		&& closed.Text != nullptr && std::strcmp(closed.Text, "Tip:ThumbClosed") == 0 && tab.MissionTimerPinged);
	tab.MissionTimerPinged = false;
	tab.Update(0x80F0, Nowhere);
	Check("close thumb, closed: nothing", !tab.MissionTimerPinged && Listed(&InitialValues::g_b0cc40));
	display.RemoveButton(&InitialValues::g_b0cc40);
	DisplayClass::Buttons = savedButtons;
	ToolTipManager::GameInstance = savedTips;

	// The credits (an eighth of the way), then the sidebar (the sell
	// button).
	player->Balance = 800;
	tab.TabData.LastValue = 0;
	tab.TabData.TargetValue = 0;
	player->OwnedBuildings = 1;
	tab.unknown_bool_5514 = true;
	display.SellMode = false;
	display.RepairMode = false;
	tab.Update(0x8066, Nowhere);
	Check("credits: counted", tab.TabData.TargetValue == 800 && tab.TabData.LastValue == 100);
	Check("sidebar: the key passed on", display.SellMode);
	display.SellMode = false;
	player->OwnedBuildings = 0;
	tab.unknown_bool_5514 = false;
	player->Balance = 0;
	tab.TabData.LastValue = 0;
	tab.TabData.TargetValue = 0;
	Calm();
}

// The scroll layer's update: the mouse tracked first, then the tab layer.
void TestScrollUpdate()
{
	ScrollClass & scroll = ScrollClass::Instance;
	Calm();
	world->Rules.MaximumCheerRate = 1;
	TechnoClass::CheerFrame = 0;
	Unsorted::UserInputLocked = false;
	scroll.unknown_byte_555A = true; // mid-drag, no button down: tracked, nothing done
	Platform::Keyboard_AsyncStates[1] = 0;
	Platform::Keyboard_AsyncStates[2] = 0;
	mouse->Asked = 0;
	scroll.Update(0x80D8, Nowhere);
	Check("scroll update: tracked first", mouse->Asked == 1 && !mouse->QueuedBefore);
	Check("scroll update: then the tab layer", EventClass::OutList.Count == 1 && Out(0).Type == EventType::AllCheer);
	ClearOut();
	// Input locked: not tracked, the tab layer all the same.
	Unsorted::UserInputLocked = true;
	TechnoClass::CheerFrame = 0;
	scroll.Update(0x80D8, Nowhere);
	Check("scroll update, locked: the tab layer only", mouse->Asked == 1 && EventClass::OutList.Count == 1);
	Unsorted::UserInputLocked = false;
	scroll.unknown_byte_555A = false;
	Calm();
}

} // namespace

int main()
{
	static World theWorld;
	world = &theWorld;
	RulesToTheEnd();
	static W15gTabStage stage;
	stage.Strip = RectangleStruct{0, 370, 640, 30};
	Unsorted::CurrentFrame = Frame;
	VocClass::VoicesEnabled = false;

	country = new HouseTypeClass;
	player = new HouseClass;
	player->Type = country;
	player->ArrayIndex = 2;
	player->IsInPlayerControl = true;
	HouseClass::CurrentPlayer = player;
	HouseClass::Observer = nullptr;
	SessionClass::Instance.GameMode = 0;
	SessionClass::Instance.MultiplayerObserver = 0;
	world->Scenario.PlayerSideIndex = 0;
	Expired(world->Scenario.MissionTimer);

	static Mouse theMouse;
	mouse = &theMouse;
	WWMouseClass::Instance = &theMouse;
	DisplayClass::MouseShape = nullptr;
	DisplayClass::CursorShown = true;

	// 4 rows of cameos ((400 - 0x1A - 167 - 7) / 50).
	RectangleStruct const savedSidebar = DSurface::SidebarBounds;
	RectangleStruct const savedView = DSurface::ViewBounds;
	DSurface::SidebarBounds = RectangleStruct{640, 0, 168, 400};
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 370};
	int const savedTop = SidebarClass::StripTop;
	int const savedSpacing = SidebarClass::CameoRowSpacing;
	int const savedStep = SidebarClass::unknown_B0B514;
	SidebarClass::StripTop = 167;
	SidebarClass::CameoRowSpacing = 50;
	SidebarClass::unknown_B0B514 = 20;
	InitialValues::g_b0b328.ID = 0x70;
	InitialValues::g_b0b408.ID = 0x71;

	// The power bar settled: nothing to redraw.
	PowerClass & power = PowerClass::Instance;
	power.PowerOutput = 0;
	power.PowerDrain = 0;
	power.unknown_bool_1538 = false;
	power.unknown_151C = 0;

	// The command bar: indices 0 to 10 in the order of the keys, button i
	// in slot i (ids 300 + i).
	TabClass::AttackMoveIndex = 0;
	TabClass::BeaconIndex = 1;
	TabClass::CheerIndex = 2;
	TabClass::DeployIndex = 3;
	TabClass::GuardIndex = 4;
	TabClass::PlanningModeIndex = 5;
	TabClass::StopIndex = 6;
	TabClass::Team01Index = 7;
	TabClass::Team02Index = 8;
	TabClass::Team03Index = 9;
	TabClass::TypeSelectIndex = 10;
	for (int i = 0; i < 25; ++i) {
		ShapeButtonClass & button = ShapeButtonClass::Buttons[i];
		button.ID = 300 + i;
		button.X = 10 * i;
		button.Y = 10 * i + 1;
		button.Width = 20;
		button.Height = 10;
		ShapeButtonClass::ButtonSlots[i] = i < 11 ? i : -1;
	}
	InitialValues::g_b0cc40.ID = 0xF1;
	InitialValues::g_b0ccb0.ID = 0xF0;
	TabClass::Instance.IsSidebarActive = true;
	TabClass::Instance.ActiveTabIndex = 0;

	// The objects, made once and kept (each techno joins TechnoClass::Array,
	// which the team commands go through, so each has the player as owner).
	Member * const first = new Member;
	Member * const second = new Member;
	first->Owner = player;
	second->Owner = player;
	UnitTypeClass * const tank = new UnitTypeClass;
	UnitTypeClass * const ship = new UnitTypeClass;
	ship->Naval = true;
	FakeUnit * const unit = new FakeUnit;
	FakeUnit * const boat = new FakeUnit;
	unit->Type = tank;
	boat->Type = ship;
	unit->Owner = player;
	boat->Owner = player;
	FakeBuilding * const building = new FakeBuilding;
	building->Owner = player;

	TestScroll();
	TestStage();
	TestFlash(*building, *unit);
	TestFinished(*building, *unit, *boat);
	TestBuilding();
	TestObserverRows();
	TestSidebar();
	TestTab(*first, *second);
	TestScrollUpdate();

	DSurface::SidebarBounds = savedSidebar;
	DSurface::ViewBounds = savedView;
	SidebarClass::StripTop = savedTop;
	SidebarClass::CameoRowSpacing = savedSpacing;
	SidebarClass::unknown_B0B514 = savedStep;
	WWMouseClass::Instance = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18g_tabupdate: all passed\n");
	return 0;
}
