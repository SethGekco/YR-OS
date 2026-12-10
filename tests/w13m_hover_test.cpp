// VERIFIES 0x5164D0
// VERIFIES 0x514F70
// The hovercraft's path step and next cell (HoverLocomotionClass::Path_Step
// and Head_To_Next_Cell, wave 13b, middle range), on the wave 10a world (16
// x 16 cells of flat clear ground, the rim closed). Expected values by hand
// from the disassembly. The craft's Stop_Moving (slot 18) is counted and
// its Is_Moving (slot 4) can be scripted; the walker answers slot 107
// itself (from a script when one is set, recorded, but for the path
// request's questions; else 7 on the rim, 6
// for the one question asked of the first step's cell when Temp is set,
// else 0) and slot 179 from a script; it records its position updates
// (slot 99), cell claims (slot 60) and mission overrides (slot 125). The
// crate pick-up (CellClass::CollectCrate, 0x481A00) is real since wave
// 14b: W14m::CrateProbe's crates show it (taken, or refused with the cell
// noted). The real path search (FootClass::
// UpdatePathfinding, AStarClass, converted and verified in w11l_findpath)
// finds the way from (3, 8) to (8, 8): east five times. Distances are
// compared with [General] CloseEnough values well away from them (the
// game's square root is a table's).
#include "w10a_world.h"
#include "w14m_crateprobe.h"
#include "w24l_standinlocomotor.h"

#include "astar/astarclass.h"
#include "game/initialvalues.h"
#include "locomotion/hoverlocomotionclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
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

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

CoordStruct const Zero{0, 0, 0};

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

class Walker : public FakeUnit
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
			LastSource = source;
			LastAlt = alt;
			int const answer = Script.front();
			Script.erase(Script.begin());
			return answer;
		}
		CellStruct const at = destination->MapCoords;
		if (at.X <= 0 || at.Y <= 0 || at.X >= World::Side - 1 || at.Y >= World::Side - 1) {
			return 7;
		}
		if (Temp && at.X == 4 && at.Y == 8 && source == nullptr && static_cast<int>(facing) == 2) {
			++TempAsked;
			TempLevel = level;
			TempAlt = alt;
			return 6;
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
	void Put(int x, int y, int z = 0)
	{
		Location = Centre(x, y, z);
		CurrentMapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
	}
	bool IsParalyzed() const override { return Paralyzed; }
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
	mutable std::vector<int> Script;
	mutable int Asked = 0;
	mutable CellClass * LastAsked = nullptr;
	mutable int LastFacing = -1;
	mutable int LastLevel = -2;
	mutable CellClass * LastSource = reinterpret_cast<CellClass *>(1);
	mutable bool LastAlt = false;
	bool Paralyzed = false;
	std::vector<int> Positions;
	int Claims = 0;
	CoordStruct LastClaim{};
	int Orders = 0;
	Mission LastOrder = Mission::None;
	AbstractClass * LastOrderTarget = nullptr;
	AbstractClass * LastOrderDestination = reinterpret_cast<AbstractClass *>(1);
	bool Temp = false;
	mutable int TempAsked = 0;
	mutable int TempLevel = -2;
	mutable bool TempAlt = false;
	std::vector<bool> ZoneAnswers;
	std::vector<CoordStruct> ZoneAsked;
};

// What stands in the first step's cell: its scatter orders recorded.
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

class Craft : public FakeHover
{
public:
	void OPENYR_SYSTEM_CALL Stop_Moving() override { ++Stops; }
	bool OPENYR_SYSTEM_CALL Is_Moving() override { return MovingScripted ? Moving : HoverLocomotionClass::Is_Moving(); }
	int Stops = 0;
	bool MovingScripted = false;
	bool Moving = false;
};

HouseClass * house = nullptr;
UnitTypeClass * type = nullptr;

struct Rig
{
	explicit Rig(int x, int y, int z = 0)
	{
		Unit.Type = type;
		Unit.Owner = house;
		Unit.ThreatAvoidanceCoefficient = 0.0;
		Unit.IsInPlayfield = false;
		Unit.IsAlive = true;
		Unit.Put(x, y, z);
		Loco.Owner = &Unit;
		Loco.LinkedTo = &Unit;
	}
	~Rig()
	{
		Unit.Type = nullptr;
		Loco.Owner = nullptr;
		Loco.LinkedTo = nullptr;
	}
	TechnoArrayGuard Guard;
	Walker Unit;
	Craft Loco;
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
		}
	}
}

// --- Nothing to do --------------------------------------------------------

