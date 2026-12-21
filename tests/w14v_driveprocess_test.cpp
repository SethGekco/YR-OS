// VERIFIES 0x4B0500
// VERIFIES 0x4B0F20
// VERIFIES 0x4B2630
// VERIFIES 0x4B4890
// VERIFIES 0x69FC10
// VERIFIES 0x6A05F0
// VERIFIES 0x6A1C80
// VERIFIES 0x6A3EC0
// The frame of the Drive and Ship locomotors (Process, slot 16), the track
// step (Drive_Along_Track (?)), the start of the next track
// (Start_Next_Track (?)) and Give_Up_Move (?) (wave 14a, vehicle range),
// one template body per pair in DriveTrack, so every check runs over both
// classes; the few places the two differ are checked per class. On the
// wave 10a world (16 x 16 cells of flat clear ground, the rim closed).
//
// Expected values by hand from the disassembly and the track tables
// (src/locomotion/drivetrack.cpp, read from the executable): the straight
// east track is TurnTrack[18] (raw track 1, facing 64, flag 3: the points
// (0, 245), (0, 234), ... (0, 3), (0, 0) turned to (-245, 0), (-234, 0) ...
// from the coordinate headed to, 11 leptons a point, the facing 0 turned to
// 64); TurnTrack[1] is the two-cell track north then north-east (raw 3,
// facing 32, flag 8; raw 3 jumps at point 37); TurnTrack[10] has raw 6,
// whose entry is point 16. Where an expected value is a converted callee's
// answer (the x87 chops, FPU::; Track_Point_Coord, verified in w12m) the
// test asks that callee the same question. The vehicle answers its cell
// question (slot 107) from a script for the locomotor's own questions
// (facing given, no source cell), else 7 on the rim and 0 inside; its speed
// (slot 334), full speed (slot 227) and zone answer (slot 179) are
// scripted, and its position updates (slot 99), claims (slot 60), crush
// tries (slot 333) and mission overrides (slot 125) are recorded. The crate
// pick-up (CellClass::CollectCrate, 0x481A00) is real since wave 14b:
// crates of a W14m::CrateProbe (one per check, so its overlay type leaves
// the array again) show which cells were asked. The real path search (FootClass::UpdatePathfinding, verified in
// w11l_findpath and used the same way in w13m_walkstep) finds the way from
// (5, 8) to (9, 8): east four times.
#include "w12n_common.h"
#include "w14m_crateprobe.h"
#include "w24l_standinlocomotor.h"

#include "astar/astarclass.h"
#include "game/initialvalues.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "locomotion/drivelocomotionclass.h"
#include "locomotion/drivetrack.h"
#include "locomotion/shiplocomotionclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/cellcoords.h"
#include "runtime/pending.h"

#include <cstring>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;
HouseClass * house = nullptr;
UnitTypeClass * type = nullptr;
AnimTypeClass * wake = nullptr;
char const * Kind = "";

void CheckK(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s: %s\n", Kind, what);
		++failures;
	}
}

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

bool SameCell(CellStruct const & a, int x, int y)
{
	return a.X == x && a.Y == y;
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

class Truck : public FakeUnit
{
public:
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override
	{
		// The path search's questions (no facing, or from a cell) are not
		// scripted.
		if (static_cast<int>(facing) != -1 && source == nullptr) {
			++Asked;
			LastAsked = destination;
			LastFacing = static_cast<int>(facing);
			LastLevel = level;
			LastAlt = alt;
			if (!Script.empty()) {
				int const answer = Script.front();
				Script.erase(Script.begin());
				return answer;
			}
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
		return SameZoneAnswer;
	}
	int GetCurrentSpeed() const override { return Speed; }
	int GetDefaultSpeed() const override { return DefaultSpeed; }
	void UpdatePosition(int how) override { Positions.push_back(how); }
	void MarkAllOccupationBits(CoordStruct const & coords) override { Claims.push_back(coords); }
	bool TryCrushCell(CellStruct const & cell, bool warn) override
	{
		Crushes.push_back(cell);
		LastCrushWarn = warn;
		return false;
	}
	void Override_Mission(Mission mission, AbstractClass * target, AbstractClass * destination) override
	{
		++Orders;
		LastOrder = mission;
		LastOrderTarget = target;
		LastOrderDestination = destination;
	}
	bool Claimed(CoordStruct const & at) const
	{
		for (CoordStruct const & claim : Claims) {
			if (Same(claim, at)) {
				return true;
			}
		}
		return false;
	}
	mutable std::vector<int> Script;
	mutable int Asked = 0;
	mutable CellClass * LastAsked = nullptr;
	mutable int LastFacing = -1;
	mutable int LastLevel = -2;
	mutable bool LastAlt = false;
	bool SameZoneAnswer = true;
	std::vector<CoordStruct> ZoneAsked;
	int Speed = 0;
	int DefaultSpeed = 10;
	std::vector<int> Positions;
	std::vector<CoordStruct> Claims;
	std::vector<CellStruct> Crushes;
	bool LastCrushWarn = false;
	int Orders = 0;
	Mission LastOrder = Mission::None;
	AbstractClass * LastOrderTarget = nullptr;
	AbstractClass * LastOrderDestination = reinterpret_cast<AbstractClass *>(1);
};

// Every cell back to bare clear ground, nothing in it.
void Tidy()
{
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			CellClass & cell = world->At(x, y);
			cell.Flags = 0;
			cell.FirstObject = nullptr;
			cell.AltObject = nullptr;
			cell.OccupationFlags = 0;
			cell.AltOccupationFlags = 0;
			cell.OverlayTypeIndex = -1;
			cell.Land = LandType::Clear;
			cell.SlopeIndex = 0;
			cell.Level = 0;
		}
	}
}

// A vehicle at `at` (the centre of (5, 8) unless said), facing east, not
// frozen, its path delay running (no path is asked for), no path, linked
// to its locomotor.
// The frame is set before the vehicle is made: its constructor stamps its
// timers with the current frame, and a frame earlier than that stamp would
// leave time on them (a paralysis timer stamped at 120 read at 101 has 19
// frames left).
struct Frame101
{
	Frame101() { Unsorted::CurrentFrame = 101; }
};

