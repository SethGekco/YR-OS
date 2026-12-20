// The game logic's frame (LogicClass::Update, wave 17b, middle range) and
// the crates' upkeep (MapClass::UpdateCrates) on the wave 10a world: the
// frame counted; the logic tags asked for a picked-up crate only when one
// was (a tag whose trigger waits for event 0x32 and hunts with its house,
// action 6 on 0x2325), and for the mission timer's end; the timer stopped
// and the sidebar redrawn once it ran out; the four scenario flags
// cleared; the shroud regrown (ShroudRate x 900 frames) and the fog grown
// back a step (FogRate x 900; DisplayClass::GrowFog 0x4ACBC0, real since
// wave 17b: an edge-only cell fogged) under their timers; the map
// reshrouded every 120th frame; the ambient light moved a step (the
// rules' AmbientChangeStep x 100) toward its target under its timer
// (AmbientChangeRate x 900 frames, the nuke's or the dominator's own rate
// while those run), the cells relit; the tiberium (TiberiumClass::
// Growth_All 0x722C40 and Spread_All 0x7221B0, real since wave 18a: an ore
// type with no queues whose timers ran out has both restarted, Growth and
// Spread frames from this frame), the teams (from a copy of their list), the logic layer's
// objects, the tactical view and the houses updated in that order (probes
// whose Update logs; HouseClass::Update, real since wave 18a, is seen
// through its outside AI's AI slot, which it calls every frame: a human
// house, defeated, so that nothing else of it runs); the view moved to the
// object it follows. The crates: none in
// a campaign or with crates off; a crate whose timer ran out is taken off
// the map and another one tried (MapClass::PlaceRandomCrate, 1,000 tries
// of two draws on a one-cell area whose cell holds an overlay). The
// products: 0.05 x 900 = 45, 0.2 x 900 = 180, 0.1 x 100 = 10 (the doubles
// 0.05 x 900 = 45.00000000000001 and 0.1 x 100 = 10.000000000000002 cut
// toward zero), worked by hand. Expected values by hand from the
// pseudocode.
// VERIFIES 0x55AFB0
// VERIFIES 0x56BBE0
#include "w10a_world.h"

#include "display/displayclass.h"
#include "game/mainloop.h"
#include "ini/cciniclass.h"
#include "layer/logicclass.h"
#include "library/alpha2.h"
#include "library/library.h"
#include "runtime/fpu.h"
#include "session/sessionclass.h"
#include "super/nukeflash.h"
#include "super/psydom.h"
#include "super/superweapontypeclass.h"
#include "team/teamclass.h"
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "types/tiberiumclass.h"

#include <string>
#include <vector>

using namespace W10a;

namespace {

World * world = nullptr;

using V = std::vector<std::string>;
V Log;

class ProbeTactical : public TacticalClass
{
public:
	void Update() override { Log.push_back("tactical"); }
};
ProbeTactical * view = nullptr;

// An outside AI whose AI slot logs: HouseClass::Update calls it.
struct HouseAI : IAIHouse
{
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const &, void ** out) override
	{
		*out = nullptr;
		return static_cast<long>(0x80004002u);
	}
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return 1; }
	unsigned long OPENYR_SYSTEM_CALL Release() override { return 1; }
	void OPENYR_SYSTEM_CALL Link_House(void *) const override {}
	void OPENYR_SYSTEM_CALL AI(int * result) override { Log.push_back(*result == 0 ? "house" : "house, not zeroed"); }
};

class ProbeObject : public FakeObject
{
public:
	explicit ProbeObject(char const * name) : Name(name) {}
	void Update() override { Log.push_back(Name); }
	char const * Name;
};

// An object that takes itself out of the logic as it updates.
class Leaver : public ProbeObject
{
public:
	using ProbeObject::ProbeObject;
	void Update() override
	{
		ProbeObject::Update();
		LogicClass::Instance.RemoveObject(this);
	}
};

// A team whose Update logs and may take another team off the list.
class ProbeTeam : public TeamClass
{
public:
	explicit ProbeTeam(char const * name) : Name(name) { TeamClass::Array.AddItem(this); }
	void Update() override
	{
		Log.push_back(Name);
		if (Drop != nullptr) {
			int const index = TeamClass::Array.FindItemIndex(Drop);
			if (index != -1) {
				TeamClass::Array.RemoveItem(index);
			}
			Drop = nullptr;
		}
	}
	char const * Name;
	TeamClass * Drop = nullptr;
};

