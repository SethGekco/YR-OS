// VERIFIES 0x419B00
// VERIFIES 0x418E20
// VERIFIES 0x4136C0
// VERIFIES 0x413850
// VERIFIES 0x41C2E0
// Where an aircraft lands (the free-spot test and the ring search), the
// aircraft tracker's saved-game part and the elevation facing (wave 13a),
// on the wave 10a ground. Expected values by hand; the ring search's cell
// from a model of its formula (the runtime's sin and cos, the same
// rounding) with the start predicted from a copy of the scenario's
// generator; the facings from a Python model of the atan2 formula.
#include "w13f_common.h"
#include "w12a_typerules.h"

#include "aircraft/aircrafttrackerclass.h"
#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "library/library.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "spawn/spawnmanagerclass.h"

#include <cstdint>

using namespace W13f;

namespace {

World * world = nullptr;

struct Things
{
	HouseTypeClass Country;
	HouseClass House;
	AircraftTypeClass Type;
	UnitTypeClass TankType;
	Plane Jet;
	Vehicle Tank;
	Things()
	{
		House.Type = &Country;
		House.ArrayIndex = 0;
		Tank.Type = &TankType;
		Tank.Owner = &House;
		Jet.Type = &Type;
		Jet.Owner = &House;
	}
	~Things()
	{
		Jet.Destination = nullptr;
		Jet.Type = nullptr;
		Jet.Owner = nullptr;
		Tank.Destination = nullptr;
		Tank.SpawnManager = nullptr;
		Tank.Type = nullptr;
		Tank.Owner = nullptr;
	}
};

void Ready(Things & t)
{
	world->Reset();
	t.Type.AirportBound = false;
	t.Type.Carryall = false;
	t.Type.Spawned = false;
	t.TankType.Spawned = false;
	Place(t.Jet, Centre(5, 5));
	t.Jet.Destination = nullptr;
	Place(t.Tank, Centre(9, 9));
	t.Tank.Destination = nullptr;
	t.Tank.SpawnManager = nullptr;
	t.Tank.NextObject = nullptr;
}

void TestFreeSpot(Things & t)
{
	Ready(t);
	Plane & jet = t.Jet;
	Vehicle & tank = t.Tank;
	CellStruct const six{6, 6};
	Check("free: nobody there", jet.Is_Landing_Spot_Free(six, false));
	// Something standing there.
	Place(tank, Centre(6, 6));
	Check("free: a vehicle on it", !jet.Is_Landing_Spot_Free(six, false));
	tank.InLimbo = true;
	Check("free: one in limbo does not count", jet.Is_Landing_Spot_Free(six, false));
	tank.InLimbo = false;
	tank.IsOnMap = false;
	Check("free: one off the map does not count", jet.Is_Landing_Spot_Free(six, true));
	tank.IsOnMap = true;
	// AirportBound: always.
	t.Type.AirportBound = true;
	Check("free: airport bound", jet.Is_Landing_Spot_Free(six, false));
	t.Type.AirportBound = false;
	// A Carryall heading for the vehicle leaves it out.
	jet.Destination = &tank;
	Check("free: a plain aircraft heading for it still sees it", !jet.Is_Landing_Spot_Free(six, false));
	t.Type.Carryall = true;
	Check("free: a Carryall leaves its unit out", jet.Is_Landing_Spot_Free(six, false));
	t.Type.Carryall = false;
	jet.Destination = nullptr;
	// Heading for the cell.
	Place(tank, Centre(9, 9));
	tank.Destination = &world->At(6, 6);
	Check("free: one heading there", !jet.Is_Landing_Spot_Free(six, false));
	tank.Destination = nullptr;
	// The aircraft itself only with includeSelf.
	Place(jet, Centre(6, 6));
	Check("free: itself left out", jet.Is_Landing_Spot_Free(six, false));
	Check("free: itself counted", !jet.Is_Landing_Spot_Free(six, true));
	Place(jet, Centre(5, 5));
	// Outside the usable area: always.
	Place(tank, Centre(0, 0));
	Check("free: outside the usable area", jet.Is_Landing_Spot_Free(CellStruct{0, 0}, false));
	// A Spawned type and a carrier on the cell: always (before the vehicle
	// standing there is looked at).
	Place(tank, Centre(6, 6));
	world->At(6, 6).FirstObject = &tank;
	t.Type.Spawned = true;
	Check("free: spawned, a plain vehicle there", !jet.Is_Landing_Spot_Free(six, false));
	SpawnManagerClass manager{};
	tank.SpawnManager = &manager;
	Check("free: spawned, a carrier there", jet.Is_Landing_Spot_Free(six, false));
	tank.SpawnManager = nullptr;
	t.TankType.Spawned = true;
	Check("free: spawned, another spawned there", jet.Is_Landing_Spot_Free(six, false));
	t.TankType.Spawned = false;
	t.Type.Spawned = false;
	Check("free: not spawned, a carrier ignored", !jet.Is_Landing_Spot_Free(six, false));
	world->At(6, 6).FirstObject = nullptr;
	// LIBRARY Delta4 (Phobos 0.4): the carrier on a bridge's deck (the
	// cell's bridge list), nobody below: gamemd sees only a vehicle on the
	// cell, from Delta 4 the carrier.
	world->At(6, 6).Flags |= 0x100u;
	world->At(6, 6).AltObject = &tank;
	tank.NextObject = nullptr;
	tank.SpawnManager = &manager;
	t.Type.Spawned = true;
	Library::Clear();
	Check("free: spawned, a carrier on the deck: gamemd, no", !jet.Is_Landing_Spot_Free(six, false));
	Library::Select(Library::Id::Delta4);
	Check("free: spawned, a carrier on the deck: Delta4, yes", jet.Is_Landing_Spot_Free(six, false));
	Library::Clear();
	t.Type.Spawned = false;
	tank.SpawnManager = nullptr;
	world->At(6, 6).AltObject = nullptr;
	world->At(6, 6).Flags = 0;
}

// The cell the ring search tries for `direction` at `radius` around the
// centre cell (cx, cy): the formula of 0x418E20.
CellStruct RingCell(int cx, int cy, int direction, int radius)
{
	int const units = static_cast<int>(static_cast<short>(direction << 13)) - 0x3FFF;
	double const angle = FPU::Chop_Multiply(static_cast<double>(units), -0x1.9222d989f5e57p-14);
	int const y = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(cy), FPU::Chop_Multiply(Math::sin(angle), radius)));
	int const x = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle), radius), static_cast<double>(cx)));
	return CellStruct{static_cast<short>(x), static_cast<short>(y)};
}