template<class Base>
struct Rig
{
	explicit Rig(CoordStruct const & at = Centre(5, 8))
	{
		Tidy();
		Unit.Type = type;
		Unit.Owner = house;
		Place(Unit, at);
		Unit.CurrentMapCoords = CellStruct{static_cast<short>(at.X / 256), static_cast<short>(at.Y / 256)};
		Unit.FrozenStill = false;
		Unit.ThreatAvoidanceCoefficient = 0.0;
		Unit.PathDelayTimer.Start(1000);
		for (int & step : Unit.PathDirections) {
			step = -1;
		}
		Unit.PrimaryFacing.SetCurrent(Dir(0x4000));
		Loco.Owner = &Unit;
		Loco.LinkedTo = &Unit;
	}
	~Rig()
	{
		Unit.Type = nullptr;
		Unit.Destination = nullptr;
		Unit.Target = nullptr;
		Unit.FollowerCar = nullptr;
		Unit.unknown_abstract_array_588.Clear();
		Loco.Owner = nullptr;
		Loco.LinkedTo = nullptr;
	}
	// Heading for (9, 8), the path two steps east.
	void Ready()
	{
		Loco.MovingDestination = Centre(9, 8);
		Unit.PathDirections[0] = 2;
		Unit.PathDirections[1] = 2;
	}
	bool Process() { return Loco.Base::Process(); }
	Frame101 Frame;
	TechnoArrayGuard Guard;
	Truck Unit;
	FakeTracked<Base> Loco;
	LentLocomotor Lent{Unit}; // the unit's own (asked for its destination): the stand-in
};

template<class Base>
constexpr bool IsDrive = std::is_same_v<Base, DriveLocomotionClass>;

// --- Give_Up_Move (0x4B4890 / 0x6A3EC0) -----------------------------------

template<class Base>
void TestGiveUp()
{
	Rig<Base> rig;
	rig.Unit.EnterIdleResult = true;
	bool const empty = rig.Loco.Give_Up_Move();
	CheckK("give up, none queued: the destination dropped, false", !empty && rig.Unit.DestinationsSet == 1
		&& rig.Unit.LastDestinationSet == nullptr && rig.Unit.EnterIdles == 0);
	rig.Unit.unknown_abstract_array_588.AddItem(&world->At(9, 8));
	rig.Unit.Destination = &world->At(9, 8);
	bool const queued = rig.Loco.Give_Up_Move();
	CheckK("give up, one queued: aborted, idle (false, true) answered", queued && rig.Unit.EnterIdles == 1
		&& !rig.Unit.LastEnterIdleInitial && rig.Unit.LastEnterIdleUnused && rig.Unit.Destination == nullptr
		&& rig.Unit.DestinationsSet == 1);
}

// --- Process: the slope, arrivals, zones, turning, sinking ------------------

template<class Base>
void TestProcessIdle()
{
	{
		// A new slope (2): taken over three frames; nothing to do: false,
		// the speed dropped to 0. The same slope again: the timer kept.
		Rig<Base> rig;
		world->At(5, 8).SlopeIndex = 2;
		rig.Unit.SpeedPercentage = 0.5;
		bool const result = rig.Process();
		CheckK("slope: false", !result);
		CheckK("slope: ramps, timer and rate", rig.Loco.CurrentRamp == 2 && rig.Loco.PreviousRamp == 0
			&& rig.Loco.SlopeTimer.StartTime == 101 && rig.Loco.SlopeTimer.TimeLeft == 3 && rig.Loco.SlopeRate == 3);
		CheckK("nothing to do: speed 0", rig.Unit.SpeedPercentage == 0.0);
		Unsorted::CurrentFrame = 105;
		rig.Process();
		CheckK("same slope: timer kept", rig.Loco.SlopeTimer.StartTime == 101 && rig.Loco.PreviousRamp == 0);
	}
	{
		// The destination is the cell it stands in: given up, false.
		Rig<Base> rig;
		rig.Ready();
		rig.Unit.Destination = &world->At(5, 8);
		CheckK("cell reached: false", !rig.Process());
		CheckK("cell reached: destination dropped", rig.Unit.DestinationsSet == 1 && rig.Unit.LastDestinationSet == nullptr);
	}
	{
		// Guarding, not driving, the destination where it stands: given up.
		// Driving: it carries on (no path, the delay running: true).
		Rig<Base> rig;
		rig.Unit.CurrentMission = Mission::Guard;
		rig.Loco.MovingDestination = rig.Unit.Location;
		CheckK("guard, arrived: false", !rig.Process());
		CheckK("guard, arrived: destination dropped", rig.Unit.DestinationsSet == 1);
		rig.Loco.IsDriving = true;
		CheckK("guard, driving: true", rig.Process());
		CheckK("guard, driving: nothing dropped", rig.Unit.DestinationsSet == 1 && rig.Loco.SpeedAccum == 0);
	}
	{
		// In the playfield, bound for another zone: the coordinate headed to
		// given up and the destination dropped; Is_Moving answers (true,
		// the destination is the locomotor's own).
		Rig<Base> rig;
		rig.Ready();
		rig.Unit.IsInPlayfield = true;
		rig.Unit.SameZoneAnswer = false;
		rig.Loco.HeadToCoord = Centre(6, 8);
		rig.Loco.IsDriving = true;
		CheckK("other zone: true", rig.Process());
		CheckK("other zone: asked about the destination", rig.Unit.ZoneAsked.size() == 1
			&& Same(rig.Unit.ZoneAsked[0], Centre(9, 8)));
		CheckK("other zone: head given up, destination dropped", Same(rig.Loco.HeadToCoord, Zero) && !rig.Loco.IsDriving
			&& rig.Unit.DestinationsSet == 1 && rig.Unit.LastDestinationSet == nullptr);
		// One queued, idle answers true: false at once.
		rig.Unit.unknown_abstract_array_588.AddItem(&world->At(9, 8));
		rig.Unit.EnterIdleResult = true;
		CheckK("other zone, queued: false", !rig.Process());
		CheckK("other zone, queued: idled", rig.Unit.EnterIdles == 1 && rig.Unit.DestinationsSet == 1);
	}
	{
		// Sinking with nothing to do: the head given up, no speed to reach,
		// stopped.
		Rig<Base> rig;
		rig.Unit.IsSinking = true;
		rig.Loco.HeadToCoord = CoordStruct{rig.Unit.Location.X, rig.Unit.Location.Y, 50};
		rig.Loco.IsDriving = true;
		rig.Loco.movementspeed_50 = 0.7;
		rig.Unit.SpeedPercentage = 0.5;
		CheckK("sinking: false", !rig.Process());
		CheckK("sinking: head given up, speeds 0", Same(rig.Loco.HeadToCoord, Zero) && !rig.Loco.IsDriving
			&& rig.Loco.movementspeed_50 == 0.0 && rig.Unit.SpeedPercentage == 0.0);
	}
	{
		// Not sinking, a destination cell elsewhere: moved to where it says.
		Rig<Base> rig;
		rig.Unit.Destination = &world->At(8, 8);
		CoordStruct there;
		world->At(8, 8).GetDestination(&there, &rig.Unit);
		CheckK("destination: true", rig.Process());
		CheckK("destination: moved to it", Same(rig.Loco.MovingDestination, there) && there.X == Centre(8, 8).X);
	}
}

