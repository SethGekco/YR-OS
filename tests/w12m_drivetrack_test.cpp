// The track functions of the Drive and Ship locomotors (wave 12b, middle
// range): the two classes carry the same code at different addresses, so
// one set of checks runs over both.
// VERIFIES 0x4AFE00 (DriveLocomotionClass::Stop_Moving, slot 18)
// VERIFIES 0x4B0C40 (DriveLocomotionClass::Force_Track, slot 28)
// VERIFIES 0x4B48D0 (DriveLocomotionClass::Mark_All_Occupation_Bits, slot 39)
// VERIFIES 0x4B4920 (DriveLocomotionClass::Is_Moving_Here, slot 40)
// VERIFIES 0x4B4B00 (DriveLocomotionClass::Will_Jump_Tracks, slot 41)
// VERIFIES 0x4B4780 (DriveLocomotionClass::Track_Point_Coord (?))
// VERIFIES 0x4B0AD0 (DriveLocomotionClass::Mark_Track_Occupation (?))
// VERIFIES 0x69F510 (ShipLocomotionClass::Stop_Moving, slot 18)
// VERIFIES 0x6A0310 (ShipLocomotionClass::Force_Track, slot 28)
// VERIFIES 0x6A3F00 (ShipLocomotionClass::Mark_All_Occupation_Bits, slot 39)
// VERIFIES 0x6A3F50 (ShipLocomotionClass::Is_Moving_Here, slot 40)
// VERIFIES 0x6A4130 (ShipLocomotionClass::Will_Jump_Tracks, slot 41)
// VERIFIES 0x6A3DB0 (ShipLocomotionClass::Track_Point_Coord (?))
// VERIFIES 0x6A01A0 (ShipLocomotionClass::Mark_Track_Occupation (?))
//
// Expected values by hand from the disassembly and the track tables read
// from re/gamemd-spawn.exe: TurnTrack[1] (0x7E7B34) is raw track 3 (short
// 7), facing 32, flag 8; TurnTrack[6] raw 4, flag 10; TurnTrack[8] flag 15;
// TurnTrack[18] flag 3; TurnTrack[27] flag 4; RawTrack[3] (0x7E7A58) jumps
// at 37, enters at 12 and reaches its next cell at point 22, which is
// (-229, 272) facing 12 (0x7E65F0); RawTrack[4] reaches it at point 19,
// (-195, 56); RawTrack[5] and RawTrack[6] have entries 15 and 16. A level
// is 104 leptons here (the game computes its copies at startup). The crate
// collection (CellClass::CollectCrate 0x481A00) is real since wave 14b:
// W14m::CrateProbe (tests/w14m_crateprobe.h) puts crates whose pick-up is
// seen (taken, or refused with the cell and house noted) on the cell.
#include "fakes.h"
#include "w14m_crateprobe.h"

#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "locomotion/drivetrack.h"
#include "map/mapclass.h"
#include "runtime/pending.h"
#include "tactical/tacticalclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cmath>
#include <cstdio>
#include <limits>
#include <vector>
#include "w12a_typerules.h"

namespace {

int failures = 0;
char const * Kind = "";

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s: %s\n", Kind, what);
		++failures;
	}
}

bool Same(CoordStruct const & left, CoordStruct const & right)
{
	return left.X == right.X && left.Y == right.Y && left.Z == right.Z;
}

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

// A map of null cells; Put installs one.
struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(4)
	{
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
	}
	~Board()
	{
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
	}
	CellClass & Put(short x, short y)
	{
		CellClass & cell = Storage[static_cast<std::size_t>(Used++)];
		cell.MapCoords = CellStruct{x, y};
		Cells[static_cast<std::size_t>(y * 0x200 + x)] = &cell;
		return cell;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	int Used = 0;
};