void TestLandingSpot(Things & t)
{
	Ready(t);
	Plane & jet = t.Jet;
	std::vector<AbstractClass *> asked;
	AbstractClass * refused = nullptr; // the one cell the zone question refuses (all when null)
	bool refuseAll = false;
	jet.LandZone = [&](AbstractClass * cell) {
		asked.push_back(cell);
		return !refuseAll && cell != refused;
	};
	CellClass * const target = &world->At(7, 7);
	Check("spot: none for none", jet.Good_Landing_Spot(nullptr) == nullptr && asked.empty());
	// Room to land and free: the target.
	Check("spot: the target itself", jet.Good_Landing_Spot(target) == target && asked.size() == 1 && asked[0] == target);
	// Taken: the search (the rules' default range).
	Place(t.Tank, Centre(7, 7));
	asked.clear();
	refused = nullptr;
	Randomizer copy = ScenarioClass::Instance->Random;
	copy.RandomRanged(0, 7); // ring 0: the centre only
	int const start = copy.RandomRanged(0, 7);
	CellStruct expected{7, 7};
	for (int k = 0; k < 8; ++k) {
		CellStruct const cell = RingCell(7, 7, start + k, 1);
		if (cell.X != 7 || cell.Y != 7) {
			expected = cell;
			break;
		}
	}
	AbstractClass * const found = jet.Good_Landing_Spot(target);
	Check("spot taken: a neighbour of the ring", found == MapClass::Instance.GetCellAt(expected)
		&& (expected.X != 7 || expected.Y != 7));
	Check("spot taken: the target, the centre, then it", asked.size() == 3 && asked[0] == target
		&& asked[1] == target && asked[2] == found);
	Check("spot taken: a west or north neighbour (truncation toward zero)",
		expected.X <= 7 && expected.Y <= 7 && expected.X >= 6 && expected.Y >= 6);
	// No room anywhere: the target, after the search.
	asked.clear();
	refuseAll = true;
	Check("spot nowhere: the target", jet.Good_Landing_Spot(target) == target && asked.size() > 3);
	// During the scenario's set-up: no search.
	asked.clear();
	Unsorted::ScenarioInit = 1;
	Check("spot during set-up: the target", jet.Good_Landing_Spot(target) == target && asked.size() == 1);
	Unsorted::ScenarioInit = 0;
	refuseAll = false;
	// No room at the target but free: still searched (the zone is asked
	// for the centre again and refused, then the ring).
	Place(t.Tank, Centre(9, 9));
	asked.clear();
	refused = target;
	AbstractClass * const other = jet.Good_Landing_Spot(target);
	Check("spot refused: another cell", other != target && other != nullptr && asked.size() == 3);
	jet.LandZone = nullptr;
}