// LIBRARY Delta6 DriveLocomotorMakesWake= and ShipLocomotorMakesWake= no
// (Phobos 0.5): no wake; the type's MakesWake=yes: the wake again.
template<class Base>
void TestDelta6Wake()
{
	Rig<Base> rig;
	rig.Ready();
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;
	std::strcpy(type->ID, "D6BOAT");
	CCINIClass rules;
	rules.WriteString("AudioVisual", IsDrive<Base> ? "DriveLocomotorMakesWake" : "ShipLocomotorMakesWake", "no");
	Library::Clear();
	Library::Select(Library::Id::Delta6);
	Library::Read_General(&rules);
	Library::Read_Techno_Type(type, &rules);
	world->Rules.Wake = wake;
	world->At(5, 8).Land = LandType::Water;
	rig.Unit.PrimaryFacing.SetROT(1);
	rig.Unit.PrimaryFacing.SetDesired(Dir(0x8000));
	Unsorted::CurrentFrame = IsDrive<Base> ? 110 : 112;
	Game::IsActive = true;
	rig.Process();
	Game::IsActive = false;
	CheckK("delta6 MakesWake switch no: no wake", AnimClass::Array.Count == anims);
	rules.WriteString("D6BOAT", "MakesWake", "yes");
	Library::Read_Techno_Type(type, &rules);
	Unsorted::CurrentFrame = 120;
	Game::IsActive = true;
	rig.Process();
	Game::IsActive = false;
	CheckK("delta6 MakesWake=yes: the wake", AnimClass::Array.Count == anims + 1
		&& AnimClass::Array.Items[anims]->Type == wake);
	Game::IsActive = true;
	for (int i = anims; i < AnimClass::Array.Count; ++i) {
		AnimClass::Array.Items[i]->Limbo();
	}
	Game::IsActive = false;
	DropAnims(anims, destroyed);
	Library::Clear();
	world->Rules.Wake = nullptr;
	world->At(5, 8).Land = LandType::Clear;
	type->ID[0] = '\0';
}

template<class Base>
void TestProcessTurning()
{
	{
		// The body turning: IsRotating set; on water the wake (Drive every
		// tenth frame; Ship every eighth, not for a type under water).
		Rig<Base> rig;
		rig.Ready();
		int const anims = AnimClass::Array.Count;
		int const destroyed = DestroyedObjects.Count;
		world->Rules.Wake = wake;
		world->At(5, 8).Land = LandType::Water;
		rig.Unit.PrimaryFacing.SetROT(1);
		rig.Unit.PrimaryFacing.SetDesired(Dir(0x8000));
		Unsorted::CurrentFrame = 110;
		Game::IsActive = true;
		bool const result = rig.Process();
		Game::IsActive = false;
		CheckK("turning: true, rotating", result && rig.Loco.IsRotating);
		int const madeAt110 = AnimClass::Array.Count - anims;
		CheckK("frame 110: the wake (Drive only)", madeAt110 == (IsDrive<Base> ? 1 : 0));
		if (madeAt110 == 1) {
			AnimClass const * const anim = AnimClass::Array.Items[anims];
			CheckK("wake: at the vehicle", anim->Type == wake && anim->Location.X == rig.Unit.Location.X
				&& anim->Location.Y == rig.Unit.Location.Y);
		}
		Unsorted::CurrentFrame = 112;
		Game::IsActive = true;
		rig.Process();
		Game::IsActive = false;
		int const madeAt112 = AnimClass::Array.Count - anims - madeAt110;
		CheckK("frame 112: the wake (Ship only)", madeAt112 == (IsDrive<Base> ? 0 : 1));
		type->Underwater = true;
		Unsorted::CurrentFrame = 120;
		Game::IsActive = true;
		rig.Process();
		Game::IsActive = false;
		type->Underwater = false;
		int const madeAt120 = AnimClass::Array.Count - anims - madeAt110 - madeAt112;
		CheckK("frame 120, under water: the wake (Drive only)", madeAt120 == (IsDrive<Base> ? 1 : 0));
		Game::IsActive = true;
		for (int i = anims; i < AnimClass::Array.Count; ++i) {
			AnimClass::Array.Items[i]->Limbo();
		}
		Game::IsActive = false;
		DropAnims(anims, destroyed);
		world->Rules.Wake = nullptr;
		// The turn done: IsRotating cleared, the position updated (0).
		rig.Unit.PrimaryFacing.SetCurrent(Dir(0x8000));
		CheckK("turn done: true", rig.Process());
		CheckK("turn done: unflagged, updated (0)", !rig.Loco.IsRotating && rig.Unit.Positions.size() == 1
			&& rig.Unit.Positions[0] == 0);
	}
}

// --- Process: a track started and driven --------------------------------------

