// VERIFIES 0x746000
// VERIFIES 0x73D450
// VERIFIES 0x7468C0
// The path-search gate (AStarAttempt), the harvester's frame (Harvesting)
// and the mirage disguise (UpdateDisguise) on the wave 10a ground.
// Expected values by hand from the disassembly; random draws are predicted
// with a copy of the scenario's generator. Not covered here: a trial
// search longer than 15 steps (the hierarchical estimate needs a map with
// many subzones) and a harvest of real ore (the Tiberium and overlay
// tables).
#include "alpha2_rail.h"
#include "w12n_common.h"

#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "library/library.h"
#include "library/delta6.h"
#include "ini/cciniclass.h"
#include "infantry/infantryclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "terraintype/terraintypeclass.h"

#include <cstring>

using namespace W12n;

namespace {

World * world = nullptr;

struct Things
{
	HouseClass House;
	HouseClass Enemy;
	UnitTypeClass Type;
	Vehicle Unit;
	Motor Loco;
	FakeInfantry Infantry;
	FakeAnim Ring;
	TechnoClass * Links[1] = {nullptr};
};

constexpr int Frame = 96; // a multiple of 8: no look around

void Ready(Things & t)
{
	world->Reset();
	Unsorted::CurrentFrame = Frame;
	t.House.ArrayIndex = 0;
	t.House.Allies = 0;
	t.House.IsHumanPlayer = false;
	t.House.IsInPlayerControl = false;
	t.Enemy.ArrayIndex = 1;
	t.Enemy.Allies = 0;
	t.Type.Harvester = false;
	t.Type.Weeder = false;
	t.Type.Storage = 10;
	t.Type.DisguiseWhenStill = true;
	t.Type.Strength = 100;
	t.Unit.Type = &t.Type;
	t.Unit.Owner = &t.House;
	t.Unit.Locomotor = &t.Loco;
	t.Unit.Height = 0;
	t.Unit.Destination = nullptr;
	t.Unit.Disguised = false;
	t.Unit.Disguise = nullptr;
	t.Unit.DisguisedAsHouse = nullptr;
	t.Unit.DisguiseCreationFrame = 0;
	t.Unit.InfantryBlinkTimer.StartTime = -1;
	t.Unit.InfantryBlinkTimer.TimeLeft = 0;
	t.Unit.MindControlRingAnim = nullptr;
	t.Unit.RadarFlashes = 0;
	for (float & amount : t.Unit.Tiberium.Tiberiums) {
		amount = 0.0f;
	}
	t.Links[0] = nullptr;
	t.Unit.RadioLinks.Items = t.Links;
	t.Unit.RadioLinks.Capacity = 1;
	t.Unit.RadioLinks.IsAllocated = false;
	t.Loco.Moving = false;
	Place(t.Unit, Centre(5, 5));
	t.Infantry.Owner = &t.Enemy;
	t.Infantry.NextObject = nullptr;
}

// The level-0 zones numbered afresh after the passability entries changed.
void Rezone()
{
	MapClass & map = MapClass::Instance;
	map.Update_Pathfinding_1();
	for (int level = 0; level < 3; ++level) {
		map.RebuildSubzones(level);
	}
}

void TestAStarAttempt(Things & t)
{
	Ready(t);
	AStarClass::Instance.SetMapDimensions(MapClass::Instance.MapRect);
	AStarClass::Instance.AllocateLevelTables();
	UnitClass & unit = t.Unit;
	CellStruct const here{5, 5};
	Check("same cell: no", !unit.AStarAttempt(here, here));
	Check("a neighbour: no", !unit.AStarAttempt(here, CellStruct{6, 6}));
	Check("twelve away: yes", unit.AStarAttempt(CellStruct{2, 5}, CellStruct{14, 5}));
	// Three across, in one zone: the trial search decides. This world has
	// no subzone hierarchy the search can walk (it answers 0x7FFFFFFF, no
	// path), which is more than 15.
	CellStruct const across{8, 5};
	Check("precondition: one zone", MapClass::Instance.AreCellsInSameZone(&here, &across, 0, false, false, false));
	CellStruct a = here;
	CellStruct b = across;
	Check("precondition: the trial search finds nothing",
		AStarClass::Instance.AttemptPath(&a, &b, &t.Unit, false, false, MovementZone::Normal) == 0x7FFFFFFF);
	Check("three across, no trial path: yes", unit.AStarAttempt(here, across));
	// Below the ground: always.
	t.Unit.Height = -1;
	Check("below ground: yes", unit.AStarAttempt(here, here));
	t.Unit.Height = 0;
	// Different zones (a wall of rim cells across row 7): yes.
	for (int x = 0; x < World::Side; ++x) {
		world->Entry(x, 7).CellPassability = 7;
	}
	Rezone();
	CellStruct const beyond{5, 9};
	Check("precondition: the wall parts the zones", !MapClass::Instance.AreCellsInSameZone(&here, &beyond, 0, false, false, false));
	Check("across the wall: yes", unit.AStarAttempt(here, beyond));
	Check("this side of the wall: no", !unit.AStarAttempt(here, CellStruct{5, 6}));
	world->Reset();
}

void SetAnimation(UnitClass & unit, int value)
{
	unit.Animation.Value = value;
	unit.Animation.Timer.StartTime = value;
	unit.Animation.Timer.Clock = value;
	unit.Animation.Timer.TimeLeft = value;
	unit.Animation.Rate = value;
}

bool AnimationIs(UnitClass const & unit, int start, int clock, int left, int rate)
{
	return unit.Animation.Value == 0 && unit.Animation.Timer.StartTime == start && unit.Animation.Timer.Clock == clock
		&& unit.Animation.Timer.TimeLeft == left && unit.Animation.Rate == rate;
}

bool Untouched(UnitClass const & unit)
{
	return unit.Animation.Value == 77 && unit.Animation.Timer.StartTime == 77 && unit.Animation.Rate == 77;
}

void TestHarvesting(Things & t)
{
	Ready(t);
	UnitClass & unit = t.Unit;
	CellClass & cell = world->At(5, 5);
	int const y = t.Unit.Location.Y; // 1408: the clock word gets it

	// With a destination: true, nothing done.
	SetAnimation(unit, 77);
	unit.Destination = &world->At(3, 3);
	Check("destination: true", unit.Harvesting());
	Check("destination: untouched", Untouched(unit));
	unit.Destination = nullptr;

	// Not a harvester: the load animation stops.
	Check("not a harvester: false", !unit.Harvesting());
	Check("not a harvester: animation stopped", AnimationIs(unit, Frame, y, 0, 0));

	// A harvester on clear ground: the same.
	t.Type.Harvester = true;
	SetAnimation(unit, 77);
	Check("clear ground: false", !unit.Harvesting());
	Check("clear ground: animation stopped", AnimationIs(unit, Frame, y, 0, 0));

	// A weeder on Tiberium ground: one unit of veins, three times the
	// HarvesterLoadRate (2 by the rules' constructor) on the animation; with
	// a rate of 5, 15.
	cell.Land = LandType::Tiberium;
	t.Type.Weeder = true;
	SetAnimation(unit, 77);
	Check("weeder: true", unit.Harvesting());
	Check("weeder: one unit held", unit.Tiberium.GetAmount(0) == 1.0f && unit.Tiberium.GetTotalAmount() == 1.0f);
	Check("weeder: animation 6", AnimationIs(unit, Frame, y, 6, 6));
	world->Rules.HarvesterLoadRate = 5;
	unit.Tiberium.Tiberiums[0] = 0.0f;
	cell.Land = LandType::Tiberium; // ReduceVeins worked the land out anew
	SetAnimation(unit, 77);
	Check("weeder, rate 5: true", unit.Harvesting());
	Check("weeder, rate 5: animation 15", AnimationIs(unit, Frame, y, 15, 15));
	// Delta 6 (Phobos 0.5): the VehicleType's own HarvesterLoadRate= (4: 12).
	Library::Select(Library::Id::Delta6);
	std::strcpy(t.Type.ID, "D6WEED");
	{
		CCINIClass ini;
		ini.WriteString("D6WEED", "HarvesterLoadRate", "4");
		Library::Delta6::Read_Harvest_Techno(&t.Type, &ini);
	}
	// (A Delta series' weeder takes weeds, Delta 4's rule: a weeds cell.)
	unit.Tiberium.Tiberiums[0] = 0.0f;
	cell.Land = LandType::Weeds;
	auto const savedOverlay = cell.OverlayData;
	cell.OverlayData = 0x30;
	SetAnimation(unit, 77);
	Check("delta6 weeder, its own rate 4: animation 12", unit.Harvesting() && AnimationIs(unit, Frame, y, 12, 12));
	cell.OverlayData = savedOverlay;
	Library::Clear();
	t.Type.ID[0] = '\0';
	unit.Tiberium.Tiberiums[0] = 0.0f;
	cell.Land = LandType::Tiberium;
	SetAnimation(unit, 77);
	Check("not chosen: [General]'s 5 again, animation 15", unit.Harvesting() && AnimationIs(unit, Frame, y, 15, 15));
	world->Rules.HarvesterLoadRate = 2;
	unit.Tiberium.Tiberiums[0] = 1.0f;
	cell.Land = LandType::Tiberium;
	// Full (10 of 10): it stops.
	unit.Tiberium.Tiberiums[0] = 10.0f;
	SetAnimation(unit, 77);
	Check("full weeder: false", !unit.Harvesting());
	Check("full weeder: animation stopped", AnimationIs(unit, Frame, y, 0, 0));
	Check("full weeder: nothing taken", unit.Tiberium.GetAmount(0) == 10.0f);
	unit.Tiberium.Tiberiums[0] = 0.0f;

	// A harvester on Tiberium ground with no ore in the cell takes
	// nothing: false, and the animation is left as it was. (The weeder's
	// ReduceVeins worked the cell's land out anew; it is Tiberium again.)
	t.Type.Weeder = false;
	cell.Land = LandType::Tiberium;
	SetAnimation(unit, 77);
	Check("no ore: false", !unit.Harvesting());
	Check("no ore: untouched", Untouched(unit) && unit.Tiberium.GetTotalAmount() == 0.0f);
	cell.Land = LandType::Clear;
	t.Type.Harvester = false;
}

void TestDisguise(Things & t)
{
	static TerrainTypeClass * const mirages[2] = {new TerrainTypeClass(), new TerrainTypeClass()};
	TerrainTypeClass * items[2] = {mirages[0], mirages[1]};
	LentArray<TerrainTypeClass *> lent(world->Rules.DefaultMirageDisguises, items, 2);

	Ready(t);
	UnitClass & unit = t.Unit;
	// Standing alone, its blink timer run out: one of the two at random.
	Randomizer copy = ScenarioClass::Instance->Random;
	int expected = copy.RandomRanged(0, 1);
	unit.UpdateDisguise();
	Check("disguise: taken", unit.Disguised && unit.Disguise == mirages[expected] && unit.DisguisedAsHouse == nullptr);
	CheckIs("disguise: creation frame", unit.DisguiseCreationFrame, Frame);
	CheckIs("disguise: radar flash", t.Unit.RadarFlashes, 1);
	// Already disguised: nothing more.
	ObjectTypeClass * const taken = unit.Disguise;
	unit.UpdateDisguise();
	Check("disguised: kept", unit.Disguised && unit.Disguise == taken && t.Unit.RadarFlashes == 1);

	// Moving: the disguise is dropped.
	t.Loco.Moving = true;
	unit.UpdateDisguise();
	Check("moving: dropped", !unit.Disguised && unit.Disguise == nullptr && t.Unit.RadarFlashes == 2);
	unit.UpdateDisguise();
	Check("moving: not taken again", !unit.Disguised && t.Unit.RadarFlashes == 3);
	t.Loco.Moving = false;

	// The blink timer still running: none taken.
	Ready(t);
	unit.InfantryBlinkTimer.StartTime = Frame - 2;
	unit.InfantryBlinkTimer.TimeLeft = 5;
	unit.UpdateDisguise();
	Check("timer running: none", !unit.Disguised && t.Unit.RadarFlashes == 0);
	// Not a DisguiseWhenStill type, or in radio contact: none.
	Ready(t);
	t.Type.DisguiseWhenStill = false;
	unit.UpdateDisguise();
	Check("not DisguiseWhenStill: none", !unit.Disguised);
	t.Type.DisguiseWhenStill = true;
	t.Links[0] = &t.Infantry;
	unit.UpdateDisguise();
	Check("in contact: none", !unit.Disguised);
	t.Links[0] = nullptr;

	// An enemy infantryman next to it, on a frame that looks around (not a
	// multiple of 8): dropped, the blink timer started for
	// InfantryBlinkDisguiseTime (0 by the rules' constructor; 45 here).
	Ready(t);
	unit.Disguised = true;
	unit.Disguise = mirages[0];
	world->At(6, 5).FirstObject = &t.Infantry;
	Game::IsActive = true; // a cell's occupants are searched only in a running game
	Unsorted::CurrentFrame = Frame + 1;
	world->Rules.InfantryBlinkDisguiseTime = 45;
	unit.UpdateDisguise();
	world->Rules.InfantryBlinkDisguiseTime = 0;
	Check("enemy infantry: dropped", !unit.Disguised && unit.Disguise == nullptr && t.Unit.RadarFlashes == 1);
	Check("enemy infantry: timer", unit.InfantryBlinkTimer.StartTime == Frame + 1 && unit.InfantryBlinkTimer.TimeLeft == 45);
	// On a multiple of 8 it is not seen.
	unit.Disguised = true;
	unit.Disguise = mirages[0];
	Unsorted::CurrentFrame = Frame + 8;
	unit.UpdateDisguise();
	Check("enemy infantry, eighth frame: kept", unit.Disguised && t.Unit.RadarFlashes == 1);
	// An allied one does not count.
	t.Infantry.Owner = &t.House;
	Unsorted::CurrentFrame = Frame + 9;
	unit.UpdateDisguise();
	Check("allied infantry: kept", unit.Disguised && t.Unit.RadarFlashes == 1);
	t.Infantry.Owner = &t.Enemy;
	// Library Alpha 2 (RockPatch 1.05, TrainBridgeSet): on a tile of the
	// rail set (here at 300) the cells' bridge decks are looked at, as on
	// the concrete set's: the infantryman below is not seen, one on the
	// deck is.
	world->At(5, 5).IsoTileTypeIndex = 305;
	for (bool library : {false, true}) {
		if (library) {
			Alpha2Rail::Choose(300);
		}
		unit.Disguised = true;
		unit.Disguise = mirages[0];
		Unsorted::CurrentFrame = Frame + 10;
		t.Unit.RadarFlashes = 0;
		unit.UpdateDisguise();
		Check(library ? "rail tile alpha2: the infantry below not seen" : "rail tile: the infantry seen without the library",
			unit.Disguised == library);
		if (library) {
			world->At(6, 5).FirstObject = nullptr;
			world->At(6, 5).AltObject = &t.Infantry;
			Unsorted::CurrentFrame = Frame + 11;
			unit.UpdateDisguise();
			Check("rail tile alpha2: the infantry on the deck seen", !unit.Disguised);
			world->At(6, 5).AltObject = nullptr;
		}
		Library::Clear();
	}
	world->At(5, 5).IsoTileTypeIndex = 0;
	world->At(6, 5).FirstObject = nullptr;
	Game::IsActive = false;

	// The mind control ring: hidden while disguised from another player.
	Ready(t);
	unit.MindControlRingAnim = &t.Ring;
	unit.Disguised = true;
	unit.Disguise = mirages[1];
	t.Ring.Invisible = false;
	unit.UpdateDisguise();
	Check("ring: hidden from others", t.Ring.Invisible);
	t.House.IsInPlayerControl = true;
	unit.UpdateDisguise();
	Check("ring: the player's own is shown", !t.Ring.Invisible);
	t.House.IsInPlayerControl = false;
	unit.Disguised = false;
	unit.Disguise = nullptr;
	t.Type.DisguiseWhenStill = false;
	t.Ring.Invisible = true;
	unit.UpdateDisguise();
	Check("ring: shown when not disguised", !t.Ring.Invisible);
	unit.MindControlRingAnim = nullptr;
	Unsorted::CurrentFrame = Frame;
}

} // namespace

int main()
{
	world = new World;
	Things * const things = new Things;
	TestAStarAttempt(*things);
	TestHarvesting(*things);
	TestDisguise(*things);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