// A persistent tag with one trigger waiting for one event; the trigger's
// action sends the trigger's house to hunt (AllToHunt marks it fired).
// Made with new and kept.
struct Rig
{
	TagTypeClass TagType;
	TriggerTypeClass Type;
	TEventClass Event;
	TActionClass Action;
	TriggerClass Trigger;
	TagClass Tag;
	HouseClass House;

	explicit Rig(int kind)
	{
		Event.EventKind = kind;
		Type.FirstEvent = &Event;
		Action.ActionKind = 6;
		Action.Value = 0x2325;
		Type.FirstAction = &Action;
		Trigger.Type = &Type;
		Trigger.Enabled = true;
		Trigger.House = &House;
		TagType.Persistence = 2;
		Tag.Type = &TagType;
		Tag.FirstTrigger = &Trigger;
		Tag.InstanceCount = 1;
	}
	bool Fired()
	{
		bool const fired = House.AllToHunt;
		House.AllToHunt = false;
		return fired;
	}
};

// The ore type the tiberium's two steps see (no queues: only its timers
// change), in TiberiumClass::Array while the test runs.
TiberiumClass * Ore = nullptr;

// Whether the tiberium's growth and spread ran this frame: the ore's two
// timers restarted from the frame (100), for Growth (100, times 1.0
// without TiberiumGrows) and Spread (40) frames.
bool OreStepped()
{
	return Ore->GrowthLogic.Timer.StartTime == 100 && Ore->GrowthLogic.Timer.TimeLeft == 100
		&& Ore->SpreadLogic.Timer.StartTime == 100 && Ore->SpreadLogic.Timer.TimeLeft == 40;
}

// The quiet frame every case starts from: no flags, no rates, no timer
// running, nothing in the lists; the ore's timers run out.
void Quiet()
{
	Log.clear();
	ScenarioClass & scenario = world->Scenario;
	scenario.TiberiumGrowthEnabled = true;
	Ore->GrowthLogic.Timer.StartTime = 0;
	Ore->GrowthLogic.Timer.TimeLeft = 0;
	Ore->SpreadLogic.Timer.StartTime = 0;
	Ore->SpreadLogic.Timer.TimeLeft = 0;
	scenario.PickedUpAnyCrate = false;
	scenario.VariablesChanged = false;
	scenario.AmbientChanged = false;
	scenario.BridgeDestroyed = false;
	scenario.MissionTimer = CDTimerClass{};
	scenario.ShroudRegrowTimer = CDTimerClass{};
	scenario.FogTimer = CDTimerClass{};
	scenario.AmbientTimer = CDTimerClass{};
	scenario.SpecialFlags = 0;
	scenario.AmbientCurrent = 0;
	scenario.AmbientTarget = 0;
	world->Rules.ShroudGrow = false;
	world->Rules.ShroudRate = 0.0;
	world->Rules.FogRate = 0.0;
	world->Rules.AmbientChangeRate = 0.0;
	world->Rules.AmbientChangeStep = 0.1;
	LogicClass::LogicTags.Clear();
	Unsorted::CurrentFrame = 100;
	SessionClass::Instance.GameMode = 0;
	MapClass::Instance.RedrawBitfield = 0;
	MapClass::Instance.Redraws = 0;
	DisplayClass::Instance.SetObjectToFollow(nullptr);
}

V const Tail{"tactical"};