template<class Base>
void TestProcessDrive()
{
	// East from the centre of (5, 8) at 20 leptons a frame, frozen in place
	// until now: the track east (18) started toward the centre of (6, 8);
	// 20 = 7 + 7 + 6: the first two points (1,419 and 1,430), then 6 / 7 of
	// the 11 leptons to the third (9, truncated): 1,439.
	Rig<Base> rig;
	rig.Ready();
	rig.Unit.Speed = 20;
	rig.Unit.FrozenStill = true;
	rig.Unit.IsWaitingBlockagePath = true;
	rig.Unit.ShouldScanForTarget = true;
	rig.Unit.SpeedPercentage = 0.25;
	CoordStruct const start = rig.Unit.Location;
	W14m::CrateProbe probe;
	probe.Put(world->At(6, 8), true);
	bool const result = rig.Process();
	CheckK("drive: true", result);
	CheckK("drive: asked about (6, 8) facing east", rig.Unit.Asked == 1 && rig.Unit.LastAsked == &world->At(6, 8)
		&& rig.Unit.LastFacing == 2 && rig.Unit.LastLevel == 0 && rig.Unit.LastAlt);
	CheckK("drive: crush tried at (6, 8)", rig.Unit.Crushes.size() == 1 && SameCell(rig.Unit.Crushes[0], 6, 8)
		&& rig.Unit.LastCrushWarn);
	CheckK("drive: track 18, point 2, 6 left", rig.Loco.TrackNumber == 18 && rig.Loco.TrackIndex == 2
		&& rig.Loco.SpeedAccum == 6 && !rig.Loco.IsOnShortTrack && !rig.Loco.IsRocking);
	CheckK("drive: heading for (6, 8)", Same(rig.Loco.HeadToCoord, Centre(6, 8)) && rig.Loco.IsDriving
		&& SameCell(rig.Unit.CurrentMapCoords, 6, 8) && !rig.Unit.ShouldScanForTarget);
	CheckK("drive: the crate asked of (6, 8), claimed there", !probe.HasCrate(world->At(6, 8))
		&& rig.Unit.Claimed(Centre(6, 8)));
	CheckK("drive: the path moved up", rig.Unit.PathDirections[0] == 2 && rig.Unit.PathDirections[1] == -1
		&& rig.Unit.PathDirections[23] == -1);
	CheckK("drive: full speed", rig.Loco.movementspeed_50 == 1.0 && rig.Unit.SpeedPercentage == 1.0);
	CheckK("drive: the spot it stood on let go, no longer frozen", rig.Unit.Unmarks == 1 && Same(rig.Unit.LastUnmarked, start)
		&& !rig.Unit.FrozenStill && !rig.Unit.IsWaitingBlockagePath);
	CheckK("drive: at 1,439", Same(rig.Unit.Location, CoordStruct{1439, 2176, 0}) && rig.Unit.IsOnMap);
	CheckK("drive: facing east", rig.Unit.PrimaryFacing.Current().Raw == 0x4000);
	// The next frame: 20 more (26 = 7 x 3 + 5) from point 2: points 2, 3
	// and 4 (1,441, 1,452, 1,463), 5 / 7 of the way to point 5 (7).
	CheckK("drive on: true", rig.Process());
	CheckK("drive on: point 5, 5 left, at 1,470", rig.Loco.TrackIndex == 5 && rig.Loco.SpeedAccum == 5
		&& Same(rig.Unit.Location, CoordStruct{1470, 2176, 0}) && rig.Unit.Asked == 1);
}

template<class Base>
void TestTrackEnd()
{
	{
		// At the end point of track 18, 20 leptons short of the centre of
		// (6, 8), 10 a frame: 10 - 7 = 3, plus 7 x (1 - 20 / 11) = -5.73,
		// truncated to -5: -2 left. Placed at the centre (same cell, so no
		// marks), frozen, off the track; updated (2); idle asked (false,
		// true) through TryEnterIdle.
		Rig<Base> rig(CoordStruct{1644, 2176, 0});
		rig.Loco.TrackNumber = 18;
		rig.Loco.TrackIndex = 23;
		rig.Loco.IsDriving = true;
		rig.Loco.HeadToCoord = Centre(6, 8);
		rig.Loco.movementspeed_50 = 0.5;
		rig.Unit.Speed = 10;
		int const marks = rig.Unit.Marks;
		bool const result = rig.Loco.Drive_Along_Track(false);
		CheckK("end: false", !result);
		CheckK("end: at the centre, frozen", Same(rig.Unit.Location, Centre(6, 8)) && rig.Unit.FrozenStill
			&& rig.Unit.Marks == marks && rig.Unit.IsOnMap);
		CheckK("end: -2 left, off the track", rig.Loco.SpeedAccum == -2 && rig.Loco.TrackNumber == -1
			&& rig.Loco.TrackIndex == 0 && Same(rig.Loco.HeadToCoord, Zero) && !rig.Loco.IsDriving);
		CheckK("end: updated (2), idle asked", rig.Unit.Positions.size() == 1 && rig.Unit.Positions[0] == 2
			&& rig.Unit.EnterIdles == 1 && !rig.Unit.LastEnterIdleInitial && rig.Unit.LastEnterIdleUnused);
		CheckK("end: the speed to reach set", rig.Unit.SpeedPercentage == 0.5);
	}
	{
		// The same with the destination the cell reached, moving: arrived;
		// the destination cleared, the motion aborted, idle (true): true.
		Rig<Base> rig(CoordStruct{1644, 2176, 0});
		rig.Loco.TrackNumber = 18;
		rig.Loco.TrackIndex = 23;
		rig.Loco.IsDriving = true;
		rig.Loco.HeadToCoord = Centre(6, 8);
		rig.Loco.MovingDestination = Centre(6, 8);
		rig.Unit.Destination = &world->At(6, 8);
		rig.Unit.CurrentMission = Mission::Move;
		rig.Unit.EnterIdleResult = true;
		rig.Unit.PathDirections[0] = 2;
		rig.Unit.Speed = 10;
		bool const result = rig.Loco.Drive_Along_Track(false);
		CheckK("arrived: true", result);
		CheckK("arrived: destination cleared, motion aborted", Same(rig.Loco.MovingDestination, Zero)
			&& rig.Unit.Destination == nullptr && rig.Unit.PathDirections[0] == -1 && rig.Unit.EnterIdles == 1);
	}
	{
		// A path into a tunnel (8) with no tube under the vehicle: the path
		// and track dropped, the head cleared without touching IsDriving.
		Rig<Base> rig;
		rig.Unit.PathDirections[0] = 8;
		rig.Loco.IsDriving = true;
		int const marks = rig.Unit.Marks;
		CheckK("no tube: false", !rig.Loco.Drive_Along_Track(false));
		CheckK("no tube: picked up, dropped, still driving", rig.Unit.Marks == marks + 1 && rig.Unit.LastMark == MarkType::Up
			&& rig.Unit.PathDirections[0] == -1 && rig.Loco.TrackNumber == -1 && Same(rig.Loco.HeadToCoord, Zero)
			&& rig.Loco.IsDriving);
	}
	{
		// Off a track: the leftover cleared, nothing else.
		Rig<Base> rig;
		rig.Loco.SpeedAccum = 4;
		rig.Unit.SpeedPercentage = 0.25;
		CheckK("off a track: false", !rig.Loco.Drive_Along_Track(false));
		CheckK("off a track: leftover cleared", rig.Loco.SpeedAccum == 0 && rig.Unit.SpeedPercentage == 0.25);
	}
}