// A vehicle that records its marks (slots 60 and 61).
class Vehicle : public FakeUnit
{
public:
	struct Mark
	{
		bool Down;
		CoordStruct At;
	};
	void MarkAllOccupationBits(CoordStruct const & coords) override { Marks.push_back(Mark{true, coords}); }
	void UnmarkAllOccupationBits(CoordStruct const & coords) override { Marks.push_back(Mark{false, coords}); }
	std::vector<Mark> Marks;
};

// The locomotor with its two unconverted slots filled in.
template<class Base>
class Tracked : public ConcreteLocomotion<Base>
{
public:
	Matrix3D OPENYR_SYSTEM_CALL Draw_Matrix(VoxelIndexKey * key) override { return LocomotionClass::Draw_Matrix(key); }
	bool OPENYR_SYSTEM_CALL Process() override { return false; }
};

template<class Base>
struct Linked
{
	Linked()
	{
		Loco.Owner = &Unit;
		Loco.LinkedTo = &Unit;
	}
	TechnoArrayGuard Guard;
	Vehicle Unit;
	Tracked<Base> Loco;
};

// --- 0x4B4780 / 0x6A3DB0 ----------------------------------------------------

template<class Base>
void TestPointCoord()
{
	Linked<Base> linked;
	Tracked<Base> & loco = linked.Loco;
	loco.HeadToCoord = CoordStruct{1000, 2000, 3};
	Point2D const offset{10, -20};
	auto at = [&](int track, int face, Point2D const & want, int wantFace) {
		loco.TrackNumber = track;
		Point2D const got = loco.Track_Point_Coord(offset, face);
		return got.X == want.X && got.Y == want.Y && face == wantFace;
	};
	Check("point: flag 0 as it is", at(0, 37, Point2D{1010, 1980}, 37));
	Check("point: flag 3 swapped and X negated", at(18, 37, Point2D{1020, 2010}, 101));
	Check("point: flag 15 swapped, X and Y negated", at(8, 37, Point2D{1020, 1990}, 27));
	Check("point: flag 4 Y negated", at(27, 37, Point2D{1010, 2020}, 91));
	Check("point: flag 8 (Drive's turn 1) as it is", at(1, 0, Point2D{1010, 1980}, 0));
}

// --- 0x4B4B00 / 0x6A4130 ----------------------------------------------------

template<class Base>
void TestJump()
{
	Linked<Base> linked;
	Tracked<Base> & loco = linked.Loco;
	Vehicle & unit = linked.Unit;
	// Turn track 1 (facing 32: one of eight, 1) on raw track 3, at its jump
	// point 37.
	loco.TrackNumber = 1;
	loco.TrackIndex = 37;
	loco.IsOnShortTrack = false;
	auto jumps = [&](int direction) {
		unit.PathDirections[0] = direction;
		return loco.Will_Jump_Tracks();
	};
	Check("jump: east-north-east to 2 (turn 10, raw 6)", jumps(2));
	Check("jump: to 0 (turn 8, raw 6)", jumps(0));
	Check("jump: to 3 (turn 11, raw 5)", jumps(3));
	Check("jump: to 4 (turn 12, no track)", !jumps(4));
	Check("jump: the facing already", !jumps(1));
	Check("jump: no step (-1), or 8", !jumps(-1) && !jumps(8));
	Check("jump: out of range", !jumps(9) && !jumps(-2));
	loco.TrackIndex = 36;
	Check("jump: not at the jump point", !jumps(2));
	loco.TrackIndex = 37;
	// On the short track (raw 7, no jump point: -1).
	loco.IsOnShortTrack = true;
	Check("jump: the short track has none", !jumps(2));
	loco.TrackIndex = -1;
	Check("jump: the short track's -1 matches an index of -1", jumps(2));
	loco.IsOnShortTrack = false;
	// Turn track 2 (facing 64: 2) on raw track 4, jump point 26.
	loco.TrackNumber = 2;
	loco.TrackIndex = 26;
	Check("jump: turn 2 to 1 (turn 17, raw 3)", jumps(1));
	Check("jump: turn 2, its own facing", !jumps(2));
	// Turn track 9 (facing 32) has short track 0, whose jump index is 0:
	// index 0 never jumps (turn 10 would take it).
	loco.TrackNumber = 9;
	loco.TrackIndex = 0;
	loco.IsOnShortTrack = true;
	Check("jump: index 0 never jumps", !jumps(2));
	loco.IsOnShortTrack = false;
	// No track.
	loco.TrackNumber = -1;
	loco.TrackIndex = 37;
	Check("jump: on no track", !jumps(2));
}