void TestTags()
{
	Rig * const crate = new Rig(0x32);
	Rig * const attacked = new Rig(6); // never raised by the walk
	Rig * const mission = new Rig(0xE);

	// No crate picked up: the crate tag is not asked for one.
	Quiet();
	LogicClass::LogicTags.AddItem(&crate->Tag);
	LogicClass::LogicTags.AddItem(&attacked->Tag);
	Game::FramesThisSecond = 3;
	LogicClass::Instance.Update();
	Check("tags: no crate", !crate->Fired() && !attacked->Fired());
	Check("tags: the walk went through", LogicClass::LogicTagIndex == 2);
	CheckIs("tags: the frame counted", Game::FramesThisSecond, 4);
	Check("tags: the quiet frame's updates", Log == Tail);
	Check("tags: the tiberium grew and spread", OreStepped());

	// A crate picked up: asked for event 0x32; the flags are cleared.
	Quiet();
	LogicClass::LogicTags.AddItem(&crate->Tag);
	LogicClass::LogicTags.AddItem(&attacked->Tag);
	world->Scenario.PickedUpAnyCrate = true;
	world->Scenario.VariablesChanged = true;
	world->Scenario.AmbientChanged = true;
	world->Scenario.BridgeDestroyed = true;
	LogicClass::Instance.Update();
	Check("tags: a crate picked up", crate->Fired() && !attacked->Fired());
	Check("tags: the flags cleared", !world->Scenario.PickedUpAnyCrate && !world->Scenario.VariablesChanged
		&& !world->Scenario.AmbientChanged && !world->Scenario.BridgeDestroyed);
	Check("tags: no redraw", MapClass::Instance.Redraws == 0);

	// The mission timer with time left: nothing; it keeps running.
	Quiet();
	LogicClass::LogicTags.AddItem(&mission->Tag);
	world->Scenario.MissionTimer.StartTime = 90;
	world->Scenario.MissionTimer.TimeLeft = 30;
	LogicClass::Instance.Update();
	Check("mission timer: time left", !mission->Fired() && world->Scenario.MissionTimer.StartTime == 90
		&& world->Scenario.MissionTimer.TimeLeft == 30 && MapClass::Instance.Redraws == 0);

	// Run out: the tag hears of it, the timer is stopped (nothing left)
	// and the sidebar redrawn whole (2).
	Quiet();
	LogicClass::LogicTags.AddItem(&mission->Tag);
	world->Scenario.MissionTimer.StartTime = 60;
	world->Scenario.MissionTimer.TimeLeft = 30;
	LogicClass::Instance.Update();
	Check("mission timer: the tag", mission->Fired());
	Check("mission timer: stopped", world->Scenario.MissionTimer.StartTime == -1
		&& world->Scenario.MissionTimer.TimeLeft == 0);
	Check("mission timer: the sidebar", MapClass::Instance.RedrawBitfield == 2 && MapClass::Instance.Redraws == 1);

	// A stopped timer is not looked at.
	Quiet();
	LogicClass::LogicTags.AddItem(&mission->Tag);
	world->Scenario.MissionTimer.TimeLeft = 0;
	LogicClass::Instance.Update();
	Check("mission timer: stopped, nothing", !mission->Fired() && MapClass::Instance.Redraws == 0);
	LogicClass::LogicTags.Clear();
}

