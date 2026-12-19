// VERIFIES 0x75AEC0
// The infantry locomotor's step (WalkLocomotionClass::Movement_AI, wave 13b,
// middle range), on the wave 10a world (16 x 16 cells of flat clear ground,
// the rim closed). Expected values by hand from the disassembly; the
// facings and steps from the small Python model of the chopped x87
// arithmetic used for the mech's step (east is 16,383, which steps along X
// by exactly the speed; north is 0, which steps 19.99999998 leptons for a
// speed of 20, truncated toward zero). The walker stands on the south-east
// infantry spot of its cell (+192 on both axes), so the spot a cell ahead
// is that cell's south-east spot, which the converted Set_Head_To_Coord
// (0x75C240, verified in w13m_walk) gives back unchanged on empty ground.
// The locomotor's Stop_Moving (slot 18) and Do_Turn (slot 19) are counted
// and run their converted bodies; the walker answers slot 107 itself (from
// a script for the step's own questions, recorded; else 7 on the rim and 0
// inside), slot 179 from a script, slot 318 from FoundAnswer, slot 334 from
// Speed, and records slots 60, 99, 125, 317, 318, 338 and 339. The real
// path search (FootClass::UpdatePathfinding, AStarClass, verified in
// w11l_findpath) finds the way from (5, 8) to (9, 8): east four times. The
// crate pick-up (CellClass::CollectCrate, 0x481A00) is real since wave 14b:
// W14m::CrateProbe's crates show it (taken, or refused with the cell
// noted; its Kill device kills the walker while a crate is taken).
#include "w10a_world.h"
#include "w14m_crateprobe.h"
#include "w24l_standinlocomotor.h"

#include "astar/astarclass.h"
#include "game/initialvalues.h"
#include "library/library.h"
#include "locomotion/walklocomotionclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "tube/tubeclass.h"
#include "unittype/unittypeclass.h"

#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

CoordStruct Centre(int x, int y, int z = 0)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, z};
}

// The south-east infantry spot of a cell.
CoordStruct Spot(int x, int y, int z = 0)
{
	return CoordStruct{x * 256 + 192, y * 256 + 192, z};
}

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

CoordStruct const Zero{0, 0, 0};

// The facing east (see the header).
unsigned short const East = 16383;

// The TechnoClass constructor appends to TechnoClass::Array: dropped again.
struct TechnoArrayGuard
{
	int Count = TechnoClass::Array.Count;
	~TechnoArrayGuard()
	{
		while (TechnoClass::Array.Count > Count) {
			TechnoClass::Array.RemoveItem(TechnoClass::Array.Count - 1);
		}
	}
};

class Strider : public FakeUnit
{
public:
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override
	{
		// The path request's questions (about the destination, with no
		// facing; the search's, from a cell) are not scripted.
		if (!Script.empty() && static_cast<int>(facing) != -1 && source == nullptr) {
			++Asked;
			LastAsked = destination;
			LastFacing = static_cast<int>(facing);
			LastLevel = level;
			LastAlt = alt;
			int const answer = Script.front();
			Script.erase(Script.begin());
			return answer;
		}
		CellStruct const at = destination->MapCoords;
		if (at.X <= 0 || at.Y <= 0 || at.X >= World::Side - 1 || at.Y >= World::Side - 1) {
			return 7;
		}
		return 0;
	}
	bool IsInSameZoneAsCoords(CoordStruct const & coords) override
	{
		ZoneAsked.push_back(coords);
		if (ZoneAnswers.empty()) {
			return true;
		}
		bool const answer = ZoneAnswers.front();
		ZoneAnswers.erase(ZoneAnswers.begin());
		return answer;
	}
	int GetCurrentSpeed() const override { return Speed; }
	void vt_entry_548() override { ++Waits; }
	void vt_entry_4F4() override { ++HuntsEnded; }
	void vt_entry_54C() override { ++Told; }
	bool vt_entry_4F8() override
	{
		++Founds;
		return FoundAnswer;
	}
	void UpdatePosition(int how) override { Positions.push_back(how); }
	void MarkAllOccupationBits(CoordStruct const & coords) override
	{
		++Claims;
		LastClaim = coords;
	}
	void Override_Mission(Mission mission, AbstractClass * target, AbstractClass * destination) override
	{
		++Orders;
		LastOrder = mission;
		LastOrderTarget = target;
		LastOrderDestination = destination;
	}
	void Put(CoordStruct const & at)
	{
		Location = at;
		CurrentMapCoords = CellStruct{static_cast<short>(at.X / 256), static_cast<short>(at.Y / 256)};
	}
	mutable std::vector<int> Script;
	mutable int Asked = 0;
	mutable CellClass * LastAsked = nullptr;
	mutable int LastFacing = -1;
	mutable int LastLevel = -2;
	mutable bool LastAlt = false;
	std::vector<bool> ZoneAnswers;
	std::vector<CoordStruct> ZoneAsked;
	int Speed = 20;
	int Waits = 0;
	int HuntsEnded = 0;
	int Told = 0;
	mutable int Founds = 0;
	bool FoundAnswer = false;
	std::vector<int> Positions;
	int Claims = 0;
	CoordStruct LastClaim{};
	int Orders = 0;
	Mission LastOrder = Mission::None;
	AbstractClass * LastOrderTarget = nullptr;
	AbstractClass * LastOrderDestination = reinterpret_cast<AbstractClass *>(1);
};

// What stands in a cell: its scatter orders recorded.
class Blocker : public FakeUnit
{
public:
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		++Scatters;
		LastScatter = coords;
		LastIgnoreMission = ignoreMission;
		LastIgnoreDestination = ignoreDestination;
	}
	int Scatters = 0;
	CoordStruct LastScatter{1, 1, 1};
	bool LastIgnoreMission = false;
	bool LastIgnoreDestination = false;
};