// --- The speed ------------------------------------------------------------------

template<class Base>
void TestSpeed()
{
	type->Accelerates = true;
	type->DecelerationFactor = 0.05;
	type->AccelerationFactor = 0.03;
	type->Speed = 6;
	{
		// 600 leptons from the destination, slowing down within 1,000: the
		// speed less the full speed times 0.05; the full speed is slot 227
		// (10) for Drive, the type's Speed (6) for Ship.
		Rig<Base> rig;
		rig.Loco.TrackNumber = 18;
		rig.Loco.IsDriving = true;
		rig.Loco.MovingDestination = CoordStruct{rig.Unit.Location.X + 600, rig.Unit.Location.Y, 0};
		rig.Loco.movementspeed_50 = 1.0;
		type->SlowdownDistance = 1000;
		rig.Unit.SpeedPercentage = 1.0;
		rig.Loco.Drive_Along_Track(false);
		double const full = IsDrive<Base> ? 10.0 : 6.0;
		CheckK("braking: by the full speed", rig.Unit.SpeedPercentage == FPU::Chop_Subtract(1.0, FPU::Chop_Multiply(full, 0.05))
			&& rig.Unit.SpeedPercentage != 1.0);
		// At 0.4: not below 0.3 (the float 0.3, widened).
		rig.Unit.SpeedPercentage = 0.4;
		rig.Loco.Drive_Along_Track(false);
		CheckK("braking: at least 0.3f", rig.Unit.SpeedPercentage == 0.30000001192092896);
		// Sinking, far: by 0.0015 of the full speed, at least 0.1f.
		type->SlowdownDistance = 0;
		rig.Unit.IsSinking = true;
		rig.Unit.SpeedPercentage = 0.5;
		rig.Loco.Drive_Along_Track(false);
		CheckK("sinking: by 0.0015", rig.Unit.SpeedPercentage
			== FPU::Chop_Subtract(0.5, FPU::Chop_Multiply(full, 0.001500000013038516)));
		rig.Unit.SpeedPercentage = 0.1;
		rig.Loco.Drive_Along_Track(false);
		CheckK("sinking: at least 0.1f", rig.Unit.SpeedPercentage == 0.10000000149011612);
		rig.Unit.IsSinking = false;
		// Below the speed to reach: up by 0.03. A train car follows.
		TechnoArrayGuard carGuard;
		Truck car;
		car.Type = type;
		rig.Unit.FollowerCar = &car;
		rig.Unit.SpeedPercentage = 0.2;
		rig.Loco.Drive_Along_Track(false);
		CheckK("accelerating: up by 0.03, the car too", rig.Unit.SpeedPercentage == FPU::Chop_Add(0.03, 0.2)
			&& car.SpeedPercentage == rig.Unit.SpeedPercentage);
		rig.Unit.FollowerCar = nullptr;
		car.Type = nullptr;
		// Crushing: at most 0.2, kept as the speed to reach.
		rig.Unit.IsCrushingSomething = true;
		rig.Loco.Drive_Along_Track(false);
		CheckK("crushing: 0.2", rig.Loco.movementspeed_50 == 0.2 && rig.Unit.SpeedPercentage == 0.2);
		// LIBRARY Delta6 (Phobos 0.5): [General] CrushSlowdownMultiplier=
		// the default of the type's; SkipCrushSlowdown=yes: as when not
		// crushing (up by 0.03, the speed to reach kept).
		{
			char savedId[sizeof(type->ID)];
			std::memcpy(savedId, type->ID, sizeof(savedId));
			std::strcpy(type->ID, "W14VCRUSH");
			CCINIClass ini;
			ini.WriteString("General", "CrushSlowdownMultiplier", "0.5");
			auto read = [&](Library::Id id) {
				Library::Clear();
				Library::Select(id);
				Library::Read_General(&ini);
				Library::Read_Techno_Type(type, &ini);
				rig.Loco.movementspeed_50 = 1.0;
				rig.Unit.SpeedPercentage = 1.0;
			};
			read(Library::Id::Delta5);
			rig.Loco.Drive_Along_Track(false);
			CheckK("delta5 [General] CrushSlowdownMultiplier=0.5: 0.2", rig.Loco.movementspeed_50 == 0.2);
			read(Library::Id::Delta6);
			rig.Loco.Drive_Along_Track(false);
			CheckK("delta6 [General] CrushSlowdownMultiplier=0.5", rig.Loco.movementspeed_50 == 0.5
				&& rig.Unit.SpeedPercentage == 0.5);
			ini.WriteString("W14VCRUSH", "CrushSlowdownMultiplier", "0.75");
			read(Library::Id::Delta6);
			rig.Loco.Drive_Along_Track(false);
			CheckK("delta6 the type's CrushSlowdownMultiplier= first", rig.Loco.movementspeed_50 == 0.75);
			ini.WriteString("W14VCRUSH", "SkipCrushSlowdown", "yes");
			read(Library::Id::Delta6);
			rig.Unit.SpeedPercentage = 0.2;
			rig.Loco.Drive_Along_Track(false);
			CheckK("delta6 SkipCrushSlowdown=yes: up by 0.03, the speed to reach kept",
				rig.Loco.movementspeed_50 == 1.0 && rig.Unit.SpeedPercentage == FPU::Chop_Add(0.03, 0.2));
			read(Library::Id::Delta5);
			rig.Unit.SpeedPercentage = 0.2;
			rig.Loco.Drive_Along_Track(false);
			CheckK("delta5 SkipCrushSlowdown=yes: 0.75 (Delta 4's)", rig.Loco.movementspeed_50 == 0.75);
			Library::Clear();
			std::memcpy(type->ID, savedId, sizeof(savedId));
			rig.Loco.movementspeed_50 = 0.2;
		}
		rig.Unit.IsCrushingSomething = false;
		// A passive vehicle: the speed left alone.
		type->Passive = true;
		rig.Unit.SpeedPercentage = 0.1;
		rig.Loco.Drive_Along_Track(false);
		CheckK("passive: untouched", rig.Unit.SpeedPercentage == 0.1);
		type->Passive = false;
	}
	type->Accelerates = false;
	type->DecelerationFactor = 0.0;
	type->AccelerationFactor = 0.0;
	type->Speed = 0;
}