void TestShroudAndFog()
{
	unsigned const mapped = static_cast<unsigned>(AltCellFlag::Mapped);
	unsigned const toShroud = static_cast<unsigned>(CellFlag::FlagToShroud);

	// The shroud grows back when its timer runs out: started anew with
	// 0.05 x 900 = 45 frames, the mapped cells covered again.
	Quiet();
	world->Reset();
	world->Rules.ShroudGrow = true;
	world->Rules.ShroudRate = 0.05;
	world->At(5, 5).AltFlags |= mapped;
	LogicClass::Instance.Update();
	Check("shroud: the timer", world->Scenario.ShroudRegrowTimer.StartTime == 100
		&& world->Scenario.ShroudRegrowTimer.TimeLeft == 45);
	Check("shroud: grown back", (world->At(5, 5).AltFlags & mapped) == 0);
	Check("shroud: the sidebar", MapClass::Instance.Redraws == 1 && MapClass::Instance.RedrawBitfield == 1);

	// With time left, or without ShroudGrow, or at the rate 0: nothing.
	Quiet();
	world->Rules.ShroudGrow = true;
	world->Rules.ShroudRate = 0.05;
	world->Scenario.ShroudRegrowTimer.StartTime = 90;
	world->Scenario.ShroudRegrowTimer.TimeLeft = 45;
	world->At(5, 5).AltFlags |= mapped;
	LogicClass::Instance.Update();
	Check("shroud: time left", (world->At(5, 5).AltFlags & mapped) != 0
		&& world->Scenario.ShroudRegrowTimer.StartTime == 90);
	Quiet();
	world->Rules.ShroudRate = 0.05;
	LogicClass::Instance.Update();
	Check("shroud: not without ShroudGrow", (world->At(5, 5).AltFlags & mapped) != 0
		&& world->Scenario.ShroudRegrowTimer.StartTime == -1);
	Quiet();
	world->Rules.ShroudGrow = true;
	LogicClass::Instance.Update();
	Check("shroud: not at the rate 0", (world->At(5, 5).AltFlags & mapped) != 0
		&& world->Scenario.ShroudRegrowTimer.StartTime == -1);
	world->At(5, 5).AltFlags &= ~mapped;

	// Every 120th frame the cells flagged to be shrouded are.
	Quiet();
	Unsorted::CurrentFrame = 239;
	world->At(6, 6).Flags |= toShroud;
	world->At(6, 6).AltFlags |= mapped;
	LogicClass::Instance.Update();
	Check("reshroud: not on frame 239", (world->At(6, 6).Flags & toShroud) != 0);
	Quiet();
	Unsorted::CurrentFrame = 240;
	LogicClass::Instance.Update();
	Check("reshroud: on frame 240", (world->At(6, 6).Flags & toShroud) == 0 && (world->At(6, 6).AltFlags & mapped) == 0);
	world->Reset();

	// The fog under FogOfWar (0x1000): a step when its timer runs out
	// (GrowFog: a cell revealed at the edge only is fogged), the timer
	// started anew with 0.05 x 900 = 45 frames.
	unsigned const edge = static_cast<unsigned>(CellFlag::EdgeRevealed);
	unsigned const center = static_cast<unsigned>(CellFlag::CenterRevealed);
	Quiet();
	world->Scenario.SpecialFlags = 0x1000;
	world->Rules.FogRate = 0.05;
	world->At(6, 6).Flags = edge;
	world->At(6, 6).Foggedness = -1;
	LogicClass::Instance.Update();
	Check("fog: a step", Log == Tail && world->At(6, 6).Foggedness == -2 && (world->At(6, 6).Flags & (edge | center)) == 0);
	Check("fog: the timer", world->Scenario.FogTimer.StartTime == 100 && world->Scenario.FogTimer.TimeLeft == 45);
	world->Reset();
	Quiet();
	world->Scenario.SpecialFlags = 0x1000;
	world->Rules.FogRate = 0.05;
	world->Scenario.FogTimer.StartTime = 80;
	world->Scenario.FogTimer.TimeLeft = 45;
	world->At(6, 6).Flags = edge;
	world->At(6, 6).Foggedness = -1;
	LogicClass::Instance.Update();
	Check("fog: time left", Log == Tail && world->Scenario.FogTimer.StartTime == 80
		&& world->At(6, 6).Foggedness == -1 && world->At(6, 6).Flags == edge);
	world->Reset();
	Quiet();
	world->Scenario.SpecialFlags = ~0x1000u;
	world->Rules.FogRate = 0.05;
	LogicClass::Instance.Update();
	Check("fog: not without FogOfWar", Log == Tail && world->Scenario.FogTimer.StartTime == -1);
	Quiet();
	world->Scenario.SpecialFlags = 0x1000;
	LogicClass::Instance.Update();
	Check("fog: not at the rate 0", Log == Tail);
}