class Legs : public WalkLocomotionClass
{
public:
	void OPENYR_SYSTEM_CALL Stop_Moving() override
	{
		++Stops;
		WalkLocomotionClass::Stop_Moving();
	}
	void OPENYR_SYSTEM_CALL Do_Turn(DirStruct facing) override
	{
		++Turns;
		LastTurn = facing.Raw;
		WalkLocomotionClass::Do_Turn(facing);
	}
	int Stops = 0;
	int Turns = 0;
	unsigned short LastTurn = 0xFFFF;
};

HouseClass * house = nullptr;
UnitTypeClass * type = nullptr;

struct Rig
{
	explicit Rig(CoordStruct const & at)
	{
		Unit.Type = type;
		Unit.Owner = house;
		Unit.ThreatAvoidanceCoefficient = 0.0;
		Unit.IsInPlayfield = false;
		Unit.IsAlive = true;
		Unit.InLimbo = false;
		Unit.Put(at);
		Loco.Owner = &Unit;
		Loco.LinkedTo = &Unit;
		Loco.IsMoving = true;
	}
	~Rig()
	{
		Unit.Type = nullptr;
		Unit.Target = nullptr;
		Loco.Owner = nullptr;
		Loco.LinkedTo = nullptr;
	}
	// Heading for (9, 8) along a path east, the delay over, at half speed.
	void Ready()
	{
		Loco.MovingDestination = Centre(9, 8);
		Loco.HeadToCoord = Zero;
		Unit.SpeedPercentage = 0.5;
		for (int i = 0; i < 24; ++i) {
			Unit.PathDirections[i] = i < 4 ? 2 : -1;
		}
		Unit.PathDelayTimer = CDTimerClass{};
	}
	TechnoArrayGuard Guard;
	Strider Unit;
	Legs Loco;
	LentLocomotor Lent{Unit}; // the unit's own (asked for its destination): the stand-in
};

void Tidy()
{
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			CellClass & cell = world.At(x, y);
			cell.Flags = 0;
			cell.FirstObject = nullptr;
			cell.AltObject = nullptr;
			cell.OccupationFlags = 0;
			cell.AltOccupationFlags = 0;
			cell.OverlayTypeIndex = -1;
			cell.Land = LandType::Clear;
		}
	}
}


// [General] BlockagePathDelay (RulesClass +0x1768, declared in wave 14a):
// the rules' value the function reads.
int SetBlockageDelay(RulesClass & rules, int value)
{
	rules.BlockagePathDelay = value;
	return value;
}

// --- Nowhere to go, no path ----------------------------------------------------