// --- Start_Next_Track: blocked steps -----------------------------------------

struct Overlays
{
	Overlays()
	{
		Sandbags.ArrayIndex = 0;
		Wall.ArrayIndex = 1;
		Wall.Wall = true;
		OverlayTypeClass::Array.AddItem(&Sandbags);
		OverlayTypeClass::Array.AddItem(&Wall);
	}
	~Overlays() { OverlayTypeClass::Array.Clear(); }
	OverlayTypeClass Sandbags;
	OverlayTypeClass Wall;
};

template<class Base>
void TestBlocked()
{
	{
		// Nothing to do, moving: the turret unlocked, the head given up,
		// `stop` the idle answer.
		Rig<Base> rig;
		rig.Loco.HeadToCoord = CoordStruct{rig.Unit.Location.X, rig.Unit.Location.Y, 0};
		rig.Loco.IsDriving = true;
		rig.Loco.IsTurretLockedDown = true;
		rig.Unit.CurrentMission = Mission::Move;
		rig.Unit.EnterIdleResult = true;
		bool stop = false;
		CheckK("idle: false", !rig.Loco.Start_Next_Track(stop, true, false));
		CheckK("idle: stop, unlocked, head given up", stop && !rig.Loco.IsTurretLockedDown
			&& Same(rig.Loco.HeadToCoord, Zero) && !rig.Loco.IsDriving && rig.Unit.EnterIdles == 1);
	}
	{
		// Facing north: turned east first (true), the cell not asked.
		Rig<Base> rig;
		rig.Ready();
		rig.Unit.PrimaryFacing.SetCurrent(Dir(0));
		bool stop = false;
		CheckK("turn first: true", rig.Loco.Start_Next_Track(stop, true, false));
		CheckK("turn first: toward east, not asked", Desired(rig.Unit.PrimaryFacing) == 0x4000 && rig.Unit.Asked == 0
			&& rig.Loco.TrackNumber == -1);
	}
	{
		// A moving blocker (2), the path delay running: waiting begins
		// (BlockagePathDelay 45), true; again two frames later: the wait
		// is not restarted.
		Rig<Base> rig;
		rig.Ready();
		world->Rules.BlockagePathDelay = 45;
		rig.Unit.Script = {2};
		rig.Unit.ShouldScanForTarget = true;
		bool stop = false;
		CheckK("blocked (2): true", rig.Loco.Start_Next_Track(stop, true, false));
		CheckK("blocked (2): waiting 45", rig.Unit.IsWaitingBlockagePath && rig.Unit.BlockagePathTimer.TimeLeft == 45
			&& rig.Unit.BlockagePathTimer.StartTime == 101);
		CheckK("blocked (2): no track, unflagged, path kept", rig.Loco.TrackNumber == -1 && !rig.Unit.ShouldScanForTarget
			&& rig.Unit.PathDirections[0] == 2 && rig.Unit.PathDirections[1] == 2 && Same(rig.Loco.HeadToCoord, Zero));
		Unsorted::CurrentFrame = 103;
		rig.Unit.Script = {2};
		rig.Loco.Start_Next_Track(stop, true, false);
		CheckK("blocked (2) again: the wait kept", rig.Unit.BlockagePathTimer.StartTime == 101);
		world->Rules.BlockagePathDelay = 60;
	}
	{
		// No way (7), no retry: the move given up (false); still flagged to
		// scan (the original clears it only on the other answers).
		Rig<Base> rig;
		rig.Ready();
		rig.Unit.Script = {7};
		rig.Unit.ShouldScanForTarget = true;
		bool stop = false;
		CheckK("no way (7): false", !rig.Loco.Start_Next_Track(stop, false, false));
		CheckK("no way (7): destination dropped, still flagged", rig.Unit.DestinationsSet == 1
			&& rig.Unit.ShouldScanForTarget && rig.Loco.TrackNumber == -1);
	}
	{
		// Something to destroy (5) and a wall there, no one: its cell
		// attacked; true, unflagged.
		Overlays overlays;
		Rig<Base> rig;
		rig.Ready();
		world->At(6, 8).OverlayTypeIndex = 1;
		rig.Unit.Script = {5};
		rig.Unit.ShouldScanForTarget = true;
		bool stop = false;
		CheckK("wall (5): true", rig.Loco.Start_Next_Track(stop, false, false));
		CheckK("wall (5): its cell attacked", rig.Unit.Orders == 1 && rig.Unit.LastOrder == Mission::Attack
			&& rig.Unit.LastOrderTarget == &world->At(6, 8) && rig.Unit.LastOrderDestination == nullptr);
		CheckK("wall (5): unflagged, no track", !rig.Unit.ShouldScanForTarget && rig.Loco.TrackNumber == -1);
		world->At(6, 8).OverlayTypeIndex = -1;
	}
	{
		// A crusher, 5, overlay index 0 (the original tests the index, not
		// -1): free; crushable there: rocking, straight on.
		Overlays overlays;
		overlays.Sandbags.Crushable = true;
		Rig<Base> rig;
		rig.Ready();
		rig.Unit.PathDirections[1] = 3;
		world->At(6, 8).OverlayTypeIndex = 0;
		type->Crusher = true;
		rig.Unit.Script = {5};
		bool stop = false;
		CheckK("crusher, index 0: false", !rig.Loco.Start_Next_Track(stop, false, false));
		CheckK("crusher, index 0: straight on, rocking", rig.Loco.TrackNumber == 18 && rig.Loco.IsRocking
			&& Same(rig.Loco.HeadToCoord, Centre(6, 8)) && rig.Unit.Orders == 0);
		type->Crusher = false;
		world->At(6, 8).OverlayTypeIndex = -1;
	}
	{
		// A vehicle in the cell beyond on overlay 0, moving as a crusher
		// (zone 12): Drive goes straight on rocking; Ship does not look.
		Overlays overlays;
		Rig<Base> rig;
		rig.Ready();
		TechnoArrayGuard otherGuard;
		FakeUnit other;
		other.Location = Centre(7, 8);
		world->At(7, 8).OverlayTypeIndex = 0;
		world->At(7, 8).FirstObject = &other;
		type->MovementZone = 0xC;
		bool stop = false;
		// (CellClass's typed lookups answer only while the game is active.)
		Game::IsActive = true;
		rig.Loco.Start_Next_Track(stop, false, false);
		Game::IsActive = false;
		CheckK("vehicle beyond: rocking for Drive only", rig.Loco.IsRocking == IsDrive<Base> && rig.Loco.TrackNumber == 18);
		type->MovementZone = 0;
		world->At(7, 8).FirstObject = nullptr;
		world->At(7, 8).OverlayTypeIndex = -1;
	}
}