void TestAmbient()
{
	CellClass & cell = world->At(5, 5);

	// Up a step of 0.1 x 100 = 10 from 10 toward 40; the timer 0.2 x 900
	// = 180 frames; the cells relit (ambient x 10) and the sidebar redrawn.
	Quiet();
	world->Rules.AmbientChangeRate = 0.2;
	world->Scenario.AmbientCurrent = 10;
	world->Scenario.AmbientTarget = 40;
	LogicClass::Instance.Update();
	Check("ambient: up a step", world->Scenario.AmbientCurrent == 20 && world->Scenario.AmbientTarget == 40);
	Check("ambient: the timer", world->Scenario.AmbientTimer.StartTime == 100
		&& world->Scenario.AmbientTimer.TimeLeft == 180);
	Check("ambient: changed (after the flags were cleared)", world->Scenario.AmbientChanged);
	CheckIs("ambient: the cells relit", cell.Intensity_Normal, 200);
	Check("ambient: the sidebar", MapClass::Instance.Redraws == 1 && MapClass::Instance.RedrawBitfield == 1);

	// Not past the target, either way; a target below 0 is made 0.
	Quiet();
	world->Rules.AmbientChangeRate = 0.2;
	world->Scenario.AmbientCurrent = 35;
	world->Scenario.AmbientTarget = 40;
	LogicClass::Instance.Update();
	Check("ambient: up to the target", world->Scenario.AmbientCurrent == 40);
	Quiet();
	world->Rules.AmbientChangeRate = 0.2;
	world->Scenario.AmbientCurrent = 45;
	world->Scenario.AmbientTarget = 40;
	LogicClass::Instance.Update();
	Check("ambient: down to the target", world->Scenario.AmbientCurrent == 40);
	Quiet();
	world->Rules.AmbientChangeRate = 0.2;
	world->Scenario.AmbientCurrent = 25;
	world->Scenario.AmbientTarget = 10;
	LogicClass::Instance.Update();
	Check("ambient: down a step", world->Scenario.AmbientCurrent == 15);
	Quiet();
	world->Rules.AmbientChangeRate = 0.2;
	world->Scenario.AmbientCurrent = 5;
	world->Scenario.AmbientTarget = -5;
	LogicClass::Instance.Update();
	Check("ambient: the target kept at 0", world->Scenario.AmbientTarget == 0 && world->Scenario.AmbientCurrent == 0);

	// The nuke's fade (or the chrono effect) and the dominator have their
	// own rates.
	Quiet();
	world->Rules.AmbientChangeRate = 0.2;
	world->Scenario.AmbientCurrent = 10;
	world->Scenario.AmbientTarget = 40;
	world->Scenario.NukeAmbientChangeRate = 7;
	world->Scenario.DominatorAmbientChangeRate = 9;
	NukeFlash::Status = 2;
	PsyDom::Status = 1;
	LogicClass::Instance.Update();
	Check("ambient: the nuke's rate", world->Scenario.AmbientTimer.TimeLeft == 7 && world->Scenario.AmbientCurrent == 20);
	NukeFlash::Status = 0;
	Quiet();
	world->Rules.AmbientChangeRate = 0.2;
	world->Scenario.AmbientCurrent = 10;
	world->Scenario.AmbientTarget = 40;
	PsyDom::Status = 1;
	LogicClass::Instance.Update();
	Check("ambient: the dominator's rate", world->Scenario.AmbientTimer.TimeLeft == 9);
	// Library Alpha 3 (RockPatch 1.06): a clone's run with DomLight=no
	// takes the rate without the Dominator (0.2 x 900).
	{
		SuperWeaponTypeClass * const type = new SuperWeaponTypeClass("W17MDOM"); // kept
		CCINIClass ini;
		ini.WriteString("W17MDOM", "Type", "NewDominator");
		ini.WriteString("W17MDOM", "DomAmbientChangeRate", "4");
		ini.WriteString("W17MDOM", "DomLight", "no");
		Library::Select(Library::Id::Alpha3);
		Library::Alpha2::Read_Super_Weapon_Type(type, &ini);
		Library::Alpha2::Start_Dominator(type);
		Quiet();
		world->Rules.AmbientChangeRate = 0.2;
		world->Scenario.AmbientCurrent = 10;
		world->Scenario.AmbientTarget = 40;
		PsyDom::Status = 1; // the last update moved it on
		LogicClass::Instance.Update();
		Check("ambient: alpha3 unlit clone, the plain rate", world->Scenario.AmbientTimer.TimeLeft == 180);
		Library::Clear();
	}
	PsyDom::Status = 0;

	// Nothing with time left, at the target or at the rate 0.
	Quiet();
	world->Rules.AmbientChangeRate = 0.2;
	world->Scenario.AmbientCurrent = 10;
	world->Scenario.AmbientTarget = 40;
	world->Scenario.AmbientTimer.StartTime = 50;
	world->Scenario.AmbientTimer.TimeLeft = 180;
	LogicClass::Instance.Update();
	Check("ambient: time left", world->Scenario.AmbientCurrent == 10 && !world->Scenario.AmbientChanged);
	Quiet();
	world->Rules.AmbientChangeRate = 0.2;
	world->Scenario.AmbientCurrent = 40;
	world->Scenario.AmbientTarget = 40;
	LogicClass::Instance.Update();
	Check("ambient: at the target", world->Scenario.AmbientTimer.StartTime == -1 && !world->Scenario.AmbientChanged);
	Quiet();
	world->Scenario.AmbientCurrent = 10;
	world->Scenario.AmbientTarget = 40;
	LogicClass::Instance.Update();
	Check("ambient: at the rate 0", world->Scenario.AmbientCurrent == 10 && MapClass::Instance.Redraws == 0);
	world->Scenario.NukeAmbientChangeRate = 0;
	world->Scenario.DominatorAmbientChangeRate = 0;
	world->Scenario.AmbientCurrent = 0;
	world->Scenario.AmbientTarget = 0;
}