void TestIdle()
{
	Tidy();
	RulesClass & rules = *RulesClass::Instance;
	rules.PathDelay = 0.5; // 450 frames
	{
		// Nowhere to go: a speed above 0 set to 0, unflagged.
		Rig rig(Centre(5, 8));
		rig.Unit.SpeedPercentage = 0.5;
		rig.Unit.ShouldScanForTarget = true;
		rig.Loco.Movement_AI(true);
		Check("nowhere: stopped, unflagged", rig.Unit.SpeedPercentage == 0.0 && !rig.Unit.ShouldScanForTarget
			&& rig.Loco.Stops == 0);
	}
	{
		// No path, the path delay running: slot 338 told, nothing asked.
		Rig rig(Centre(5, 8));
		rig.Ready();
		rig.Unit.PathDirections[0] = -1;
		rig.Unit.PathDelayTimer.Start(10);
		rig.Loco.Movement_AI(true);
		Check("no path, waiting: slot 338, nothing more", rig.Unit.Waits == 1 && rig.Unit.ZoneAsked.empty()
			&& rig.Unit.PathDelayTimer.TimeLeft == 10 && rig.Unit.SpeedPercentage == 0.5);
	}
	// No path found (the request told no, slot 179 scripted).
	auto noPath = [](Rig & rig, bool reachable) {
		rig.Unit.PathDirections[0] = -1;
		rig.Unit.PathDelayTimer = CDTimerClass{};
		rig.Unit.ZoneAnswers = {false, reachable};
		rig.Unit.ZoneAsked.clear();
		rig.Unit.SpeedPercentage = 0.5;
		rig.Loco.IsMoving = true;
		rig.Loco.IsReallyMoving = true;
		rig.Loco.MovingDestination = Centre(9, 8);
		rig.Loco.Movement_AI(true);
	};
	{
		// Out of reach: the delay, not really moving, no destination, not
		// stopped, no hunt ended.
		Rig rig(Centre(5, 8));
		rig.Ready();
		noPath(rig, false);
		Check("out of reach: the delay, no destination", rig.Unit.ZoneAsked.size() == 2
			&& Same(rig.Unit.ZoneAsked[1], Centre(9, 8)) && rig.Unit.PathDelayTimer.StartTime == Unsorted::CurrentFrame
			&& rig.Unit.PathDelayTimer.TimeLeft == 450 && rig.Unit.DestinationsSet == 1 && rig.Unit.LastDestinationSet == nullptr);
		Check("out of reach: not stopped, not really moving", rig.Loco.Stops == 0 && rig.Loco.IsMoving
			&& !rig.Loco.IsReallyMoving && rig.Unit.SpeedPercentage == 0.5 && rig.Unit.HuntsEnded == 0);
	}
	{
		// In reach, 1,024 leptons away: slot 317 first; [General] CloseEnough
		// 1,100 is close: no destination, stopped (Stop_Moving's own flags,
		// slot 339 told).
		rules.CloseEnough = 1100;
		Rig rig(Centre(5, 8));
		rig.Ready();
		rig.Unit.PathWaitTimes = 3;
		noPath(rig, true);
		Check("close: a hunt ended, no destination, stopped", rig.Unit.HuntsEnded == 1 && rig.Unit.DestinationsSet == 1
			&& rig.Unit.PathWaitTimes == 3 && rig.Loco.Stops == 1 && !rig.Loco.IsMoving && !rig.Loco.IsReallyMoving
			&& rig.Unit.Told == 1 && rig.Unit.SpeedPercentage == 0.0);
		// Tethered: not close; a wait used up, stopped.
		rig.Unit.IsTether = true;
		noPath(rig, true);
		Check("close, tethered: a wait less, stopped", rig.Unit.DestinationsSet == 1 && rig.Unit.PathWaitTimes == 2
			&& rig.Loco.Stops == 2 && rig.Unit.HuntsEnded == 2);
		rig.Unit.IsTether = false;
		// Far (1,000): a wait less.
		rules.CloseEnough = 1000;
		noPath(rig, true);
		Check("far: a wait less", rig.Unit.DestinationsSet == 1 && rig.Unit.PathWaitTimes == 1 && rig.Loco.Stops == 3);
		// Out of waits, off the playfield: unflagged; no zone asked, the
		// destination kept; a target's destination asked (the cell's
		// coordinates), the target kept.
		rig.Unit.PathWaitTimes = 0;
		rig.Unit.ShouldScanForTarget = true;
		rig.Unit.Target = &world.At(12, 12);
		noPath(rig, true);
		Check("out of waits: unflagged, kept, stopped", !rig.Unit.ShouldScanForTarget && rig.Unit.DestinationsSet == 1
			&& rig.Unit.TargetsSet == 0 && rig.Loco.Stops == 4 && rig.Unit.PathWaitTimes == 0);
		// On the playfield: the zones asked (MapClass::AreCellsInSameZone,
		// as the map answers them).
		rig.Unit.IsInPlayfield = true;
		CellStruct const here{5, 8};
		CellStruct const there{9, 8};
		CellStruct const theirs{12, 12};
		bool const reaches = MapClass::Instance.AreCellsInSameZone(&here, &there, type->MovementZone, false, false, false);
		bool const reachesTarget = MapClass::Instance.AreCellsInSameZone(&here, &theirs, type->MovementZone, false, false, false);
		noPath(rig, true);
		Check("out of waits on the playfield: by the zones", rig.Unit.DestinationsSet == (reaches ? 1 : 2)
			&& rig.Unit.TargetsSet == (reachesTarget ? 0 : 1) && rig.Loco.Stops == 5);
		rig.Unit.IsInPlayfield = false;
		rig.Unit.Target = nullptr;
	}
	{
		// A path found and slot 318 answering true: ten waits, nothing more.
		Rig rig(Spot(5, 8));
		rig.Ready();
		rig.Unit.PathDirections[0] = -1;
		rig.Unit.FoundAnswer = true;
		rig.Loco.Movement_AI(true);
		Check("found, slot 318 true: ten waits, the step ends", rig.Unit.Founds == 1 && rig.Unit.PathWaitTimes == 10
			&& rig.Unit.PathDirections[0] == 2 && Same(rig.Loco.HeadToCoord, Zero) && rig.Loco.Turns == 0);
	}
	rules.CloseEnough = 0;
	rules.PathDelay = 0.0;
}

// --- The next cell ------------------------------------------------------------