// --- 0x4B4920 / 0x6A3F50 ----------------------------------------------------

template<class Base>
void TestMovingHere(int & level)
{
	Linked<Base> linked;
	Tracked<Base> & loco = linked.Loco;
	Vehicle & unit = linked.Unit;
	int const savedLevel = level;
	level = 104;

	// Heading nowhere, the object at the zero coordinate: no.
	unit.Location = CoordStruct{0, 0, 0};
	Check("here: heading nowhere", !loco.Is_Moving_Here(CoordStruct{0, 0, 0}));

	// No track: the cell headed for, a level up or down.
	loco.TrackNumber = -1;
	loco.HeadToCoord = CoordStruct{5 * 256 + 10, 7 * 256 + 200, 300};
	Check("here: the cell headed for", loco.Is_Moving_Here(CoordStruct{5 * 256 + 255, 7 * 256, 300 + 104}));
	Check("here: more than a level", !loco.Is_Moving_Here(CoordStruct{5 * 256, 7 * 256, 300 - 105}));
	Check("here: another cell", !loco.Is_Moving_Here(CoordStruct{5 * 256, 8 * 256, 300}));
	// Heading nowhere: where the object is (slot 6).
	loco.HeadToCoord = CoordStruct{0, 0, 0};
	unit.Location = CoordStruct{3 * 256 + 1, 4 * 256 + 2, 0};
	Check("here: the object's place", loco.Is_Moving_Here(CoordStruct{3 * 256 + 100, 4 * 256 + 100, 50}));

	// On turn track 1 short of point 22 (-229, 272): head (2688, 2688) gives
	// (2459, 2960), cell 9, 11; the height is the object's (200).
	loco.HeadToCoord = CoordStruct{10 * 256 + 128, 10 * 256 + 128, 0};
	unit.Location = CoordStruct{1, 1, 200};
	loco.TrackNumber = 1;
	loco.TrackIndex = 5;
	loco.IsOnShortTrack = false;
	CoordStruct const there{9 * 256 + 5, 11 * 256 + 250, 304};
	Check("here: the track's next cell", loco.Is_Moving_Here(there));
	Check("here: the track's next cell, too high", !loco.Is_Moving_Here(CoordStruct{there.X, there.Y, 305}));
	Check("here: still the cell headed for (height 0)", loco.Is_Moving_Here(CoordStruct{10 * 256, 10 * 256, -104}));
	loco.TrackIndex = 22;
	Check("here: at the point, only the cell headed for", !loco.Is_Moving_Here(there));
	loco.TrackIndex = 5;
	loco.IsOnShortTrack = true;
	Check("here: on the short track, only the cell headed for", !loco.Is_Moving_Here(there));
	loco.IsOnShortTrack = false;
	// Turn track 6 (flag 2) on raw track 4, point 19 (-195, 56): X negated,
	// (2883, 2744), cell 11, 10.
	loco.TrackNumber = 6;
	Check("here: a turned track", loco.Is_Moving_Here(CoordStruct{11 * 256, 10 * 256 + 1, 200}));
	Check("here: not the unturned cell", !loco.Is_Moving_Here(CoordStruct{9 * 256 + 200, 10 * 256 + 1, 200}));
	// Turn track 0 (raw 1, no next cell: -1).
	loco.TrackNumber = 0;
	Check("here: a track without a next cell", !loco.Is_Moving_Here(there));
	level = savedLevel;
}

// --- 0x4B0AD0 / 0x6A01A0, 0x4B48D0 / 0x6A3F00 -------------------------------