struct Stream : ByteStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		if (FailRead-- == 0) {
			return static_cast<long>(0x80004005u);
		}
		return ByteStream::Read(buffer, count, read);
	}
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		if (FailWrite-- == 0) {
			return static_cast<long>(0x80004005u);
		}
		return ByteStream::Write(buffer, count, written);
	}
	int FailRead = 100000;
	int FailWrite = 100000;
};

template<class T>
T * Fake(std::uintptr_t id)
{
	return reinterpret_cast<T *>(id);
}

void TestTrackerStream()
{
	AircraftTrackerClass & tracker = AircraftTrackerClass::Instance;
	tracker.Clear();
	tracker.TrackerVectors[0][0].AddItem(Fake<TechnoClass>(0x2000));
	tracker.TrackerVectors[0][0].AddItem(Fake<TechnoClass>(0x3000));
	tracker.TrackerVectors[19][19].AddItem(Fake<TechnoClass>(0x4000));
	Stream out;
	CheckIs("save: ok", tracker.Save(&out), 0);
	CheckIs("save: 400 counts and 3 ids", static_cast<int>(out.Bytes.size()), 400 * 4 + 3 * 4);
	Check("save: the first list", out.Word(0) == 2 && out.Word(4) == 0x2000 && out.Word(8) == 0x3000 && out.Word(12) == 0);
	Check("save: the last list", out.Word(out.Bytes.size() - 8) == 1 && out.Word(out.Bytes.size() - 4) == 0x4000);
	// A failed write answers at once.
	Stream broken;
	broken.FailWrite = 1;
	CheckIs("save: a failed write", tracker.Save(&broken), static_cast<long>(0x80004005u));
	CheckIs("save: stopped there", static_cast<int>(broken.Bytes.size()), 4);

	tracker.Clear();
	ClearSwizzles();
	out.Position = 0;
	CheckIs("load: ok", tracker.Load(&out), 0);
	// Each id read is handed to the swizzle manager, which clears the
	// pointer until the object is known again.
	SwizzleManagerClass & swizzles = SwizzleManagerClass::Instance;
	Check("load: the lists", tracker.TrackerVectors[0][0].Count == 2 && tracker.TrackerVectors[19][19].Count == 1
		&& tracker.TrackerVectors[0][0].Items[0] == nullptr && tracker.TrackerVectors[19][19].Items[0] == nullptr);
	CheckIs("load: three swizzle requests", swizzles.Swizzles_Old.Count, 3);
	if (swizzles.Swizzles_Old.Count == 3) {
		Check("load: the ids and where they go",
			swizzles.Swizzles_Old.Items[0].ID == 0x2000
			&& swizzles.Swizzles_Old.Items[0].Pointer == &tracker.TrackerVectors[0][0].Items[0]
			&& swizzles.Swizzles_Old.Items[1].ID == 0x3000
			&& swizzles.Swizzles_Old.Items[1].Pointer == &tracker.TrackerVectors[0][0].Items[1]
			&& swizzles.Swizzles_Old.Items[2].ID == 0x4000
			&& swizzles.Swizzles_Old.Items[2].Pointer == &tracker.TrackerVectors[19][19].Items[0]);
	}
	// Quirk: a list that held something already has its first items
	// swizzled, not the ones appended (these keep their raw ids).
	ClearSwizzles();
	tracker.TrackerVectors[0][0].Items[0] = Fake<TechnoClass>(0x5000);
	tracker.TrackerVectors[0][0].Items[1] = Fake<TechnoClass>(0x6000);
	tracker.TrackerVectors[19][19].Items[0] = Fake<TechnoClass>(0x7000);
	out.Position = 0;
	CheckIs("load again: ok", tracker.Load(&out), 0);
	Check("load again: appended", tracker.TrackerVectors[0][0].Count == 4
		&& tracker.TrackerVectors[0][0].Items[2] == Fake<TechnoClass>(0x2000)
		&& tracker.TrackerVectors[0][0].Items[3] == Fake<TechnoClass>(0x3000)
		&& tracker.TrackerVectors[19][19].Items[1] == Fake<TechnoClass>(0x4000));
	CheckIs("load again: three requests", swizzles.Swizzles_Old.Count, 3);
	if (swizzles.Swizzles_Old.Count == 3) {
		Check("load again: the first items asked for",
			swizzles.Swizzles_Old.Items[0].ID == 0x5000
			&& swizzles.Swizzles_Old.Items[0].Pointer == &tracker.TrackerVectors[0][0].Items[0]
			&& swizzles.Swizzles_Old.Items[1].ID == 0x6000
			&& swizzles.Swizzles_Old.Items[2].ID == 0x7000);
	}
	// A failed read answers at once.
	tracker.Clear();
	ClearSwizzles();
	out.Position = 0;
	Stream in;
	in.Bytes = out.Bytes;
	in.FailRead = 2; // the count, the first id, then the failure
	CheckIs("load: a failed read", tracker.Load(&in), static_cast<long>(0x80004005u));
	Check("load: one id kept, none swizzled", tracker.TrackerVectors[0][0].Count == 1
		&& tracker.TrackerVectors[0][0].Items[0] == Fake<TechnoClass>(0x2000) && swizzles.Swizzles_Old.Count == 0);
	tracker.Clear();
	ClearSwizzles();
}