void TestNothing()
{
	Tidy();
	int const level = InitialValues::g_a8f1c0;
	{
		// In the destination's cell, its height less than two levels from
		// where the object is headed (its own place: no locomotor on the
		// object): stopped, no destination.
		Rig rig(8, 8);
		rig.Loco.MovingDestination = Centre(8, 8, 2 * level - 1);
		rig.Loco.Path_Step(false);
		Check("there: stopped, no destination", rig.Loco.Stops == 1 && rig.Unit.DestinationsSet == 1
			&& rig.Unit.LastDestinationSet == nullptr && rig.Unit.ZoneAsked.empty());
		// Exactly two levels: the first test (strict) lets it through, the
		// second (not strict) ends the step: nothing.
		rig.Loco.MovingDestination = Centre(8, 8, 2 * level);
		rig.Loco.Path_Step(false);
		Check("there, two levels: nothing", rig.Loco.Stops == 1 && rig.Unit.DestinationsSet == 1 && rig.Unit.ZoneAsked.empty());
		// More: a path is asked for.
		rig.Unit.ZoneAnswers = {false, false};
		rig.Loco.MovingDestination = Centre(8, 8, 2 * level + 1);
		rig.Loco.Path_Step(false);
		Check("there, higher: a path asked for", rig.Unit.ZoneAsked.size() == 2);
	}
	{
		// A path already, no destination, or the path delay running:
		// nothing.
		Rig rig(5, 5);
		rig.Loco.MovingDestination = Centre(8, 8);
		rig.Unit.PathDirections[0] = 2;
		rig.Loco.Path_Step(false);
		rig.Unit.PathDirections[0] = -1;
		rig.Loco.MovingDestination = Zero;
		rig.Loco.Path_Step(false);
		rig.Loco.MovingDestination = Centre(8, 8);
		rig.Unit.PathDelayTimer.Start(1);
		rig.Loco.Path_Step(false);
		Check("a path, nowhere, waiting: nothing", rig.Unit.ZoneAsked.empty() && rig.Loco.Stops == 0
			&& rig.Unit.DestinationsSet == 0 && rig.Unit.PathDelayTimer.TimeLeft == 1);
	}
}

// --- No path ----------------------------------------------------------------

void TestNoPath()
{
	Tidy();
	RulesClass & rules = *RulesClass::Instance;
	rules.PathDelay = 0.5; // 450 frames
	{
		// Out of reach (slot 179 says no to the path request and to the
		// step): the delay started, no destination, not stopped.
		Rig rig(5, 5);
		rig.Loco.MovingDestination = Centre(8, 8, 30);
		rig.Unit.ZoneAnswers = {false, false};
		rig.Loco.Path_Step(false);
		Check("out of reach: both asked (the cell's centre at 0, then the destination)", rig.Unit.ZoneAsked.size() == 2
			&& Same(rig.Unit.ZoneAsked[0], Centre(8, 8)) && Same(rig.Unit.ZoneAsked[1], Centre(8, 8, 30)));
		Check("out of reach: the delay, no destination", rig.Unit.PathDelayTimer.StartTime == Unsorted::CurrentFrame
			&& rig.Unit.PathDelayTimer.TimeLeft == 450 && rig.Unit.DestinationsSet == 1 && rig.Unit.LastDestinationSet == nullptr
			&& rig.Loco.Stops == 0);
	}
	// The rest: no path (the request is told no), the step told yes. From
	// (5, 5) to (8, 8) is 1,086 leptons.
	auto noPath = [](Rig & rig) {
		rig.Unit.ZoneAnswers = {false, true};
		rig.Unit.ZoneAsked.clear();
		rig.Unit.PathDelayTimer = CDTimerClass{};
		rig.Loco.Path_Step(false);
	};
	{
		// Close enough on a move order: no destination; then, moving,
		// the cell it headed to let go and stopped.
		rules.CloseEnough = 1100;
		Rig rig(5, 5);
		rig.Loco.MovingDestination = Centre(8, 8);
		rig.Loco.HeadToCoord = Centre(6, 6);
		rig.Unit.CurrentMission = Mission::Move;
		rig.Unit.PathWaitTimes = 4;
		noPath(rig);
		Check("close, moving: no destination, waits untouched", rig.Unit.DestinationsSet == 1 && rig.Unit.PathWaitTimes == 4);
		Check("close, moving: the head-to cell let go, stopped", rig.Unit.Unmarks == 1 && Same(rig.Unit.LastUnmarked, Centre(6, 6))
			&& Same(rig.Loco.HeadToCoord, Zero) && rig.Loco.Stops == 1);
		// Area_Guard counts too; dead after the order: nothing more.
		rig.Unit.CurrentMission = Mission::Area_Guard;
		rig.Loco.HeadToCoord = Centre(6, 6);
		rig.Unit.IsAlive = false;
		noPath(rig);
		Check("close, area guard, dead: no destination, nothing more", rig.Unit.DestinationsSet == 2 && rig.Loco.Stops == 1
			&& Same(rig.Loco.HeadToCoord, Centre(6, 6)));
		rig.Unit.IsAlive = true;
		// Guarding: not done; one wait less.
		rig.Unit.CurrentMission = Mission::Guard;
		noPath(rig);
		Check("close, guarding: waits one less", rig.Unit.DestinationsSet == 2 && rig.Unit.PathWaitTimes == 3
			&& rig.Loco.Stops == 2 && Same(rig.Loco.HeadToCoord, Zero) && rig.Unit.Unmarks == 2);
		// Entering: the distance not asked; one wait less.
		rig.Unit.CurrentMission = Mission::Enter;
		noPath(rig);
		Check("entering: waits one less", rig.Unit.DestinationsSet == 2 && rig.Unit.PathWaitTimes == 2);
		// Not close enough (CloseEnough 1,000), moving: one wait less.
		rules.CloseEnough = 1000;
		rig.Unit.CurrentMission = Mission::Move;
		noPath(rig);
		Check("far, moving: waits one less", rig.Unit.DestinationsSet == 2 && rig.Unit.PathWaitTimes == 1);
		// Out of waits: no destination, no longer flagged at +0x68A.
		rig.Unit.PathWaitTimes = 0;
		rig.Unit.ShouldScanForTarget = true;
		noPath(rig);
		Check("out of waits: no destination, unflagged", rig.Unit.DestinationsSet == 3 && rig.Unit.PathWaitTimes == 0
			&& !rig.Unit.ShouldScanForTarget && rig.Loco.Stops == 5);
		// ... dead after it: still flagged, not stopped.
		rig.Unit.ShouldScanForTarget = true;
		rig.Unit.IsAlive = false;
		noPath(rig);
		Check("out of waits, dead: flag kept, not stopped", rig.Unit.DestinationsSet == 4 && rig.Unit.ShouldScanForTarget
			&& rig.Loco.Stops == 5);
		rig.Unit.IsAlive = true;
		rig.Unit.ShouldScanForTarget = false;
	}
	{
		// Not moving any more (slot 4 scripted): a target out of reach
		// (slot 234 says no) is dropped and the object scan-limited.
		rules.CloseEnough = 1000;
		Rig rig(5, 5);
		rig.Loco.MovingDestination = Centre(8, 8);
		rig.Loco.MovingScripted = true;
		rig.Loco.Moving = false;
		rig.Unit.Target = &world.At(9, 9);
		rig.Unit.CloseEnough = false;
		noPath(rig);
		Check("stopped, target out of reach: dropped, scan-limited", rig.Unit.TargetsSet == 1 && rig.Unit.LastTargetSet == nullptr
			&& rig.Unit.IsScanLimited);
		// In reach: kept.
		rig.Unit.IsScanLimited = false;
		rig.Unit.LastTargetSet = &world.At(1, 1);
		rig.Unit.CloseEnough = true;
		noPath(rig);
		Check("stopped, target in reach: kept", rig.Unit.TargetsSet == 1 && !rig.Unit.IsScanLimited);
		// Still moving: not asked.
		rig.Loco.Moving = true;
		rig.Unit.CloseEnough = false;
		noPath(rig);
		Check("moving: the target not looked at", rig.Unit.TargetsSet == 1 && !rig.Unit.IsScanLimited);
		rig.Unit.Target = nullptr;
	}
	rules.PathDelay = 0.0;
}