template<class Base>
void TestMarks()
{
	Linked<Base> linked;
	Tracked<Base> & loco = linked.Loco;
	Vehicle & unit = linked.Unit;
	CoordStruct const head{10 * 256 + 128, 10 * 256 + 128, 40};
	CoordStruct const there{2459, 2960, 77};
	unit.Location = CoordStruct{1, 2, 77};
	auto marked = [&](std::vector<Vehicle::Mark> const & want) {
		bool same = unit.Marks.size() == want.size();
		for (std::size_t i = 0; same && i < want.size(); ++i) {
			same = unit.Marks[i].Down == want[i].Down && Same(unit.Marks[i].At, want[i].At);
		}
		unit.Marks.clear();
		return same;
	};

	// Heading nowhere: nothing.
	loco.Mark_All_Occupation_Bits(MarkType::Down);
	Check("marks: heading nowhere", marked({}));

	// No track: HeadToCoord only.
	loco.HeadToCoord = head;
	loco.TrackNumber = -1;
	loco.Mark_All_Occupation_Bits(MarkType::Down);
	Check("marks: down", marked({{true, head}}));
	loco.Mark_All_Occupation_Bits(MarkType::Up);
	Check("marks: up", marked({{false, head}}));
	loco.Mark_All_Occupation_Bits(MarkType::ChangeRedraw);
	Check("marks: change and redraw is down", marked({{true, head}}));
	loco.Mark_All_Occupation_Bits(MarkType::Change);
	loco.Mark_All_Occupation_Bits(MarkType::OverlapDown);
	loco.Mark_All_Occupation_Bits(MarkType::OverlapUp);
	Check("marks: the others do nothing", marked({}));

	// On turn track 1 short of point 22: the point first, at the object's
	// height.
	loco.TrackNumber = 1;
	loco.TrackIndex = 5;
	loco.Mark_All_Occupation_Bits(MarkType::Down);
	Check("marks: track down", marked({{true, there}, {true, head}}));
	loco.Mark_All_Occupation_Bits(MarkType::Up);
	Check("marks: track up", marked({{false, there}, {false, head}}));
	loco.Mark_All_Occupation_Bits(MarkType::Change);
	Check("marks: track, change does nothing", marked({}));
	loco.TrackIndex = 22;
	loco.Mark_All_Occupation_Bits(MarkType::Down);
	Check("marks: at the point, the head only", marked({{true, head}}));

	// The helper on its own: any coordinate but the zero one.
	loco.TrackIndex = 0;
	loco.Mark_Track_Occupation(CoordStruct{5, 6, 7}, MarkType::Up);
	Check("marks: the helper", marked({{false, there}, {false, CoordStruct{5, 6, 7}}}));
	loco.Mark_Track_Occupation(CoordStruct{0, 0, 0}, MarkType::Up);
	Check("marks: the helper, zero", marked({}));
}

// --- 0x4AFE00 / 0x69F510 ----------------------------------------------------