void TestPitch()
{
	DirStruct facing{0x1234, 0x5678};
	Vector3D<double> level{1.0, 0.0, 0.0};
	Check("pitch: level", AircraftClass::Pitch_Facing(&facing, level) == &facing && facing.Raw == 0x3FFF
		&& facing.Padding == 0x5678);
	Vector3D<double> up{0.0, 0.0, 1.0};
	AircraftClass::Pitch_Facing(&facing, up);
	CheckIs("pitch: straight up", facing.Raw, 0);
	Vector3D<double> down{0.0, 0.0, -1.0};
	AircraftClass::Pitch_Facing(&facing, down);
	CheckIs("pitch: straight down", facing.Raw, 0x7FFF);
	// 45 degrees: the ratio 1 falls on entry 40 of the atan table (no
	// interpolation), atan 0.77354 rather than pi/4; the Python model of
	// that lookup gives 8315.42 and 24451.58, truncated (libm's atan would
	// give 0x1FFF and 0x5FFF).
	Vector3D<double> climb{3.0, 4.0, 5.0};
	AircraftClass::Pitch_Facing(&facing, climb);
	CheckIs("pitch: 45 degrees up", facing.Raw, 8315);
	Vector3D<double> dive{3.0, 4.0, -5.0};
	AircraftClass::Pitch_Facing(&facing, dive);
	CheckIs("pitch: 45 degrees down", facing.Raw, 24451);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World w;
	world = &w;
	static Things things;
	TestFreeSpot(things);
	TestLandingSpot(things);
	TestTrackerStream();
	TestPitch();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