// --- Start_Next_Track: a path searched for, a two-cell track ------------------

template<class Base>
void TestStart()
{
	{
		// No path, the delay over (the delay restarted, PathDelay 0.5: 450
		// frames, then by the search that finds a path at 0): the path east
		// four times; the first cell asked (free); waits reset to 10; the
		// track east started.
		Rig<Base> rig;
		rig.Loco.MovingDestination = Centre(9, 8);
		rig.Unit.PathDelayTimer = CDTimerClass{};
		rig.Unit.PathWaitTimes = 3;
		RulesClass & rules = *RulesClass::Instance;
		double const savedDelay = rules.PathDelay;
		rules.PathDelay = 0.5;
		bool stop = false;
		CheckK("path: false", !rig.Loco.Start_Next_Track(stop, true, false) && !stop);
		CheckK("path: delay restarted", rig.Unit.PathDelayTimer.TimeLeft == 0 && rig.Unit.PathDelayTimer.StartTime == 101);
		CheckK("path: east, moved up one", rig.Unit.PathDirections[0] == 2 && rig.Unit.PathDirections[1] == 2
			&& rig.Unit.PathDirections[2] == 2 && rig.Unit.PathDirections[3] == -1);
		CheckK("path: waits 10, two questions, track 18", rig.Unit.PathWaitTimes == 10 && rig.Unit.Asked == 2
			&& rig.Loco.TrackNumber == 18 && Same(rig.Loco.HeadToCoord, Centre(6, 8)));
		rules.PathDelay = savedDelay;
	}
	{
		// North then north-east from (5, 8): the two-cell track 1 (flag 8);
		// both cells free: heading for the centre of (6, 6), the path moved
		// up two.
		Rig<Base> rig;
		rig.Loco.MovingDestination = Centre(8, 4);
		rig.Unit.PrimaryFacing.SetCurrent(Dir(0));
		rig.Unit.PathDirections[0] = 0;
		rig.Unit.PathDirections[1] = 1;
		rig.Unit.PathDirections[2] = 1;
		rig.Unit.Script = {0, 0};
		W14m::CrateProbe probe;
		probe.Put(world->At(5, 7), true);
		probe.Put(world->At(6, 6), true);
		bool stop = false;
		CheckK("two cells: false", !rig.Loco.Start_Next_Track(stop, true, false));
		CheckK("two cells: track 1 to (6, 6)", rig.Loco.TrackNumber == 1 && rig.Loco.TrackIndex == 0
			&& Same(rig.Loco.HeadToCoord, Centre(6, 6)) && rig.Loco.IsDriving && SameCell(rig.Unit.CurrentMapCoords, 6, 6));
		CheckK("two cells: asked of (6, 6) facing north-east", rig.Unit.Asked == 2 && rig.Unit.LastAsked == &world->At(6, 6)
			&& rig.Unit.LastFacing == 1 && rig.Unit.LastLevel == 0);
		CheckK("two cells: crates of (5, 7) and (6, 6)", !probe.HasCrate(world->At(5, 7))
			&& !probe.HasCrate(world->At(6, 6)));
		CheckK("two cells: path moved up two, flagged", rig.Unit.PathDirections[0] == 1 && rig.Unit.PathDirections[1] == -1
			&& rig.Unit.unknown_bool_68B);
	}
	{
		// The second cell blocked by a mover (2): started again straight on
		// (track 0, one cell north).
		Rig<Base> rig;
		rig.Loco.MovingDestination = Centre(8, 4);
		rig.Unit.PrimaryFacing.SetCurrent(Dir(0));
		rig.Unit.PathDirections[0] = 0;
		rig.Unit.PathDirections[1] = 1;
		rig.Unit.PathDirections[2] = 1;
		rig.Unit.Script = {0, 2};
		W14m::CrateProbe probe;
		probe.Put(world->At(5, 7), true);
		probe.Put(world->At(6, 6), true);
		bool stop = false;
		CheckK("second blocked: false", !rig.Loco.Start_Next_Track(stop, true, false));
		CheckK("second blocked: straight north", rig.Loco.TrackNumber == 0 && Same(rig.Loco.HeadToCoord, Centre(5, 7))
			&& rig.Unit.PathDirections[0] == 1 && rig.Unit.PathDirections[1] == 1 && rig.Unit.PathDirections[2] == -1);
		// (5, 7) is asked twice, the second time without a crate left;
		// (6, 6) never.
		CheckK("second blocked: three questions, the crate of (5, 7)", rig.Unit.Asked == 3
			&& !probe.HasCrate(world->At(5, 7)) && probe.HasCrate(world->At(6, 6)));
	}
}