template<class Base>
void TestStop()
{
	double const limit = static_cast<double>(0.3f);
	{
		Linked<Base> linked;
		Tracked<Base> & loco = linked.Loco;
		loco.MovingDestination = CoordStruct{5, 6, 7};
		loco.movementspeed_50 = 0.5;
		loco.Stop_Moving();
		Check("stop: no destination, speed 0.3f", Same(loco.MovingDestination, CoordStruct{0, 0, 0})
			&& loco.movementspeed_50 == limit && loco.movementspeed_50 != 0.3);
		loco.movementspeed_50 = 0.2;
		loco.Stop_Moving();
		Check("stop: slower kept", loco.movementspeed_50 == 0.2);
		loco.movementspeed_50 = std::numeric_limits<double>::quiet_NaN();
		loco.Stop_Moving();
		Check("stop: NaN kept", std::isnan(loco.movementspeed_50));
	}

	// A train: the engine stops its cars.
	UnitTypeClass train;
	train.IsTrain = true;
	UnitTypeClass plain;
	Linked<Base> linked;
	Tracked<Base> & loco = linked.Loco;
	Vehicle & engine = linked.Unit;
	engine.Type = &train;
	Vehicle first;
	Vehicle second;
	FakeDrive firstLoco;
	FakeDrive secondLoco;
	first.Locomotor = &firstLoco;
	second.Locomotor = &secondLoco;
	engine.FollowerCar = &first;
	first.FollowerCar = &second;
	loco.HeadToCoord = CoordStruct{700, 800, 0};
	loco.Stop_Moving();
	Check("stop: both cars", firstLoco.Stops == 1 && secondLoco.Stops == 1);
	// A car that follows itself ends the chain, not stopped.
	second.FollowerCar = &second;
	loco.Stop_Moving();
	Check("stop: a car following itself", firstLoco.Stops == 2 && secondLoco.Stops == 1);
	second.FollowerCar = nullptr;
	// A car without a locomotor is passed over.
	first.Locomotor = nullptr;
	loco.Stop_Moving();
	Check("stop: a car without a locomotor", firstLoco.Stops == 2 && secondLoco.Stops == 2);
	first.Locomotor = &firstLoco;
	// Not for a car, nor for a vehicle that is not a train, nor at rest.
	engine.IsFollowerCar = true;
	loco.Stop_Moving();
	engine.IsFollowerCar = false;
	engine.Type = &plain;
	loco.Stop_Moving();
	engine.Type = &train;
	loco.HeadToCoord = CoordStruct{0, 0, 0};
	loco.Stop_Moving();
	Check("stop: no cars stopped otherwise", firstLoco.Stops == 2 && secondLoco.Stops == 2);
	engine.FollowerCar = nullptr;
	first.FollowerCar = nullptr;
	first.Locomotor = nullptr;
	second.Locomotor = nullptr;
}

// --- 0x4B0C40 / 0x6A0310 ----------------------------------------------------