// --- A path -----------------------------------------------------------------

void TestPath()
{
	Tidy();
	RulesClass & rules = *RulesClass::Instance;
	rules.PathDelay = 0.5;
	TechnoArrayGuard guard;
	HouseClass other;
	other.ArrayIndex = 5; // not house's index (-1), not among its allies
	CellStruct const step{4, 8};
	Check("path: the first step's cell is usable", MapClass::Instance.IsWithinUsableArea(step, true));
	auto run = [](Rig & rig) {
		rig.Unit.PathDirections[0] = -1;
		rig.Unit.PathDelayTimer = CDTimerClass{};
		rig.Unit.ZoneAsked.clear();
		rig.Loco.Path_Step(false);
	};
	{
		// A path (east five times); the first step's cell free: the delay,
		// ten waits again.
		Rig rig(3, 8);
		rig.Loco.MovingDestination = Centre(8, 8);
		rig.Unit.PathWaitTimes = 4;
		run(rig);
		Check("path: east five times", rig.Unit.PathDirections[0] == 2 && rig.Unit.PathDirections[4] == 2
			&& rig.Unit.PathDirections[5] == -1);
		Check("path: the delay, ten waits", rig.Unit.PathDelayTimer.StartTime == Unsorted::CurrentFrame
			&& rig.Unit.PathDelayTimer.TimeLeft == 450 && rig.Unit.PathWaitTimes == 10 && rig.Loco.Stops == 0
			&& rig.Unit.DestinationsSet == 0);
	}
	{
		// The first step's cell held for now (6) by a friendly vehicle.
		Rig rig(3, 8);
		Blocker blocker;
		blocker.Owner = house;
		blocker.Location = Centre(4, 8);
		world.At(4, 8).FirstObject = &blocker;
		rig.Loco.MovingDestination = Centre(8, 8);
		rig.Unit.Temp = true;
		rig.Unit.PathWaitTimes = 4;
		// 1,280 leptons from the destination: CloseEnough 1,300 is close,
		// so it stops there with no destination (waits untouched).
		rules.CloseEnough = 1300;
		run(rig);
		Check("held, close: the cell asked (its facing, level 0, the bridge's bits)", rig.Unit.TempAsked == 1
			&& rig.Unit.TempLevel == 0 && rig.Unit.TempAlt);
		Check("held, close: stopped, no destination", rig.Loco.Stops == 1 && rig.Unit.DestinationsSet == 1
			&& rig.Unit.PathWaitTimes == 4 && blocker.Scatters == 0);
		// CloseEnough 1,200: the vehicle is told to scatter (forced).
		rules.CloseEnough = 1200;
		run(rig);
		Check("held, far: scattered", blocker.Scatters == 1 && Same(blocker.LastScatter, Zero) && blocker.LastIgnoreMission
			&& blocker.LastIgnoreDestination && rig.Unit.PathWaitTimes == 10 && rig.Loco.Stops == 1);
		// Close but in radio contact: scattered.
		rules.CloseEnough = 1300;
		rig.Unit.PathWaitTimes = 4;
		if (rig.Unit.RadioLinks.Capacity == 0) {
			rig.Unit.SetLinkCount(1);
		}
		rig.Unit.RadioLinks.Items[0] = &blocker;
		run(rig);
		rig.Unit.RadioLinks.Items[0] = nullptr;
		Check("close in radio contact: scattered", blocker.Scatters == 2 && rig.Unit.PathWaitTimes == 10 && rig.Loco.Stops == 1);
		// Not allied: nothing.
		blocker.Owner = &other;
		run(rig);
		Check("held by a stranger: nothing", blocker.Scatters == 2 && rig.Unit.PathWaitTimes == 10 && rig.Loco.Stops == 1);
		blocker.Owner = house;
		// Close but in a tunnel cell: scattered.
		world.At(3, 8).Land = LandType::Tunnel;
		run(rig);
		world.At(3, 8).Land = LandType::Clear;
		Check("close in a tunnel: scattered", blocker.Scatters == 3 && rig.Loco.Stops == 1);
		// Close, but the destination two levels up: scattered.
		rig.Loco.MovingDestination = Centre(8, 8, 2 * InitialValues::g_a8f1c0);
		run(rig);
		Check("close, two levels off: scattered", blocker.Scatters == 4 && rig.Loco.Stops == 1);
		rig.Loco.MovingDestination = Centre(8, 8);
		// No techno there: nothing.
		world.At(4, 8).FirstObject = nullptr;
		run(rig);
		Check("held by nothing: nothing", blocker.Scatters == 4 && rig.Loco.Stops == 1 && rig.Unit.PathWaitTimes == 10);
		blocker.Owner = nullptr;
	}
	rules.PathDelay = 0.0;
	rules.CloseEnough = 0;
}