// --- Drive_Along_Track: a jump between tracks, crushing ----------------------

template<class Base>
void TestJump()
{
	for (int passive = 0; passive < 2; ++passive) {
		// On track 1 (raw 3) at its jump point 37, the path east: the turn
		// track from its facing (north-east) to east is 10 (raw 6, entry
		// 16). Taken by a passive vehicle only (the original's test of
		// UnitTypeClass +0xE0C): track 10 from point 15, heading for the
		// cell east of the old head, the path moved up.
		Rig<Base> rig;
		type->Passive = passive != 0;
		CoordStruct const head = Centre(7, 7);
		rig.Loco.TrackNumber = 1;
		rig.Loco.TrackIndex = 37;
		rig.Loco.IsDriving = true;
		rig.Loco.HeadToCoord = head;
		int face = DriveTrack::RawTrack[3].TrackPoint[37].Face;
		Point2D const at = rig.Loco.Track_Point_Coord(DriveTrack::RawTrack[3].TrackPoint[37].Point, face);
		rig.Unit.Location = CoordStruct{at.X, at.Y, 0};
		rig.Unit.PathDirections[0] = 2;
		rig.Unit.PathDirections[1] = 4;
		rig.Unit.Speed = 8;
		rig.Unit.Script = {0};
		W14m::CrateProbe probe;
		probe.Put(world->At(8, 7), true);
		rig.Loco.Drive_Along_Track(false);
		CoordStruct const ahead{head.X + 256, head.Y, 0};
		CheckK("jump: the cell ahead asked, facing east", rig.Unit.Asked == 1
			&& rig.Unit.LastAsked == &world->At(8, 7) && rig.Unit.LastFacing == 2);
		if (passive != 0) {
			CheckK("jump, passive: track 10 from its entry", rig.Loco.TrackNumber == 10 && rig.Loco.TrackIndex == 16
				&& !rig.Loco.IsOnShortTrack);
			CheckK("jump, passive: heading east of the old head", Same(rig.Loco.HeadToCoord, ahead) && rig.Loco.IsDriving
				&& !probe.HasCrate(world->At(8, 7)) && rig.Unit.Claimed(ahead));
			CheckK("jump, passive: updated (2), path moved up", rig.Unit.Positions.size() == 1 && rig.Unit.Positions[0] == 2
				&& rig.Unit.PathDirections[0] == 4);
		} else {
			CheckK("jump, not passive: stays on track 1", rig.Loco.TrackNumber == 1 && rig.Loco.TrackIndex == 38
				&& Same(rig.Loco.HeadToCoord, head) && rig.Unit.Positions.empty() && probe.HasCrate(world->At(8, 7))
				&& rig.Unit.PathDirections[0] == 2);
		}
		type->Passive = false;
	}
}

template<class Base>
void TestCrushOverlay()
{
	// Track 18 from point 10 (1,529, in (5, 8)) to point 11 (1,540, in
	// (6, 8)), rocking, a crusher that tilts: Drive rocks over a wall
	// (-0.05); Ship crushes over the overlay type of index 0 (-0.02).
	Overlays overlays;
	type->Crusher = true;
	type->TiltsWhenCrushes = true;
	for (int overlay = 0; overlay < 2; ++overlay) {
		Rig<Base> rig(CoordStruct{1529, 2176, 0});
		rig.Loco.TrackNumber = 18;
		rig.Loco.TrackIndex = 11;
		rig.Loco.IsDriving = true;
		rig.Loco.IsRocking = true;
		rig.Loco.HeadToCoord = Centre(6, 8);
		rig.Unit.Speed = 8;
		world->At(6, 8).OverlayTypeIndex = overlay;
		int const marks = rig.Unit.Marks;
		rig.Loco.Drive_Along_Track(false);
		CheckK("crush: into (6, 8), marked up and down", rig.Unit.Marks >= marks + 2 && rig.Unit.Location.X / 256 == 6);
		bool const wall = overlay == 1;
		if constexpr (IsDrive<Base>) {
			CheckK("drive: rocks over the wall only", rig.Unit.RockingForwardsPerFrame == (wall ? -0.05f : 0.0f)
				&& !rig.Unit.IsCrushingSomething);
		} else {
			CheckK("ship: crushes over index 0 only", rig.Unit.RockingForwardsPerFrame == (wall ? 0.0f : -0.02f)
				&& rig.Unit.IsCrushingSomething == !wall);
		}
		world->At(6, 8).OverlayTypeIndex = -1;
	}
	type->Crusher = false;
	type->TiltsWhenCrushes = false;
}

template<class Base>
void RunAll(char const * kind)
{
	Kind = kind;
	TestGiveUp<Base>();
	TestProcessIdle<Base>();
	TestProcessTurning<Base>();
	TestDelta6Wake<Base>();
	TestProcessDrive<Base>();
	TestTrackEnd<Base>();
	TestSpeed<Base>();
	TestBlocked<Base>();
	TestStart<Base>();
	TestJump<Base>();
	TestCrushOverlay<Base>();
}

} // namespace

int main()
{
	static World theWorld;
	world = &theWorld;
	house = new HouseClass;
	type = new UnitTypeClass;
	type->SpeedType = 2; // the world's clear ground is open to speed type 2
	type->Strength = 100;
	wake = new AnimTypeClass;
	wake->End = 10;
	wake->Rate = 1;
	AStarClass::Instance.SetMapDimensions(MapClass::Instance.MapRect);
	AStarClass::Instance.AllocateLevelTables();
	RunAll<DriveLocomotionClass>("Drive");
	RunAll<ShipLocomotionClass>("Ship");
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