template<class Base>
void TestForceTrack()
{
	Linked<Base> linked;
	Tracked<Base> & loco = linked.Loco;
	Vehicle & unit = linked.Unit;
	Board board;
	CellClass & cell = board.Put(12, 13);
	CoordStruct const coord{12 * 256 + 128, 13 * 256 + 128, 16};
	// The crate pick-up is real: the probe's crates show it (the unit
	// crate reads the collector's house; taking a crate marks a dirty area
	// with the tactical view).
	W14m::CrateProbe probe;
	TacticalClass view{};
	TacticalClass * const savedView = TacticalClass::Instance;
	TacticalClass::Instance = &view;
	HouseClass house;
	unit.Owner = &house;
	unit.Location = CoordStruct{1, 1, 50};
	unit.IsAlive = true;
	unit.InLimbo = false; // made in limbo

	// The zero coordinate: the track only.
	probe.Put(cell, true);
	loco.HeadToCoord = CoordStruct{1, 2, 3};
	loco.TrackIndex = 9;
	loco.Force_Track(4, CoordStruct{0, 0, 0});
	Check("force: zero, the track only", loco.TrackNumber == 4 && loco.TrackIndex == 0
		&& Same(loco.HeadToCoord, CoordStruct{1, 2, 3}) && probe.HasCrate(cell));

	// Collected: marked on track 1's point 22 and at the coordinate.
	loco.movementspeed_50 = 0.25;
	loco.Force_Track(1, coord);
	Check("force: collected", !probe.HasCrate(cell) && probe.Refused.empty() && loco.TrackNumber == 1
		&& loco.TrackIndex == 0 && loco.IsDriving && Same(loco.HeadToCoord, coord) && Same(loco.MovingDestination, coord)
		&& loco.movementspeed_50 == 1.0);
	Check("force: marked down", unit.Marks.size() == 2 && unit.Marks[0].Down
		&& Same(unit.Marks[0].At, CoordStruct{coord.X - 229, coord.Y + 272, 50}) && unit.Marks[1].Down
		&& Same(unit.Marks[1].At, coord));
	unit.Marks.clear();

	// Not collected, a live object: the coordinate given up again.
	probe.Put(cell, false);
	loco.MovingDestination = CoordStruct{4, 4, 4};
	loco.movementspeed_50 = 0.5;
	loco.Force_Track(0, coord);
	Check("force: refused, alive", probe.Refused.size() == 1 && probe.Refused[0].X == 12 && probe.Refused[0].Y == 13
		&& probe.Houses.size() == 1 && probe.Houses[0] == &house && !probe.HasCrate(cell)
		&& !loco.IsDriving && Same(loco.HeadToCoord, CoordStruct{0, 0, 0})
		&& Same(loco.MovingDestination, CoordStruct{4, 4, 4}) && loco.movementspeed_50 == 0.5 && unit.Marks.empty());
	// Not alive: it keeps driving there.
	unit.IsAlive = false;
	probe.Put(cell, false);
	loco.Force_Track(0, coord);
	Check("force: refused, not alive", probe.Refused.size() == 2 && loco.IsDriving && Same(loco.HeadToCoord, coord)
		&& unit.Marks.empty());
	// Collected in limbo: as refused.
	unit.InLimbo = true;
	probe.Put(cell, true);
	loco.Force_Track(0, coord);
	Check("force: in limbo, not alive", !probe.HasCrate(cell) && probe.Refused.size() == 2 && loco.IsDriving
		&& Same(loco.HeadToCoord, coord) && Same(loco.MovingDestination, CoordStruct{4, 4, 4}) && unit.Marks.empty());
	unit.IsAlive = true;
	probe.Put(cell, true);
	loco.Force_Track(0, coord);
	Check("force: in limbo, alive", !probe.HasCrate(cell) && probe.Refused.size() == 2 && !loco.IsDriving
		&& Same(loco.HeadToCoord, CoordStruct{0, 0, 0}));
	unit.InLimbo = false;
	unit.IsAlive = false;
	unit.Owner = nullptr;
	TacticalClass::Instance = savedView;
}

template<class Base>
void Run(char const * kind, int & level)
{
	Kind = kind;
	TestPointCoord<Base>();
	TestJump<Base>();
	TestMovingHere<Base>(level);
	TestMarks<Base>();
	TestStop<Base>();
	TestForceTrack<Base>();
}

} // namespace

int main()
{
	RulesToTheEnd(); // unit types die announcing themselves to the rules (0x748190)
	// The tables, spot-checked against the executable's bytes.
	Kind = "tables";
	Check("RawTrack[3]", DriveTrack::RawTrack[3].JumpIndex == 37 && DriveTrack::RawTrack[3].EntryIndex == 12
		&& DriveTrack::RawTrack[3].CellIndex == 22 && DriveTrack::RawTrack[3].TrackPoint[22].Point.X == -229
		&& DriveTrack::RawTrack[3].TrackPoint[22].Point.Y == 272 && DriveTrack::RawTrack[3].TrackPoint[22].Face == 12);
	Check("RawTrack[0]", DriveTrack::RawTrack[0].TrackPoint == nullptr && DriveTrack::RawTrack[0].EntryIndex == 192);
	Check("RawTrack[15] point 15", DriveTrack::RawTrack[15].TrackPoint[15].Point.X == 16
		&& DriveTrack::RawTrack[15].TrackPoint[15].Point.Y == -4 && DriveTrack::RawTrack[15].TrackPoint[15].Face == 188);
	Check("TurnTrack[71]", DriveTrack::TurnTrack[71].NormalTrackStructIndex == 15
		&& DriveTrack::TurnTrack[71].ShortTrackStructIndex == 15 && DriveTrack::TurnTrack[71].Face == 192
		&& DriveTrack::TurnTrack[71].Flag == 0);

	Run<DriveLocomotionClass>("drive", InitialValues::g_8a07d0);
	Run<ShipLocomotionClass>("ship", InitialValues::g_b07838);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