void TestNext()
{
	Tidy();
	RulesClass & rules = *RulesClass::Instance;
	rules.PathDelay = 0.5;
	CoordStruct const east = Spot(6, 8);
	{
		// No path: one found (east four times), ten waits, slot 318 asked,
		// the path delay started and then restarted with no time by the path
		// request; the cell ahead free: its spot headed for (its crate,
		// marked there), really moving, facing east at once, full speed.
		Rig rig(Spot(5, 8));
		rig.Ready();
		rig.Unit.PathDirections[0] = -1;
		rig.Unit.ShouldScanForTarget = true;
		W14m::CrateProbe probe;
		probe.Put(world.At(6, 8), true);
		rig.Loco.Movement_AI(true);
		Check("path found: east four times, ten waits, its delay", rig.Unit.PathDirections[0] == 2 && rig.Unit.PathDirections[3] == 2
			&& rig.Unit.PathDirections[4] == -1 && rig.Unit.PathWaitTimes == 10 && rig.Unit.Founds == 1
			&& rig.Unit.PathDelayTimer.StartTime == Unsorted::CurrentFrame && rig.Unit.PathDelayTimer.TimeLeft == 0);
		Check("free: headed for the spot ahead (its crate, marked)", Same(rig.Loco.HeadToCoord, east)
			&& !probe.HasCrate(world.At(6, 8)) && probe.Refused.empty() && rig.Unit.Claims == 1
			&& Same(rig.Unit.LastClaim, east));
		Check("free: really moving, facing east, full speed, unflagged", rig.Loco.IsReallyMoving && rig.Loco.Turns == 1
			&& rig.Loco.LastTurn == East && rig.Unit.PrimaryFacing.Current().Raw == East && rig.Unit.SpeedPercentage == 1.0
			&& !rig.Unit.ShouldScanForTarget && !rig.Unit.unknown_bool_68B && rig.Unit.Waits == 0);
	}
	{
		// The question asked (the cell, east, level 0, the bridge's bits); a
		// bridge there differs from where the object is: noted.
		Rig rig(Spot(5, 8));
		rig.Ready();
		world.At(6, 8).Flags |= 0x100u;
		rig.Unit.Script = {0};
		rig.Loco.Movement_AI(true);
		Check("asked: the cell, east, level 0, the bridge's bits", rig.Unit.Asked == 1 && rig.Unit.LastAsked == &world.At(6, 8)
			&& rig.Unit.LastFacing == 2 && rig.Unit.LastLevel == 0 && rig.Unit.LastAlt);
		Check("asked: the bridge change noted", rig.Unit.unknown_bool_68B);
		world.At(6, 8).Flags = 0;
		// The crate refused: speed 0, unflagged, heading nowhere, not turned.
		rig.Ready();
		W14m::CrateProbe probe;
		probe.Put(world.At(6, 8), false);
		rig.Loco.IsReallyMoving = false;
		rig.Unit.ShouldScanForTarget = true;
		rig.Unit.Script = {0};
		int const turns = rig.Loco.Turns;
		rig.Loco.Movement_AI(true);
		Check("crate refused: the crate of the cell ahead", probe.Refused.size() == 1 && probe.Refused[0].X == 6
			&& probe.Refused[0].Y == 8 && probe.Houses.size() == 1 && probe.Houses[0] == rig.Unit.Owner);
		Check("crate refused: stopped, not turned", rig.Unit.SpeedPercentage == 0.0 && !rig.Unit.ShouldScanForTarget
			&& Same(rig.Loco.HeadToCoord, Zero) && rig.Loco.Turns == turns && !rig.Loco.IsReallyMoving);
		// Killed by its crate (taken): really moving, nothing more.
		rig.Ready();
		probe.Put(world.At(6, 8), true);
		probe.Kill = &rig.Unit;
		rig.Unit.ShouldScanForTarget = true;
		rig.Unit.Script = {0};
		rig.Loco.Movement_AI(true);
		probe.Kill = nullptr;
		Check("killed by the crate: taken, the walker dead", !probe.HasCrate(world.At(6, 8)) && !rig.Unit.IsAlive);
		Check("killed by the crate: really moving, not turned", rig.Loco.IsReallyMoving && rig.Loco.Turns == turns
			&& Same(rig.Loco.HeadToCoord, east) && rig.Unit.SpeedPercentage == 0.5 && rig.Unit.ShouldScanForTarget);
		rig.Unit.IsAlive = true;
	}
	{
		// Something destroyable (4) and a wall there, no one: its cell
		// attacked, then stopped with no path (not really moving, slot 338).
		// No crusher shortcut (unlike the mech's).
		Rig rig(Spot(5, 8));
		OverlayTypeClass sandbags;
		OverlayTypeClass wall;
		sandbags.ArrayIndex = 0;
		wall.ArrayIndex = 1;
		wall.Wall = true;
		OverlayTypeClass::Array.AddItem(&sandbags);
		OverlayTypeClass::Array.AddItem(&wall);
		world.At(6, 8).OverlayTypeIndex = 1;
		type->Crusher = true;
		rig.Ready();
		rig.Loco.IsReallyMoving = true;
		rig.Unit.ShouldScanForTarget = true;
		rig.Unit.Script = {4};
		rig.Loco.Movement_AI(false);
		Check("a wall: its cell attacked", rig.Unit.Orders == 1 && rig.Unit.LastOrder == Mission::Attack
			&& rig.Unit.LastOrderTarget == &world.At(6, 8) && rig.Unit.LastOrderDestination == nullptr);
		Check("a wall: no path, stopped, unflagged", rig.Unit.PathDirections[0] == -1 && rig.Unit.SpeedPercentage == 0.0
			&& rig.Loco.Stops == 1 && !rig.Unit.ShouldScanForTarget && rig.Unit.Waits == 1 && !rig.Loco.IsReallyMoving);
		// The overlay of index 0 for a Crusher: still not headed for.
		world.At(6, 8).OverlayTypeIndex = 0;
		rig.Ready();
		rig.Unit.Script = {4};
		rig.Loco.Movement_AI(false);
		Check("index 0, a crusher: not headed for, stopped", Same(rig.Loco.HeadToCoord, Zero) && rig.Unit.Orders == 1
			&& rig.Loco.Stops == 2 && !rig.Unit.IsCrushingSomething);
		type->Crusher = false;
		world.At(6, 8).OverlayTypeIndex = -1;
		OverlayTypeClass::Array.Clear();
		// An enemy there (5): attacked; a friend: not.
		HouseClass other;
		other.ArrayIndex = 5;
		Blocker enemy;
		enemy.Owner = &other;
		enemy.Location = east;
		world.At(6, 8).FirstObject = &enemy;
		rig.Ready();
		rig.Unit.Script = {5};
		rig.Loco.Movement_AI(false);
		Check("an enemy: attacked, stopped", rig.Unit.Orders == 2 && rig.Unit.LastOrderTarget == &enemy && rig.Loco.Stops == 3);
		enemy.Owner = house;
		rig.Ready();
		rig.Unit.Script = {5};
		rig.Loco.Movement_AI(false);
		Check("a friend: not attacked, stopped", rig.Unit.Orders == 2 && rig.Loco.Stops == 4);
		// Retrying: the path asked for again (no delay), the second answer
		// (free): headed for, not stopped.
		rig.Ready();
		rig.Unit.ZoneAsked.clear();
		rig.Unit.Script = {4, 0};
		rig.Loco.Movement_AI(true);
		Check("destroyable, retry: a new path, headed for", rig.Unit.Orders == 2 && rig.Loco.Stops == 4
			&& rig.Unit.ZoneAsked.size() == 1 && rig.Unit.PathDelayTimer.TimeLeft == 0 && Same(rig.Loco.HeadToCoord, east)
			&& rig.Unit.Script.empty());
		world.At(6, 8).FirstObject = nullptr;
		enemy.Owner = nullptr;
		// An unknown answer (8): stopped with no path.
		rig.Ready();
		rig.Unit.Script = {8};
		rig.Loco.Movement_AI(true);
		Check("an unknown answer: stopped", rig.Unit.PathDirections[0] == -1 && rig.Loco.Stops == 5);
	}
	{
		// No way (7): without retrying, nothing but not really moving and
		// slot 338; retrying, the path asked again.
		Rig rig(Spot(5, 8));
		rig.Ready();
		rig.Loco.IsReallyMoving = true;
		rig.Unit.Script = {7};
		rig.Loco.Movement_AI(false);
		Check("no way: nothing", rig.Unit.PathDirections[0] == 2 && rig.Loco.Stops == 0 && rig.Unit.SpeedPercentage == 0.5
			&& rig.Unit.Waits == 1 && !rig.Loco.IsReallyMoving);
		rig.Unit.Script = {1};
		rig.Loco.Movement_AI(false);
		Check("cloaked: nothing more", rig.Unit.PathDirections[0] == 2 && rig.Loco.Stops == 0 && rig.Unit.Waits == 2);
		rig.Unit.Script = {7, 0};
		rig.Loco.Movement_AI(true);
		Check("no way, retry: a new path, headed for", rig.Unit.ZoneAsked.size() == 1 && Same(rig.Loco.HeadToCoord, east));
		// A gate (3): ten waits, nothing else.
		rig.Ready();
		rig.Unit.PathWaitTimes = 2;
		rig.Unit.Script = {3};
		rig.Loco.Movement_AI(true);
		Check("gate: ten waits", rig.Unit.PathWaitTimes == 10 && rig.Loco.Stops == 0 && Same(rig.Loco.HeadToCoord, Zero));
	}
	{
		// Held for now (6): 962 leptons from the destination (the length of
		// (960, 64, 0), truncated); with CloseEnough 1,100 it stops there for
		// good.
		Rig rig(Spot(5, 8));
		Blocker blocker;
		blocker.Owner = house;
		blocker.Location = east;
		Blocker above;
		above.Owner = house;
		above.Location = east;
		world.At(6, 8).FirstObject = &blocker;
		world.At(6, 8).AltObject = &above;
		rules.CloseEnough = 1100;
		rig.Ready();
		rig.Unit.Script = {6};
		rig.Loco.Movement_AI(false);
		Check("held, close: stopped for good", rig.Loco.Stops == 1 && !rig.Loco.IsMoving && rig.Unit.DestinationsSet == 1
			&& rig.Unit.PathDirections[0] == -1 && rig.Unit.SpeedPercentage == 0.0 && blocker.Scatters == 0
			&& Same(rig.Loco.HeadToCoord, Zero) && rig.Unit.Told == 1);
		// Just beyond (962): scattered.
		rules.CloseEnough = 962;
		rig.Ready();
		rig.Loco.IsMoving = true;
		rig.Unit.Script = {6};
		rig.Loco.Movement_AI(false);
		Check("held, 962 is not within 962: scattered", blocker.Scatters == 1 && rig.Loco.Stops == 1);
		rules.CloseEnough = 1100;
		// In radio contact: scattered (forced), nothing else.
		if (rig.Unit.RadioLinks.Capacity == 0) {
			rig.Unit.SetLinkCount(1);
		}
		rig.Unit.RadioLinks.Items[0] = &blocker;
		rig.Ready();
		rig.Loco.IsMoving = true;
		rig.Unit.Script = {6};
		rig.Loco.Movement_AI(false);
		rig.Unit.RadioLinks.Items[0] = nullptr;
		Check("held, in contact: scattered", blocker.Scatters == 2 && Same(blocker.LastScatter, Zero) && blocker.LastIgnoreMission
			&& blocker.LastIgnoreDestination && rig.Loco.Stops == 1 && rig.Unit.SpeedPercentage == 0.5 && rig.Unit.PathDirections[0] == 2);
		// In a tunnel: scattered.
		world.At(5, 8).Land = LandType::Tunnel;
		rig.Unit.Script = {6};
		rig.Loco.Movement_AI(false);
		world.At(5, 8).Land = LandType::Clear;
		Check("held, in a tunnel: scattered", blocker.Scatters == 3 && rig.Loco.Stops == 1);
		// Far (900), a bridge head more than two levels below: the bridge's
		// content.
		int const level = InitialValues::g_b45c28;
		rules.CloseEnough = 900;
		world.At(6, 8).Flags |= 0x100u;
		rig.Unit.Put(Spot(5, 8, 3 * level));
		rig.Unit.Script = {6};
		rig.Loco.Movement_AI(false);
		Check("held under a bridge, three levels: the bridge's content", above.Scatters == 1 && blocker.Scatters == 3);
		rig.Unit.Put(Spot(5, 8, 2 * level));
		rig.Unit.Script = {6};
		rig.Loco.Movement_AI(false);
		Check("held under a bridge, two levels: the ground's", above.Scatters == 1 && blocker.Scatters == 4);
		world.At(6, 8).Flags = 0;
		rig.Unit.Put(Spot(5, 8));
		// Retrying: the path again, the second answer.
		rig.Ready();
		rig.Unit.ZoneAsked.clear();
		rig.Unit.Script = {6, 0};
		rig.Loco.Movement_AI(true);
		Check("held, retry: a new path, headed for", blocker.Scatters == 4 && rig.Unit.ZoneAsked.size() == 1
			&& Same(rig.Loco.HeadToCoord, east));
		world.At(6, 8).FirstObject = nullptr;
		world.At(6, 8).AltObject = nullptr;
		blocker.Owner = nullptr;
		above.Owner = nullptr;
	}
	{
		// Blocked by something moving (2): the blockage wait starts; the path
		// delay running: nothing else (not turned, unlike the mech).
		Rig rig(Spot(5, 8));
		rig.Ready();
		int const delay = SetBlockageDelay(rules, 0);
		rig.Unit.PathDelayTimer.Start(100);
		rig.Unit.Script = {2};
		rig.Loco.Movement_AI(true);
		Check("blocked, the delay running: waiting, nothing more", rig.Unit.IsWaitingBlockagePath
			&& rig.Unit.BlockagePathTimer.StartTime == Unsorted::CurrentFrame && rig.Unit.BlockagePathTimer.TimeLeft == delay
			&& rig.Loco.Turns == 0 && rig.Unit.PathDirections[0] == 2 && rig.Unit.ZoneAsked.empty() && rig.Unit.Waits == 1);
		// The delay over: a path asked for (mode 2, the blockage wait of 0
		// being over) and found (slot 318 told), the delay restarted.
		rig.Unit.PathDelayTimer = CDTimerClass{};
		rig.Unit.Script = {2};
		rig.Loco.Movement_AI(true);
		Check("blocked, the delay over: found (slot 318), the delay", rig.Unit.Founds == 1
			&& rig.Unit.PathDelayTimer.TimeLeft == 450 && rig.Unit.PathDirections[0] != -1);
		// None found, in reach: slot 317; out of reach: no destination.
		rig.Unit.PathDelayTimer = CDTimerClass{};
		rig.Unit.ZoneAnswers = {false, true};
		rig.Unit.Script = {2};
		rig.Loco.Movement_AI(true);
		Check("blocked, none found, in reach: slot 317", rig.Unit.HuntsEnded == 1 && rig.Unit.DestinationsSet == 0);
		rig.Unit.PathDelayTimer = CDTimerClass{};
		rig.Unit.ZoneAnswers = {false, false};
		rig.Unit.Script = {2};
		rig.Loco.Movement_AI(true);
		Check("blocked, none found, out of reach: no destination", rig.Unit.HuntsEnded == 1 && rig.Unit.DestinationsSet == 1);
		rig.Unit.IsWaitingBlockagePath = false;
	}
	{
		// The tunnel (step 8): no tunnel here: no path, nowhere, stopped, no
		// destination.
		Rig rig(Centre(5, 8));
		rig.Ready();
		rig.Unit.PathDirections[0] = 8;
		rig.Unit.PathDirections[1] = 6;
		rig.Loco.Movement_AI(true);
		Check("no tunnel: no path, stopped, no destination", rig.Unit.PathDirections[0] == -1 && rig.Unit.PathDirections[1] == 6
			&& rig.Loco.Stops == 1 && rig.Unit.DestinationsSet == 1 && Same(rig.Loco.HeadToCoord, Zero));
		// A tube from (5, 8) to (9, 8), four steps east, the exit four
		// levels up.
		int const level = InitialValues::g_b45c28;
		CellStruct const mouth{5, 8};
		TubeClass * const tube = new TubeClass(&mouth, 2);
		int const index = world.At(5, 8).TubeIndex;
		tube->ExitCell = CellStruct{9, 8};
		for (int i = 0; i < 4; ++i) {
			tube->Faces[i] = 2;
		}
		tube->FaceCount = 4;
		world.At(9, 8).Level = 4;
		rig.Ready();
		rig.Unit.PathDirections[0] = 8;
		rig.Unit.PathDirections[1] = 6;
		rig.Unit.Put(Centre(5, 8, 40));
		int const marks = rig.Unit.Marks;
		rig.Loco.Movement_AI(true);
		Check("tunnel: lifted, its cell let go", rig.Unit.Marks == marks + 1 && rig.Unit.LastMark == MarkType::Up
			&& Same(rig.Unit.LastUnmarked, Centre(5, 8, 40)));
		Check("tunnel: headed for the exit's centre, the path up a step, the current cell kept",
			Same(rig.Loco.HeadToCoord, Centre(9, 8)) && rig.Unit.PathDirections[0] == 6 && rig.Unit.PathDirections[23] == -1
			&& rig.Unit.CurrentMapCoords.X == 5 && rig.Unit.TubeIndex == index && rig.Unit.TubeFaceIndex == 0);
		Check("tunnel: the first step's place", rig.Unit.CurrentTunnelCoords.X == Centre(6, 8).X
			&& rig.Unit.CurrentTunnelCoords.Y == Centre(6, 8).Y);
		CheckIs("tunnel: a quarter of the climb above the ground under it", rig.Unit.CurrentTunnelCoords.Z, level);
		// A tube of no steps: an integer divide fault in the executable; FIX
		// LocomotorTunnelNoSteps climbs nothing.
		if constexpr (Fixes::Enabled) {
			tube->FaceCount = 0;
			rig.Loco.HeadToCoord = Zero;
			rig.Unit.PathDirections[0] = 8;
			rig.Loco.Movement_AI(true);
			CheckIs("tunnel of no steps: the ground's height (fix)", rig.Unit.CurrentTunnelCoords.Z, 0);
		}
		world.At(9, 8).Level = 0;
		rig.Unit.TubeIndex = -1;
		delete tube;
		world.At(5, 8).TubeIndex = -1;
	}
	rules.CloseEnough = 0;
	rules.PathDelay = 0.0;
}