void TestLists()
{
	// The teams run from a copy: a team taken off the list by an earlier
	// one still runs this frame.
	Quiet();
	ProbeTeam first("team 1");
	ProbeTeam second("team 2");
	first.Drop = &second;
	ProbeObject object("object");
	LogicClass::Instance.AddItem(&object);
	static HouseClass * const house = new HouseClass; // kept
	static HouseClass * const player = new HouseClass; // kept
	static HouseAI ai;
	house->ArrayIndex = 1;
	house->IsHumanPlayer = true;
	house->Defeated = true;
	house->AIGeneral = &ai;
	player->ArrayIndex = 0;
	HouseClass * houses[3] = {nullptr, house, nullptr};
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 3;
	HouseClass::CurrentPlayer = player;
	LogicClass::Instance.Update();
	Check("lists: the order", Log == V{"team 1", "team 2", "object", "tactical", "house"});
	Check("lists: the tiberium first", OreStepped());
	Check("lists: the team list itself changed", TeamClass::Array.Count == 1 && TeamClass::Array.Items[0] == &first);

	// In a network game too (the anims' list, 0xA83E00, is empty).
	Quiet();
	SessionClass::Instance.GameMode = 3;
	LogicClass::Instance.Update();
	Check("lists: a network game", Log == V{"team 1", "object", "tactical", "house"} && OreStepped());
	// With the scenario's TiberiumGrowthEnabled off neither step runs.
	Quiet();
	world->Scenario.TiberiumGrowthEnabled = false;
	LogicClass::Instance.Update();
	Check("lists: no tiberium growth", Ore->GrowthLogic.Timer.StartTime == 0 && Ore->SpreadLogic.Timer.StartTime == 0);
	SessionClass::Instance.GameMode = 0;

	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
	HouseClass::CurrentPlayer = savedPlayer;
	LogicClass::Instance.Clear();

	// The view follows its object: TacticalClass::SetTacticalPosition with
	// the object's place (a twin view given the same answers what).
	Quiet();
	ProbeObject followed("followed");
	followed.Location = CoordStruct{5 * 256 + 128, 6 * 256 + 128, 0};
	DisplayClass::Instance.SetObjectToFollow(&followed);
	view->TacticalCoord1 = Point2D{1, 1};
	view->Redrawing = false;
	// Kept (static): its destructor (0x6DC470, wave 19g) clears Instance.
	static TacticalClass twin{};
	TacticalClass::Instance = view; // the constructor made the twin the instance
	twin.TacticalPos = view->TacticalPos;
	twin.view_bound = view->view_bound;
	CoordStruct where = followed.Location;
	twin.SetTacticalPosition(&where);
	LogicClass::Instance.Update();
	Check("follow: the view moved", view->TacticalCoord1.X == twin.TacticalCoord1.X
		&& view->TacticalCoord1.Y == twin.TacticalCoord1.Y && view->Redrawing);
	Quiet();
}

// LIBRARY Delta6 (Phobos 0.5's fix): an object that leaves the logic as
// it updates no longer makes the next one skip its turn.
void TestLeaving()
{
	for (Library::Id const id : {Library::Id::Delta5, Library::Id::Delta6}) {
		Quiet();
		Library::Clear();
		Library::Select(id);
		Leaver leaver("leaver");
		ProbeObject next("next");
		leaver.IsInLogic = true;
		next.IsInLogic = true;
		LogicClass::Instance.AddItem(&leaver);
		LogicClass::Instance.AddItem(&next);
		LogicClass::Instance.Update();
		if (id == Library::Id::Delta5) {
			Check("leaving, delta5: the next one skipped (gamemd's)", Log == V{"leaver", "tactical"});
		} else {
			Check("leaving, delta6: the next one updated", Log == V{"leaver", "next", "tactical"});
		}
		Check("leaving: out of the logic", LogicClass::Instance.Count == 1 && LogicClass::Instance.Items[0] == &next);
		LogicClass::Instance.Clear();
	}
	Library::Clear();
	Quiet();
}