// --- The next cell --------------------------------------------------------

// The craft's stop: no speed, the object's percentage 0 (FootClass::
// SetSpeedPercentage takes 0.0 as 0).
bool Halted(Rig const & rig)
{
	return rig.Loco.MaxSpeed == 0.0 && rig.Loco.CurrentSpeed == 0.0 && rig.Unit.SpeedPercentage == 0.0;
}

// [General] BlockagePathDelay (RulesClass +0x1768, declared in wave 14a):
// the rules' value the function reads.
int SetBlockageDelay(RulesClass & rules, int value)
{
	rules.BlockagePathDelay = value;
	return value;
}

void TestNext()
{
	Tidy();
	RulesClass & rules = *RulesClass::Instance;
	rules.PathDelay = 0.5; // 450 frames
	int const level = InitialValues::g_a8f1c0;
	CoordStruct const east = Centre(6, 8);
	// The crate pick-up (real): a crate on the first cell of the path,
	// (6, 8), shows whether it was asked for.
	W14m::CrateProbe probe;
	auto noCrateAsked = [&] { return probe.HasCrate(world.At(6, 8)); };
	// A craft at (5, 8) heading for (9, 8) along a path east.
	auto ready = [&](Rig & rig) {
		rig.Unit.InLimbo = false;
		rig.Loco.MovingDestination = Centre(9, 8);
		rig.Unit.SpeedPercentage = 1.0;
		rig.Loco.MaxSpeed = 1.0;
		rig.Loco.CurrentSpeed = 1.0;
		for (int i = 0; i < 24; ++i) {
			rig.Unit.PathDirections[i] = i < 4 ? 2 : -1;
		}
	};
	{
		// Paralyzed: 7, only the old head-to cell let go.
		Rig rig(5, 8);
		ready(rig);
		probe.Put(world.At(6, 8), true);
		rig.Loco.HeadToCoord = Centre(4, 8);
		rig.Unit.Paralyzed = true;
		CheckIs("paralyzed: 7", rig.Loco.Head_To_Next_Cell(true), 7);
		Check("paralyzed: the old cell let go, nothing asked", rig.Unit.Unmarks == 1 && Same(rig.Unit.LastUnmarked, Centre(4, 8))
			&& Same(rig.Loco.HeadToCoord, Zero) && noCrateAsked() && rig.Loco.MaxSpeed == 1.0);
		rig.Unit.Paralyzed = false;
		// No destination (nor head-to cell): not moving, 0.
		rig.Loco.MovingDestination = Zero;
		CheckIs("not moving: 0", rig.Loco.Head_To_Next_Cell(true), 0);
		Check("not moving: nothing", rig.Unit.Unmarks == 1 && noCrateAsked() && rig.Unit.ZoneAsked.empty());
		// No path: the path step (here out of reach: asked twice, no
		// destination), 0.
		ready(rig);
		rig.Unit.PathDirections[0] = -1;
		rig.Unit.ZoneAnswers = {false, false};
		CheckIs("no path: 0", rig.Loco.Head_To_Next_Cell(true), 0);
		Check("no path: the path step", rig.Unit.ZoneAsked.size() == 2 && rig.Unit.DestinationsSet == 1 && noCrateAsked()
			&& rig.Unit.PathDelayTimer.TimeLeft == 450);
	}
	{
		// A free cell (0): the position told (2), the cell claimed on the
		// playfield, the path up a step, the cell the current one.
		Rig rig(5, 8);
		ready(rig);
		rig.Unit.IsInPlayfield = true;
		rig.Unit.Script = {0};
		probe.Put(world.At(6, 8), true);
		CheckIs("free: 0", rig.Loco.Head_To_Next_Cell(true), 0);
		Check("free: headed east, its crate picked up", Same(rig.Loco.HeadToCoord, east) && !probe.HasCrate(world.At(6, 8))
			&& probe.Refused.empty());
		Check("free: asked (the cell, east, level 0, no source, the bridge's bits)", rig.Unit.Asked == 1
			&& rig.Unit.LastAsked == &world.At(6, 8) && rig.Unit.LastFacing == 2 && rig.Unit.LastLevel == 0
			&& rig.Unit.LastSource == nullptr && rig.Unit.LastAlt);
		Check("free: told, claimed, the path up a step", rig.Unit.Positions.size() == 1 && rig.Unit.Positions[0] == 2
			&& rig.Unit.Claims == 1 && Same(rig.Unit.LastClaim, east) && rig.Unit.PathDirections[0] == 2
			&& rig.Unit.PathDirections[2] == 2 && rig.Unit.PathDirections[3] == -1 && rig.Unit.PathDirections[23] == -1);
		Check("free: the current cell, no bridge change, still going", rig.Unit.CurrentMapCoords.X == 6
			&& rig.Unit.CurrentMapCoords.Y == 8 && !rig.Unit.unknown_bool_68B && rig.Loco.MaxSpeed == 1.0);
		// Off the playfield: not claimed. The next call lets the old cell go.
		rig.Unit.IsInPlayfield = false;
		rig.Unit.Script = {0};
		rig.Unit.Put(6, 8);
		CheckIs("free off the playfield: 0", rig.Loco.Head_To_Next_Cell(true), 0);
		Check("free off the playfield: the old cell let go, not claimed", rig.Unit.Unmarks == 1 && Same(rig.Unit.LastUnmarked, east)
			&& rig.Unit.Claims == 1 && Same(rig.Loco.HeadToCoord, Centre(7, 8)));
		// Falling: 7 before the question, the next cell kept.
		rig.Unit.Put(5, 8);
		rig.Loco.HeadToCoord = Zero;
		ready(rig);
		rig.Unit.Script = {0};
		rig.Unit.Positions.clear();
		rig.Unit.IsFallingDown = true;
		CheckIs("falling: 7 before asking", rig.Loco.Head_To_Next_Cell(true), 7);
		Check("falling: nothing asked", rig.Unit.Asked == 2 && rig.Unit.Positions.empty() && Same(rig.Loco.HeadToCoord, east));
		rig.Unit.IsFallingDown = false;
	}
	{
		// The crate refused: no path, no destination, stopped, 7.
		Rig rig(5, 8);
		ready(rig);
		probe.Put(world.At(6, 8), false);
		rig.Unit.Script = {0};
		CheckIs("crate refused: 7", rig.Loco.Head_To_Next_Cell(true), 7);
		Check("crate refused: the crate of the cell ahead, for the craft's house", probe.Refused.size() == 1
			&& probe.Refused[0].X == 6 && probe.Refused[0].Y == 8 && probe.Houses.size() == 1
			&& probe.Houses[0] == rig.Unit.Owner);
		Check("crate refused: no path, no destination, stopped", rig.Unit.PathDirections[0] == -1 && rig.Unit.PathDirections[1] == 2
			&& Same(rig.Loco.HeadToCoord, Zero) && rig.Unit.DestinationsSet == 1 && rig.Unit.LastDestinationSet == nullptr
			&& Halted(rig) && rig.Unit.Asked == 0);
		// Refused and dead: 7, the head-to cell kept, nothing else.
		ready(rig);
		rig.Unit.IsAlive = false;
		probe.Put(world.At(6, 8), false);
		CheckIs("crate refused, dead: 7", rig.Loco.Head_To_Next_Cell(true), 7);
		Check("crate refused, dead: the cell kept", Same(rig.Loco.HeadToCoord, east) && rig.Unit.PathDirections[0] == 2
			&& rig.Unit.DestinationsSet == 1 && rig.Loco.MaxSpeed == 1.0 && probe.Refused.size() == 2);
		rig.Unit.IsAlive = true;
		// In limbo the refusal does not count, the limbo does: 7, the cell
		// kept (the old one let go first).
		rig.Unit.InLimbo = true;
		probe.Put(world.At(6, 8), false);
		CheckIs("in limbo: 7", rig.Loco.Head_To_Next_Cell(true), 7);
		Check("in limbo: the cell kept, nothing asked", Same(rig.Loco.HeadToCoord, east) && rig.Unit.Unmarks == 1
			&& rig.Unit.DestinationsSet == 1 && rig.Unit.Asked == 0 && probe.Refused.size() == 3);
		rig.Unit.InLimbo = false;
		W14m::CrateProbe::Clear(world.At(6, 8));
		W14m::CrateProbe::Release(); // the walls below take indices 0 and 1
		rig.Unit.Script.clear();
	}
	{
		// A bridge: three levels above the next cell's ground (or more) the
		// deck's height; the bridge ahead differs from where the object is
		// (not on one): noted.
		Rig rig(5, 8, 3 * level);
		ready(rig);
		world.At(6, 8).Flags |= 0x100u;
		rig.Unit.Script = {0};
		rig.Loco.Head_To_Next_Cell(true);
		CheckIs("bridge: the deck", rig.Loco.HeadToCoord.Z, InitialValues::g_a8f1b4);
		Check("bridge: a change noted", rig.Unit.unknown_bool_68B);
		rig.Unit.unknown_bool_68B = false;
		// On the bridge already: no change.
		rig.Unit.OnBridge = true;
		rig.Unit.Put(5, 8, 3 * level - 1);
		ready(rig);
		rig.Unit.Script = {0};
		rig.Loco.Head_To_Next_Cell(true);
		Check("bridge, a level lower: the ground; on a bridge: no change", rig.Loco.HeadToCoord.Z == 0 && !rig.Unit.unknown_bool_68B);
		rig.Unit.OnBridge = false;
		world.At(6, 8).Flags = 0;
	}
	{
		// Cloaked or no way (1, 7): what stands there revealed; stopped,
		// heading nowhere; the answer.
		Rig rig(5, 8);
		ready(rig);
		rig.Unit.Script = {1};
		CheckIs("no way: 1", rig.Loco.Head_To_Next_Cell(false), 1);
		Check("no way: stopped, nowhere, the path kept", Halted(rig) && Same(rig.Loco.HeadToCoord, Zero)
			&& rig.Unit.PathDirections[0] == 2 && rig.Unit.Unmarks == 0);
		// Retrying: stopped, the cell let go, the path asked again at once
		// (east four times from (5, 8)), its delay started; the second try
		// finds the cell free: on its way (0), not stopped again.
		ready(rig);
		rig.Unit.Script = {7, 0, 0};
		CheckIs("no way, retry: 0", rig.Loco.Head_To_Next_Cell(true), 0);
		Check("no way, retry: asked three more times (the path step's look included)", rig.Unit.Asked == 4
			&& rig.Unit.Script.empty());
		Check("no way, retry: the cell let go", rig.Unit.Unmarks == 1 && Same(rig.Unit.LastUnmarked, east));
		Check("no way, retry: a new path, its delay", rig.Unit.ZoneAsked.size() == 1
			&& rig.Unit.PathDelayTimer.StartTime == Unsorted::CurrentFrame && rig.Unit.PathDelayTimer.TimeLeft == 450
			&& rig.Unit.PathWaitTimes == 10);
		Check("no way, retry: on its way (east, the path up a step)", Same(rig.Loco.HeadToCoord, east)
			&& rig.Unit.PathDirections[0] == 2 && rig.Unit.PathDirections[2] == 2 && rig.Unit.PathDirections[3] == -1
			&& rig.Unit.Positions.size() == 1 && rig.Loco.MaxSpeed == 0.0);
		// Retrying, still no way: 7, heading nowhere.
		ready(rig);
		rig.Unit.PathDelayTimer = CDTimerClass{};
		rig.Unit.Script = {7, 0, 7};
		CheckIs("no way, retry again: 7", rig.Loco.Head_To_Next_Cell(true), 7);
		Check("no way, retry again: nowhere", Same(rig.Loco.HeadToCoord, Zero) && Halted(rig));
	}
	{
		// Blocked by something moving (2): stopped, nowhere; the blockage
		// wait starts; the path delay over: the path dropped and asked for
		// (mode 2 once the blockage wait is over: a delay of 0).
		Rig rig(5, 8);
		ready(rig);
		int const delay = SetBlockageDelay(rules, 0);
		rig.Unit.Script = {2};
		rig.Unit.ZoneAnswers = {false, false};
		CheckIs("blocked: 2", rig.Loco.Head_To_Next_Cell(true), 2);
		Check("blocked: stopped, nowhere, waiting", Halted(rig) && Same(rig.Loco.HeadToCoord, Zero)
			&& rig.Unit.IsWaitingBlockagePath && rig.Unit.BlockagePathTimer.StartTime == Unsorted::CurrentFrame
			&& rig.Unit.BlockagePathTimer.TimeLeft == delay);
		Check("blocked: the path dropped and asked for", rig.Unit.PathDirections[0] == -1 && rig.Unit.ZoneAsked.size() == 2);
		// Waiting already (a long blockage wait), the path delay running:
		// the wait not restarted, the path kept.
		ready(rig);
		int const longer = SetBlockageDelay(rules, 90);
		rig.Unit.BlockagePathTimer.Start(50);
		rig.Unit.PathDelayTimer.Start(100);
		rig.Unit.ZoneAsked.clear();
		rig.Unit.Script = {2};
		CheckIs("blocked, waiting: 2", rig.Loco.Head_To_Next_Cell(true), 2);
		Check("blocked, waiting: the wait kept, the path kept", rig.Unit.BlockagePathTimer.TimeLeft == 50
			&& rig.Unit.PathDirections[0] == 2 && rig.Unit.ZoneAsked.empty());
		// Not waiting: a new wait ([General] BlockagePathDelay).
		rig.Unit.IsWaitingBlockagePath = false;
		rig.Unit.Script = {2};
		rig.Loco.Head_To_Next_Cell(true);
		Check("blocked anew: the wait started", rig.Unit.IsWaitingBlockagePath && rig.Unit.BlockagePathTimer.TimeLeft == longer);
		SetBlockageDelay(rules, 0);
		rig.Unit.IsWaitingBlockagePath = false;
	}
	{
		// A gate (3): stopped, nowhere (the gate asked to open: no building
		// here).
		Rig rig(5, 8);
		ready(rig);
		rig.Unit.Script = {3};
		CheckIs("gate: 3", rig.Loco.Head_To_Next_Cell(true), 3);
		Check("gate: stopped, nowhere", Halted(rig) && Same(rig.Loco.HeadToCoord, Zero) && rig.Unit.PathDirections[0] == 2);
	}
	{
		// Something to destroy (4, 5): an enemy there attacked; a friend
		// not; nothing there but a wall: the wall's cell attacked; the speed
		// kept.
		TechnoArrayGuard guard;
		HouseClass other;
		other.ArrayIndex = 5;
		Rig rig(5, 8);
		Blocker blocker;
		blocker.Owner = &other;
		blocker.Location = east;
		world.At(6, 8).FirstObject = &blocker;
		ready(rig);
		rig.Unit.Script = {4};
		CheckIs("destroyable: 4", rig.Loco.Head_To_Next_Cell(false), 4);
		Check("destroyable, an enemy: attacked", rig.Unit.Orders == 1 && rig.Unit.LastOrder == Mission::Attack
			&& rig.Unit.LastOrderTarget == &blocker && rig.Unit.LastOrderDestination == nullptr);
		Check("destroyable: nowhere, not stopped", Same(rig.Loco.HeadToCoord, Zero) && rig.Loco.MaxSpeed == 1.0);
		blocker.Owner = house;
		rig.Unit.Script = {5};
		CheckIs("destroyable, a friend: 5", rig.Loco.Head_To_Next_Cell(false), 5);
		Check("destroyable, a friend: not attacked", rig.Unit.Orders == 1);
		world.At(6, 8).FirstObject = nullptr;
		blocker.Owner = nullptr;
		OverlayTypeClass fence;
		OverlayTypeClass wall;
		wall.Wall = true;
		fence.ArrayIndex = 0;
		wall.ArrayIndex = 1;
		OverlayTypeClass::Array.AddItem(&fence);
		OverlayTypeClass::Array.AddItem(&wall);
		world.At(6, 8).OverlayTypeIndex = 0;
		rig.Unit.Script = {4};
		rig.Loco.Head_To_Next_Cell(false);
		Check("destroyable, no wall: nothing", rig.Unit.Orders == 1);
		world.At(6, 8).OverlayTypeIndex = 1;
		rig.Unit.Script = {4};
		rig.Loco.Head_To_Next_Cell(false);
		Check("destroyable, a wall: its cell attacked", rig.Unit.Orders == 2 && rig.Unit.LastOrder == Mission::Attack
			&& rig.Unit.LastOrderTarget == &world.At(6, 8));
		world.At(6, 8).OverlayTypeIndex = -1;
		OverlayTypeClass::Array.Clear();
		// Retrying: stopped, the path asked again, the second answer.
		rig.Unit.Script = {4, 0, 3};
		CheckIs("destroyable, retry: the second answer", rig.Loco.Head_To_Next_Cell(true), 3);
		Check("destroyable, retry: a new path, nothing attacked", rig.Unit.ZoneAsked.size() == 1 && rig.Unit.Orders == 2
			&& rig.Unit.PathDelayTimer.TimeLeft == 450 && Halted(rig));
	}
	{
		// Held for now (6). From (5, 8) to (9, 8) is 1,024 leptons: with
		// [General] CloseEnough 1,100 it stops there for good (7).
		Rig rig(5, 8);
		Blocker blocker;
		blocker.Owner = house;
		blocker.Location = east;
		Blocker above;
		above.Owner = house;
		above.Location = east;
		world.At(6, 8).FirstObject = &blocker;
		world.At(6, 8).AltObject = &above;
		ready(rig);
		rules.CloseEnough = 1100;
		rig.Unit.Script = {6};
		CheckIs("held, close: 7", rig.Loco.Head_To_Next_Cell(false), 7);
		Check("held, close: stopped for good", rig.Loco.Stops == 1 && rig.Unit.DestinationsSet == 1
			&& rig.Unit.LastDestinationSet == nullptr && blocker.Scatters == 0 && Same(rig.Loco.HeadToCoord, east)
			&& rig.Loco.MaxSpeed == 1.0);
		// CloseEnough 1,000: scattered, stopped, nowhere, 6.
		rules.CloseEnough = 1000;
		rig.Unit.Script = {6};
		CheckIs("held, far: 6", rig.Loco.Head_To_Next_Cell(false), 6);
		Check("held, far: scattered (forced), stopped, nowhere", blocker.Scatters == 1 && Same(blocker.LastScatter, Zero)
			&& blocker.LastIgnoreMission && blocker.LastIgnoreDestination && above.Scatters == 0 && Halted(rig)
			&& Same(rig.Loco.HeadToCoord, Zero) && rig.Loco.Stops == 1);
		// Close, but standing in a tunnel: scattered.
		rules.CloseEnough = 1100;
		ready(rig);
		world.At(5, 8).Land = LandType::Tunnel;
		rig.Unit.Script = {6};
		CheckIs("held, in a tunnel: 6", rig.Loco.Head_To_Next_Cell(false), 6);
		world.At(5, 8).Land = LandType::Clear;
		Check("held, in a tunnel: scattered", blocker.Scatters == 2 && rig.Loco.Stops == 1);
		// Close, the destination two levels up: scattered.
		ready(rig);
		rig.Loco.MovingDestination = Centre(9, 8, 2 * level);
		rig.Unit.Script = {6};
		rig.Loco.Head_To_Next_Cell(false);
		Check("held, two levels off: scattered", blocker.Scatters == 3 && rig.Loco.Stops == 1);
		// A bridge head more than two levels below the object: the bridge's
		// content scattered.
		rules.CloseEnough = 1000;
		world.At(6, 8).Flags |= 0x100u;
		rig.Unit.Put(5, 8, 3 * level);
		ready(rig);
		rig.Unit.Script = {6};
		rig.Loco.Head_To_Next_Cell(false);
		Check("held under a bridge, three levels: the bridge's content", above.Scatters == 1 && blocker.Scatters == 3);
		// Exactly two levels: the ground's.
		rig.Unit.Put(5, 8, 2 * level);
		ready(rig);
		rig.Unit.Script = {6};
		rig.Loco.Head_To_Next_Cell(false);
		Check("held under a bridge, two levels: the ground's", above.Scatters == 1 && blocker.Scatters == 4);
		world.At(6, 8).Flags = 0;
		rig.Unit.Put(5, 8);
		// Retrying: the path asked again, the second answer.
		ready(rig);
		rig.Unit.ZoneAsked.clear();
		rig.Unit.PathDelayTimer = CDTimerClass{};
		rig.Unit.Script = {6, 0, 0};
		CheckIs("held, retry: the second answer", rig.Loco.Head_To_Next_Cell(true), 0);
		Check("held, retry: nothing scattered, a new path", blocker.Scatters == 4 && rig.Unit.ZoneAsked.size() == 1
			&& Same(rig.Loco.HeadToCoord, east));
		world.At(6, 8).FirstObject = nullptr;
		world.At(6, 8).AltObject = nullptr;
		blocker.Owner = nullptr;
		above.Owner = nullptr;
	}
	{
		// The tunnel (step 8): through it to the exit.
		Rig rig(5, 8);
		ready(rig);
		rig.Unit.PathDirections[0] = 8;
		rig.Unit.PathDirections[1] = 6;
		// No tunnel here: no path, no destination (twice), stopped, 7.
		CheckIs("no tunnel: 7", rig.Loco.Head_To_Next_Cell(true), 7);
		Check("no tunnel: no path, no destination twice, stopped", rig.Unit.PathDirections[0] == -1 && rig.Unit.PathDirections[1] == 6
			&& rig.Unit.DestinationsSet == 2 && rig.Unit.LastDestinationSet == nullptr && Halted(rig)
			&& Same(rig.Loco.HeadToCoord, Zero));
		// A tube from (5, 8) to (9, 8), four steps east, the exit four
		// levels up.
		CellStruct const mouth{5, 8};
		TubeClass * const tube = new TubeClass(&mouth, 2);
		int const index = world.At(5, 8).TubeIndex;
		tube->ExitCell = CellStruct{9, 8};
		for (int i = 0; i < 4; ++i) {
			tube->Faces[i] = 2;
		}
		tube->FaceCount = 4;
		world.At(9, 8).Level = 4;
		int const exitZ = MapClass::Instance.GetZPos(Centre(9, 8));
		ready(rig);
		rig.Unit.PathDirections[0] = 8;
		rig.Unit.PathDirections[1] = 6;
		rig.Unit.Put(5, 8, 40);
		int const hereZ = MapClass::Instance.GetZPos(rig.Unit.Location);
		int const marks = rig.Unit.Marks;
		CheckIs("tunnel: 7", rig.Loco.Head_To_Next_Cell(true), 7);
		Check("tunnel: lifted, its cell let go", rig.Unit.Marks == marks + 1 && rig.Unit.LastMark == MarkType::Up
			&& Same(rig.Unit.LastUnmarked, Centre(5, 8, 40)));
		Check("tunnel: headed for the exit's centre (no height), the path up a step", Same(rig.Loco.HeadToCoord, Centre(9, 8))
			&& rig.Unit.PathDirections[0] == 6 && rig.Unit.PathDirections[23] == -1 && rig.Unit.CurrentMapCoords.X == 9
			&& rig.Unit.CurrentMapCoords.Y == 8);
		Check("tunnel: in the tube", rig.Unit.TubeIndex == index && rig.Unit.TubeFaceIndex == 0);
		Check("tunnel: the first step's place", rig.Unit.CurrentTunnelCoords.X == Centre(6, 8).X
			&& rig.Unit.CurrentTunnelCoords.Y == Centre(6, 8).Y);
		CheckIs("tunnel: the height a quarter of the climb above the object", rig.Unit.CurrentTunnelCoords.Z,
			(exitZ - hereZ) / 4 + 40);
		CheckIs("tunnel: the exit four levels up", exitZ, 4 * level);
		// A tube of no steps: an integer divide fault in the executable; FIX
		// LocomotorTunnelNoSteps climbs nothing.
		if constexpr (Fixes::Enabled) {
			tube->FaceCount = 0;
			ready(rig);
			rig.Unit.PathDirections[0] = 8;
			rig.Loco.Head_To_Next_Cell(true);
			CheckIs("tunnel of no steps: the object's height (fix)", rig.Unit.CurrentTunnelCoords.Z, 40);
		}
		world.At(9, 8).Level = 0;
		delete tube;
		world.At(5, 8).TubeIndex = -1;
	}
	rules.PathDelay = 0.0;
	rules.CloseEnough = 0;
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
	TestNothing();
	TestNoPath();
	TestPath();
	TestNext();
	RulesClass::Instance->CloseEnough = savedClose;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