// --- Walking ----------------------------------------------------------------

void TestWalk()
{
	Tidy();
	{
		// On its way east (256 leptons off): really moving, full speed,
		// facing east at once, no longer waiting; a frozen walker is not
		// let go (unlike the mech); a step of its speed (20) along X within
		// the cell, IsOnMap kept, no marks.
		Rig rig(Centre(5, 8));
		rig.Ready();
		rig.Loco.HeadToCoord = Centre(6, 8);
		rig.Unit.IsOnMap = true;
		rig.Unit.FrozenStill = true;
		rig.Unit.IsWaitingBlockagePath = true;
		rig.Unit.ShouldScanForTarget = true;
		int const marks = rig.Unit.Marks;
		rig.Loco.Movement_AI(true);
		Check("walking: really moving, full speed, facing east", rig.Loco.IsReallyMoving && rig.Unit.SpeedPercentage == 1.0
			&& rig.Loco.Turns == 1 && rig.Loco.LastTurn == East && rig.Unit.PrimaryFacing.Current().Raw == East);
		Check("walking: not waiting, still frozen, nothing let go", !rig.Unit.IsWaitingBlockagePath && rig.Unit.FrozenStill
			&& rig.Unit.Unmarks == 0);
		Check("walking: twenty leptons east, within the cell", Same(rig.Unit.Location, CoordStruct{5 * 256 + 148, 8 * 256 + 128, 0})
			&& rig.Unit.IsOnMap && rig.Unit.Marks == marks && !rig.Unit.ShouldScanForTarget);
		// Across the cell's edge: lifted and put down, moved.
		rig.Unit.Location = CoordStruct{5 * 256 + 250, 8 * 256 + 128, 0};
		rig.Loco.Movement_AI(true);
		Check("walking: into the next cell", Same(rig.Unit.Location, CoordStruct{6 * 256 + 14, 8 * 256 + 128, 0})
			&& rig.Unit.Marks == marks + 2 && rig.Unit.LastMark == MarkType::Down && rig.Unit.Unmarks == 0);
		// Off a bridge: the cell left a bridge head, the new one not.
		rig.Unit.OnBridge = true;
		world.At(6, 8).Flags |= 0x100u;
		rig.Unit.Location = CoordStruct{6 * 256 + 250, 8 * 256 + 128, 0};
		rig.Loco.HeadToCoord = Centre(7, 8);
		rig.Loco.Movement_AI(true);
		Check("walking: off the bridge", !rig.Unit.OnBridge && rig.Unit.Location.X == 7 * 256 + 14);
		world.At(6, 8).Flags = 0;
		// Onto one four levels below the cell left.
		world.At(7, 8).Level = 4;
		world.At(8, 8).Flags |= 0x100u;
		rig.Unit.Location = CoordStruct{7 * 256 + 250, 8 * 256 + 128, 0};
		rig.Loco.HeadToCoord = Centre(8, 8);
		rig.Loco.Movement_AI(true);
		Check("walking: onto the bridge", rig.Unit.OnBridge);
		world.At(7, 8).Level = 0;
		world.At(8, 8).Flags = 0;
		rig.Unit.OnBridge = false;
		// North: 19.99999998 leptons, truncated.
		rig.Unit.Put(Centre(5, 8));
		rig.Loco.HeadToCoord = Centre(5, 7);
		rig.Loco.Movement_AI(true);
		Check("walking north: facing 0, twenty leptons up", rig.Loco.LastTurn == 0
			&& Same(rig.Unit.Location, CoordStruct{5 * 256 + 128, 8 * 256 + 108, 0}));
		// 17 leptons off: still walking.
		rig.Unit.Put(CoordStruct{6 * 256 + 111, 8 * 256 + 128, 0});
		rig.Loco.HeadToCoord = Centre(6, 8);
		rig.Loco.Movement_AI(true);
		Check("17 leptons off: a step", rig.Unit.Location.X == 6 * 256 + 131 && rig.Unit.Positions.empty());
		// Under EMP: not really moving, unflagged, nothing else.
		rig.Unit.Put(Centre(5, 8));
		rig.Loco.HeadToCoord = Centre(6, 8);
		rig.Unit.EMPLockRemaining = 5;
		rig.Unit.SpeedPercentage = 0.5;
		rig.Unit.ShouldScanForTarget = true;
		int const turns = rig.Loco.Turns;
		rig.Loco.Movement_AI(true);
		Check("under EMP: not walking", !rig.Loco.IsReallyMoving && !rig.Unit.ShouldScanForTarget && rig.Loco.Turns == turns
			&& Same(rig.Unit.Location, Centre(5, 8)) && rig.Unit.SpeedPercentage == 0.5);
		rig.Unit.EMPLockRemaining = 0;
	}
	{
		// Arrived (16 leptons off): lifted, placed where it headed, the path
		// up a step, its current cell; not waiting; heading nowhere (no
		// crate asked for the zero coordinate, marked where it stands); the
		// position told; put down; still going, still really moving.
		Rig rig(Centre(5, 8));
		rig.Ready();
		rig.Loco.HeadToCoord = Centre(6, 8);
		rig.Unit.Location = CoordStruct{6 * 256 + 112, 8 * 256 + 128, 7};
		rig.Unit.FrozenStill = false;
		rig.Unit.IsWaitingBlockagePath = true;
		rig.Unit.ShouldScanForTarget = true;
		W14m::CrateProbe probe;
		probe.Put(world.At(6, 8), true);
		probe.Put(world.At(7, 8), true);
		int const marks = rig.Unit.Marks;
		rig.Loco.Movement_AI(true);
		Check("arrived: placed, the path up a step", Same(rig.Unit.Location, Centre(6, 8)) && rig.Unit.PathDirections[0] == 2
			&& rig.Unit.PathDirections[2] == 2 && rig.Unit.PathDirections[3] == -1 && rig.Unit.CurrentMapCoords.X == 6);
		Check("arrived: heading nowhere", Same(rig.Loco.HeadToCoord, Zero) && probe.HasCrate(world.At(6, 8))
			&& probe.HasCrate(world.At(7, 8)) && rig.Unit.Claims == 1 && Same(rig.Unit.LastClaim, Centre(6, 8)));
		W14m::CrateProbe::Clear(world.At(6, 8));
		W14m::CrateProbe::Clear(world.At(7, 8));
		Check("arrived: not waiting, told, put down", !rig.Unit.FrozenStill && !rig.Unit.IsWaitingBlockagePath
			&& rig.Unit.Positions.size() == 1 && rig.Unit.Positions[0] == 2 && rig.Unit.Marks == marks + 2
			&& rig.Unit.LastMark == MarkType::Down && !rig.Unit.ShouldScanForTarget);
		Check("arrived: still going", rig.Loco.IsMoving && rig.Loco.IsReallyMoving && rig.Loco.Stops == 0
			&& rig.Unit.SpeedPercentage == 0.5 && rig.Unit.DestinationsSet == 0);
		// In the destination's cell (where the object goes, slot 19: its own
		// place without a locomotor), within two levels: stopped for good.
		int const level = InitialValues::g_b45c28;
		rig.Loco.MovingDestination = Centre(7, 8, 2 * level - 1);
		rig.Loco.HeadToCoord = Centre(7, 8);
		rig.Unit.Location = CoordStruct{7 * 256 + 128, 8 * 256 + 120, 0};
		rig.Loco.Movement_AI(true);
		Check("arrived at the destination: stopped for good", rig.Unit.DestinationsSet == 1 && rig.Unit.LastDestinationSet == nullptr
			&& rig.Loco.Stops == 1 && !rig.Loco.IsMoving && !rig.Loco.IsReallyMoving && rig.Unit.Told == 1
			&& rig.Unit.SpeedPercentage == 0.0 && rig.Unit.LastMark == MarkType::Down);
		// Two levels apart: not there yet.
		rig.Loco.IsMoving = true;
		rig.Loco.MovingDestination = Centre(8, 8, 2 * level);
		rig.Loco.HeadToCoord = Centre(8, 8);
		rig.Unit.Location = CoordStruct{8 * 256 + 128, 8 * 256 + 120, 0};
		rig.Loco.Movement_AI(true);
		Check("arrived, two levels below the destination: still going", rig.Unit.DestinationsSet == 1 && rig.Loco.Stops == 1
			&& rig.Loco.IsMoving);
		// The last step (no path after it): speed 0, the path stays empty.
		rig.Ready();
		for (int i = 0; i < 24; ++i) {
			rig.Unit.PathDirections[i] = -1;
		}
		rig.Unit.PathDirections[1] = 2;
		rig.Loco.HeadToCoord = Centre(6, 8);
		rig.Unit.Put(Centre(6, 8));
		rig.Loco.Movement_AI(true);
		Check("the last step: no path, speed 0", rig.Unit.PathDirections[0] == -1 && rig.Unit.SpeedPercentage == 0.0);
		// Falling once told: not put down, nothing more.
		rig.Ready();
		rig.Loco.HeadToCoord = Centre(6, 8);
		rig.Unit.Put(Centre(6, 8));
		rig.Unit.IsFallingDown = true;
		rig.Unit.ShouldScanForTarget = true;
		int const before = rig.Unit.Marks;
		rig.Loco.Movement_AI(true);
		Check("arrived, falling: not put down", rig.Unit.Marks == before + 1 && rig.Unit.LastMark == MarkType::Up
			&& rig.Unit.ShouldScanForTarget);
		rig.Unit.IsFallingDown = false;
	}
}