void TestCrates()
{
	MapClass & map = MapClass::Instance;
	CDTimerClass ranOut;
	ranOut.StartTime = 20;
	ranOut.TimeLeft = 50;
	CDTimerClass running;
	running.StartTime = 90;
	running.TimeLeft = 50;
	CDTimerClass stoppedEmpty; // stopped with nothing left
	stoppedEmpty.TimeLeft = 0;

	auto setUp = [&]() {
		for (Crate & crate : map.Crates) {
			crate.Location = CellStruct{0, 0};
			crate.CrateTimer = CDTimerClass{};
			crate.CrateTimer.TimeLeft = 1;
		}
		map.Crates[3].Location = CellStruct{5, 5};
		map.Crates[3].CrateTimer = ranOut;
		map.Crates[5].Location = CellStruct{6, 5};
		map.Crates[5].CrateTimer = running;
		map.Crates[9].Location = CellStruct{5, 6};
		map.Crates[9].CrateTimer = stoppedEmpty;
		map.Crates[0].CrateTimer = stoppedEmpty; // nowhere: skipped
	};

	// A campaign: no crates looked at.
	Quiet();
	setUp();
	Unsorted::Crates = true;
	map.UpdateCrates();
	Check("crates: not in a campaign", map.Crates[3].Location.X == 5 && map.Crates[9].Location.X == 5);

	// Crates off: likewise.
	SessionClass::Instance.GameMode = 3;
	Unsorted::Crates = false;
	map.UpdateCrates();
	Check("crates: not with crates off", map.Crates[3].Location.X == 5 && map.Crates[9].Location.X == 5);

	// Crates on: the two crates whose time ran out are taken (their timers
	// stopped) and a crate tried for each; the area is the one cell (7, 7),
	// whose overlay keeps a crate off, so each try fails after its two
	// draws.
	Unsorted::Crates = true;
	world->Reset();
	world->At(7, 7).OverlayTypeIndex = 0;
	LTRBStruct const savedBounds = map.MapCoordBounds;
	map.MapCoordBounds = LTRBStruct{7, 7, 1, 1};
	float const savedCost = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1];
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = 1.0f;
	Randomizer twin = world->Scenario.Random;
	for (int i = 0; i < 4000; ++i) {
		twin.RandomRanged(0, 0);
	}
	map.UpdateCrates();
	Check("crates: the ran-out crates taken", map.Crates[3].Location.X == 0 && map.Crates[3].Location.Y == 0
		&& map.Crates[9].Location.X == 0 && map.Crates[9].Location.Y == 0);
	Check("crates: their timers stopped", map.Crates[3].CrateTimer.StartTime == -1 && map.Crates[3].CrateTimer.TimeLeft == 0
		&& map.Crates[9].CrateTimer.StartTime == -1);
	Check("crates: one with time left kept", map.Crates[5].Location.X == 6 && map.Crates[5].CrateTimer.StartTime == 90);
	Check("crates: two crates tried, 1,000 times each", world->Scenario.Random.Random() == twin.Random());

	// From the logic's frame: in a network game with crates on.
	Quiet();
	SessionClass::Instance.GameMode = 3;
	map.Crates[4].Location = CellStruct{5, 5};
	map.Crates[4].CrateTimer = ranOut;
	LogicClass::Instance.Update();
	Check("crates: from the logic", map.Crates[4].Location.X == 0 && map.Crates[4].CrateTimer.StartTime == -1);

	map.MapCoordBounds = savedBounds;
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = savedCost;
	for (Crate & crate : map.Crates) {
		crate.Location = CellStruct{0, 0};
		crate.CrateTimer = CDTimerClass{};
	}
	world->Reset();
	Unsorted::Crates = false;
	SessionClass::Instance.GameMode = 0;
}

} // namespace

int main()
{
	static World theWorld;
	world = &theWorld;
	view = new ProbeTactical;
	view->TacticalPos = Point2D{0, 0};
	view->view_bound = RectangleStruct{0, 0, 640, 400};
	TacticalClass::Instance = view;

	// One overlay type (index 0): what keeps a crate off its cell.
	static OverlayTypeClass * overlays[1] = {new OverlayTypeClass};
	LentArray<OverlayTypeClass *> lent(OverlayTypeClass::Array, overlays, 1);

	static TiberiumClass ore;
	ore.Growth = 100;
	ore.Spread = 40;
	Ore = &ore;
	int const tiberiums = TiberiumClass::Array.Count;
	TiberiumClass::Array.AddItem(&ore);

	TestTags();
	TestShroudAndFog();
	TestAmbient();
	TestLists();
	TestLeaving();
	TestCrates();

	TacticalClass::Instance = &theWorld.Tactical;
	TiberiumClass::Array.Count = tiberiums;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