// --- Too fast (LIBRARY Delta4, Phobos 0.4) ------------------------------------

// A step of 70 leptons from 46 short of the place it heads for: gamemd
// passes it by 24, turns back and stops 46 short again, for good; from
// Delta 4 the step is cut to the 46 left and the next frame arrives.
void TestFast()
{
	Tidy();
	auto const run = [](Library::Id id, bool select, int & first, int & second, bool & arrived) {
		Library::Clear();
		if (select) {
			Library::Select(id);
		}
		Rig rig(Centre(6, 8));
		rig.Ready();
		rig.Unit.Speed = 70;
		rig.Loco.HeadToCoord = Centre(6, 8);
		rig.Unit.Location = CoordStruct{6 * 256 + 82, 8 * 256 + 128, 0};
		rig.Loco.Movement_AI(true);
		first = rig.Unit.Location.X - 6 * 256;
		rig.Loco.Movement_AI(true);
		second = rig.Unit.Location.X - 6 * 256;
		arrived = Same(rig.Loco.HeadToCoord, Zero) && Same(rig.Unit.Location, Centre(6, 8));
		Library::Clear();
	};
	int first = 0;
	int second = 0;
	bool arrived = false;
	run(Library::Id::Delta4, false, first, second, arrived);
	Check("too fast: past the place, back, never there", first == 152 && second < 128 - 17 && !arrived);
	run(Library::Id::Delta3, true, first, second, arrived);
	Check("too fast: Delta3 the same", first == 152 && second < 128 - 17 && !arrived);
	run(Library::Id::Delta4, true, first, second, arrived);
	Check("too fast: Delta4 lands on it, then arrives", first == 128 && second == 128 && arrived);
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	house = new HouseClass;
	type = new UnitTypeClass;
	type->SpeedType = 2; // the world's clear ground is open to speed type 2
	AStarClass::Instance.SetMapDimensions(MapClass::Instance.MapRect);
	AStarClass::Instance.AllocateLevelTables();
	int const savedClose = RulesClass::Instance->CloseEnough;
	TestIdle();
	TestNext();
	TestWalk();
	TestFast();
	RulesClass::Instance->CloseEnough = savedClose;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
