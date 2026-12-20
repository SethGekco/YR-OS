// VERIFIES 0x41A160
// VERIFIES 0x416AF0
// VERIFIES 0x415C60
// VERIFIES 0x415960
// VERIFIES 0x41B110
// VERIFIES 0x41AF80
// VERIFIES 0x4197C0
// VERIFIES 0x41A940
// What an aircraft puts down and where it goes for it (wave 13a): the
// spot near a dock, a Carryall's cargo set down, a paratrooper's jump and
// the overfly mission, the [Aircraft] section, and where an aircraft
// fires from, on the wave 10a ground. Expected values by hand from the
// disassembly. Where the answer is a cell the map's search
// (MapClass::NearByLocation, CellClass::FindInfantrySubposition, the
// converted callees) picks, the test asks the map the same question and
// expects that cell; the cells of rings and drop points come from a model
// of the formula (the runtime's sin and cos, the same rounding) written
// out below. AircraftClass is concrete since wave 21a: ReadINI makes the
// aircraft, which cannot be put down (Game::IsActive is off, so
// ObjectClass::Unlimbo refuses) and is deleted again.
#include "w13f_common.h"
#include "w12a_typerules.h"
#include "w24l_standinlocomotor.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "game/globals.h"
#include "mission/missioncontrolclass.h"
#include "housetype/housetypeclass.h"
#include "library/library.h"
#include "ini/cciniclass.h"
#include "platform/com.h"
#include "runtime/gamenew.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "team/teamclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>
#include <string>
#include <vector>

using namespace W13f;

namespace {

World * world = nullptr;

// An aircraft whose weapon range the test sets.
struct Shooter : Plane
{
	int GetWeaponRange(int weaponIndex) const override
	{
		LastRangeWeapon = weaponIndex;
		return Range;
	}
	int Range = 0;
	mutable int LastRangeWeapon = -1;
};

// A passenger that records its parachute, its sight and its being
// forgotten.
struct Trooper : Passenger
{
	bool SpawnParachuted(CoordStruct const & coords) override
	{
		++Chutes;
		LastChute = coords;
		return ChuteResult;
	}
	void Undiscover() override { ++Undiscovers; }
	void UpdateSight(bool outerRingsOnly, bool unused, bool forHouse, HouseClass * house, int range) override
	{
		++SightsGiven;
		LastSightArgs = (outerRingsOnly ? 1 : 0) + (unused ? 2 : 0) + (forHouse ? 4 : 0) + (house != nullptr ? 8 : 0) + range * 16;
	}
	void vt_entry_48C(bool outerRingsOnly, bool unused, bool forHouse, HouseClass * house) override
	{
		++SightsTaken;
		LastTakeArgs = (outerRingsOnly ? 1 : 0) + (unused ? 2 : 0) + (forHouse ? 4 : 0) + (house != nullptr ? 8 : 0);
	}
	int Chutes = 0;
	CoordStruct LastChute{};
	bool ChuteResult = true;
	int Undiscovers = 0;
	int SightsGiven = 0;
	int LastSightArgs = -1;
	int SightsTaken = 0;
	int LastTakeArgs = -1;
};

// A locomotor whose deletion is counted.
int locomotorsGone = 0;
int locomotorsMade = 0;
struct Counted : FakeLocomotion
{
	~Counted() override { ++locomotorsGone; }
};

ClassID const CargoLocomotor{0x13A0F0C1u, 0x1111, 0x2222, {1, 2, 3, 4, 5, 6, 7, 8}};

long MakeCounted(ClassID const & interfaceId, void ** out)
{
	Counted * const made = new Counted;
	++locomotorsMade;
	long const result = made->QueryInterface(interfaceId, out);
	if (static_cast<int>(result) < 0) {
		delete made;
	}
	return result;
}

struct Things
{
	HouseTypeClass Country;
	HouseClass House;
	HouseClass Enemy;
	AircraftTypeClass Type;
	UnitTypeClass TrooperType;
	Shooter Jet;
	Trooper Cargo;
	Things()
	{
		House.Type = &Country;
		Enemy.Type = &Country;
		House.ArrayIndex = 0;
		Enemy.ArrayIndex = 1;
		Jet.Type = &Type;
		Jet.Owner = &House;
		Cargo.Type = &TrooperType;
		Cargo.Owner = &House;
		TrooperType.Locomotor = CargoLocomotor;
	}
	~Things()
	{
		Jet.Target = nullptr;
		Jet.Destination = nullptr;
		Jet.Passengers.FirstPassenger = nullptr;
		Jet.Passengers.NumPassengers = 0;
		Jet.Type = nullptr;
		Jet.Owner = nullptr;
		Cargo.Locomotor = nullptr;
		Cargo.NextObject = nullptr;
		Cargo.Type = nullptr;
		Cargo.Owner = nullptr;
	}
};

void Ready(Things & t)
{
	world->Reset();
	Place(t.Jet, Centre(5, 5));
	t.Jet.Target = nullptr;
	t.Jet.Destination = nullptr;
	t.Jet.DestinationsSet = 0;
	t.Jet.LastDestinationSet = nullptr;
	t.Jet.FirstLinkSends.clear();
	t.Jet.Passengers.FirstPassenger = nullptr;
	t.Jet.Passengers.NumPassengers = 0;
	t.Jet.Ammo = 0;
	t.Jet.Team = nullptr;
	t.Jet.Spawned = false;
	t.Jet.LastRangeWeapon = -1;
	t.Type.Dock.Clear();
	t.House.Buildings.Clear();
	t.Cargo.InLimbo = true;
	t.Cargo.IsOnMap = false;
	t.Cargo.NextObject = nullptr;
}

CellClass * CellUnder(ObjectClass const & object)
{
	return &world->At(object.Location.X / 256, object.Location.Y / 256);
}

// The cell the map's search answers for the dock-spot question at `cell`
// (ground speed, the zone of `cell`, `size` by `size`), asked again.
CellClass * MapAnswer(CellStruct const & cell, int size)
{
	int const zone = MapClass::Instance.GetMovementZoneType(cell, static_cast<MovementZone>(0), false);
	CellStruct found;
	MapClass::Instance.NearByLocation(found, cell, 0, zone, static_cast<MovementZone>(0), false, size, size, false, false,
		false, true, CellStruct{0, 0}, false, false);
	return MapClass::Instance.GetCellAt(found);
}

bool IsNone(CellClass const * cell)
{
	return cell == MapClass::Instance.GetCellAt(CellStruct{0, 0});
}

void TestDockSpot(Things & t)
{
	Ready(t);
	Shooter & jet = t.Jet;
	// Nobody else, no docks: the cell under the aircraft.
	{
		AircraftClass * items[1] = {&jet};
		LentArray<AircraftClass *> lent(AircraftClass::Array, items, 1);
		Check("dock spot: alone, the cell under it", jet.Nearby_Dock_Spot() == CellUnder(jet));
	}
	// Another aircraft of the house: near it (1 by 1); one of another
	// house, one in limbo and itself are left out.
	Plane other;
	other.Type = &t.Type;
	other.Owner = &t.House;
	Place(other, Centre(8, 8));
	Plane foreign;
	foreign.Type = &t.Type;
	foreign.Owner = &t.Enemy;
	Place(foreign, Centre(6, 6));
	Plane limbo;
	limbo.Type = &t.Type;
	limbo.Owner = &t.House;
	Place(limbo, Centre(6, 7));
	limbo.InLimbo = true;
	CellClass * const nearOther = MapAnswer(CellStruct{8, 8}, 1);
	{
		AircraftClass * items[4] = {&foreign, &jet, &limbo, nullptr};
		LentArray<AircraftClass *> lent(AircraftClass::Array, items, 4);
		Check("dock spot: only the others left out", jet.Nearby_Dock_Spot() == CellUnder(jet));
	}
	{
		AircraftClass * items[4] = {&foreign, &jet, &limbo, &other};
		LentArray<AircraftClass *> lent(AircraftClass::Array, items, 4);
		Check("dock spot: the map finds a cell by the other one", !IsNone(nearOther));
		Check("dock spot: by the other aircraft of the house", jet.Nearby_Dock_Spot() == nearOther);
		// Docks the type knows, but no building of the house: the same.
		BuildingTypeClass padType;
		t.Type.Dock.AddItem(&padType);
		Check("dock spot: docks but no buildings", jet.Nearby_Dock_Spot() == nearOther);
		// A dock of the first type far off and another type's nearer: the
		// first counts at a quarter of its distance. Each building's own
		// coordinates and cell are what the converted bodies answer.
		BuildingTypeClass otherDock;
		t.Type.Dock.AddItem(&otherDock);
		FakeBuilding far;
		far.Type = &padType;
		Place(far, Centre(9, 9));
		far.Owner = &t.House;
		FakeBuilding near;
		near.Type = &otherDock;
		Place(near, Centre(7, 6));
		near.Owner = &t.House;
		FakeBuilding gone;
		gone.Type = &padType;
		Place(gone, Centre(6, 5));
		gone.InLimbo = true;
		t.House.Buildings.AddItem(nullptr);
		t.House.Buildings.AddItem(&gone);
		t.House.Buildings.AddItem(&near);
		t.House.Buildings.AddItem(&far);
		CoordStruct here;
		jet.GetCoords(&here);
		CoordStruct farAt;
		far.GetCoords(&farAt);
		CoordStruct nearAt;
		near.GetCoords(&nearAt);
		int const farDistance = Math::Length(Vector3D<int>{here.X - farAt.X, here.Y - farAt.Y, here.Z - farAt.Z}) / 4;
		int const nearDistance = Math::Length(Vector3D<int>{here.X - nearAt.X, here.Y - nearAt.Y, here.Z - nearAt.Z});
		Check("dock spot: the setting (the first type's quarter is nearer, over a cell)", farDistance < nearDistance
			&& farDistance >= 0x100);
		CellStruct farCell;
		far.GetMapCoords(&farCell);
		CellClass * const byFar = MapAnswer(farCell, 3);
		Check("dock spot: the map finds a cell by the dock", !IsNone(byFar));
		Check("dock spot: by the first type's dock (3 by 3)", jet.Nearby_Dock_Spot() == byFar);
		// Within a cell of the chosen dock: a cell by the aircraft itself.
		Place(far, Centre(5, 6));
		far.GetCoords(&farAt);
		int const close = Math::Length(Vector3D<int>{here.X - farAt.X, here.Y - farAt.Y, here.Z - farAt.Z}) / 4;
		Check("dock spot: the setting (within a cell)", close < 0x100);
		CellStruct own;
		jet.GetMapCoords(&own);
		Check("dock spot: within a cell, by the aircraft", jet.Nearby_Dock_Spot() == MapAnswer(own, 1));
		t.House.Buildings.Clear();
		t.Type.Dock.Clear();
	}
}

void TestDropOff(Things & t)
{
	Ready(t);
	Shooter & jet = t.Jet;
	Trooper & cargo = t.Cargo;
	Platform_RegisterComClass(CargoLocomotor, MakeCounted);
	Counted * const old = new Counted;
	old->AddRef();
	cargo.Locomotor = old;
	cargo.LastSightRange = 5;
	cargo.IsOnCarryall = true;
	cargo.UnlimboResult = true;
	jet.Passengers.AddPassenger(&cargo);
	TechnoClass * links[1] = {&cargo};
	TechnoClass ** const savedLinks = jet.RadioLinks.Items;
	int const savedCapacity = jet.RadioLinks.Capacity;
	jet.RadioLinks.Items = links;
	jet.RadioLinks.Capacity = 1;
	int const gone = locomotorsGone;
	int const made = locomotorsMade;
	CellStruct expected;
	jet.NearbyLocation(&expected, nullptr); // the same question, asked first
	jet.Drop_Off_Cargo();
	Check("drop off: unloaded", jet.Passengers.NumPassengers == 0 && jet.Passengers.FirstPassenger == nullptr);
	Check("drop off: the old locomotor released (deleted)", locomotorsGone == gone + 1);
	// (The old one is freed before the new one is made: the new one may
	// take its memory, so the count tells them apart, not the address.)
	Check("drop off: a new one of the type's class, linked", locomotorsMade == made + 1 && cargo.Locomotor != nullptr
		&& LocomotionClass::Of(cargo.Locomotor)->LinkedTo == &cargo && LocomotionClass::Of(cargo.Locomotor)->RefCount == 1);
	Check("drop off: unlimboed on the ground under the aircraft, facing north", cargo.Unlimbos == 1
		&& cargo.LastUnlimboCoords.X == jet.Location.X && cargo.LastUnlimboCoords.Y == jet.Location.Y
		&& cargo.LastUnlimboCoords.Z == MapClass::Instance.GetZPos(jet.Location)
		&& cargo.LastUnlimboFacing == static_cast<DirType>(0) && !cargo.OnBridge);
	Check("drop off: off the Carryall, its sight taken back and given anew", !cargo.IsOnCarryall
		&& cargo.SightsTaken == 1 && cargo.LastTakeArgs == 0 && cargo.SightsGiven == 1 && cargo.LastSightArgs == 0);
	Check("drop off: the contact ended", jet.FirstLinkSends.size() == 2
		&& jet.FirstLinkSends[0] == RadioCommand::RequestUntether && jet.FirstLinkSends[1] == RadioCommand::NotifyUnlink);
	if (expected.X == 0 && expected.Y == 0) {
		Check("drop off: no nearby cell, no destination", jet.DestinationsSet == 1 && jet.LastDestinationSet == nullptr);
	} else {
		Check("drop off: heads for the nearby cell", jet.DestinationsSet == 1
			&& jet.LastDestinationSet == MapClass::Instance.GetCellAt(expected));
	}
	// Unlimbo fails: back on board, the new locomotor kept; nobody told.
	cargo.Locomotor->Release();
	cargo.Locomotor = nullptr;
	if constexpr (Fixes::Enabled) {
		// FIX AircraftCargoNoLocomotor: a cargo without one: no release.
	} else {
		// The executable raises E_POINTER for a cargo without one.
		Counted * const again = new Counted;
		again->AddRef();
		cargo.Locomotor = again;
	}
	cargo.UnlimboResult = false;
	cargo.Unlimbos = 0;
	jet.FirstLinkSends.clear();
	jet.DestinationsSet = 0;
	jet.Passengers.AddPassenger(&cargo);
	jet.Drop_Off_Cargo();
	Check("drop off failed: back on board", jet.Passengers.NumPassengers == 1 && jet.Passengers.FirstPassenger == &cargo
		&& cargo.Unlimbos == 1 && cargo.Locomotor != nullptr && jet.FirstLinkSends.empty() && jet.DestinationsSet == 0);
	jet.Passengers.RemoveFirstPassenger();
	cargo.Locomotor->Release();
	cargo.Locomotor = nullptr;
	cargo.UnlimboResult = true;
	// FIX AircraftCargoNone: no passenger: nothing (the executable writes
	// through the null passenger).
	if constexpr (Fixes::Enabled) {
		jet.Drop_Off_Cargo();
		Check("drop off: nobody aboard, nothing", jet.DestinationsSet == 0 && jet.FirstLinkSends.empty());
	}
	jet.RadioLinks.Items = savedLinks;
	jet.RadioLinks.Capacity = savedCapacity;
	Platform_ClearComClasses();
}

// The drop point of a paratrooper: half a cell to the side of `raw`, the
// formula of 0x415C60.
CoordStruct DropPoint(CoordStruct const & from, unsigned short raw, int ammoLeft)
{
	unsigned short const side = (ammoLeft & 1) != 0 ? static_cast<unsigned short>(raw - 0x3FFF)
		: static_cast<unsigned short>(raw + 0x3FFF);
	int const units = static_cast<int>(static_cast<short>(side)) - 0x3FFF;
	double const angle = FPU::Chop_Multiply(static_cast<double>(units), -0x1.9222d989f5e57p-14);
	int const y = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(from.Y), FPU::Chop_Multiply(Math::sin(angle), 128.0)));
	int const x = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle), 128.0), static_cast<double>(from.X)));
	return CoordStruct{x, y, from.Z};
}

void TestParatrooper(Things & t)
{
	Ready(t);
	Shooter & jet = t.Jet;
	Trooper & trooper = t.Cargo;
	jet.Location.Z = 900;
	jet.PrimaryFacing.SetCurrent(Dir(0x4000));
	jet.Ammo = 3;
	jet.NumParadropsLeft = 1;
	jet.Passengers.AddPassenger(&trooper);
	trooper.Answers = {0};
	trooper.Asked.clear();
	trooper.Chutes = 0;
	trooper.ChuteResult = true;
	Unsorted::CurrentFrame = 777;
	// Ammo 2 after the drop: even, the facing a quarter turn on.
	CoordStruct const point = DropPoint(jet.Location, 0x4000, 2);
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{point.X, point.Y});
	CoordStruct spot;
	// The same question, asked first; the point lies at the cell's centre
	// sub-position, which draws a random order: the draw is taken back.
	Randomizer const draws = ScenarioClass::Instance->Random;
	cell->FindInfantrySubposition(&spot, point, false, false, false);
	ScenarioClass::Instance->Random = draws;
	Check("paratrooper: the model's point is half a cell off", (point.X - jet.Location.X) * (point.X - jet.Location.X)
		+ (point.Y - jet.Location.Y) * (point.Y - jet.Location.Y) >= 120 * 120);
	jet.Drop_Paratrooper();
	Check("paratrooper: one ammunition fewer", jet.Ammo == 2);
	Check("paratrooper: the cell asked about", trooper.Asked.size() == 1 && trooper.Asked[0] == cell
		&& trooper.LastFacing == -1 && trooper.LastLevel == -1 && trooper.LastSource == nullptr && trooper.LastAlt);
	Check("paratrooper: by parachute at the free spot, at the aircraft's height", trooper.Chutes == 1
		&& trooper.LastChute.X == spot.X && trooper.LastChute.Y == spot.Y && trooper.LastChute.Z == 900);
	Check("paratrooper: out of the aircraft", jet.Passengers.NumPassengers == 0);
	Check("paratrooper: its last cell is the spot's", trooper.LastMapCoords.X == spot.X / 256
		&& trooper.LastMapCoords.Y == spot.Y / 256);
	Check("paratrooper: five paradrops again, the rearm timer started", jet.NumParadropsLeft == 5
		&& jet.RearmTimer.StartTime == 777 && jet.RearmTimer.TimeLeft == 0);
	// The other side with odd ammunition.
	jet.Ammo = 2;
	jet.Passengers.AddPassenger(&trooper);
	trooper.Asked.clear();
	CoordStruct const other = DropPoint(jet.Location, 0x4000, 1);
	jet.Drop_Paratrooper();
	Check("paratrooper: odd ammunition, the other side", trooper.Asked.size() == 1
		&& trooper.Asked[0] == MapClass::Instance.GetTargetCell(Point2D{other.X, other.Y})
		&& (other.X != point.X || other.Y != point.Y));
	// The cell taken: back on board, forgotten, the ammunition as it was.
	jet.Ammo = 3;
	jet.NumParadropsLeft = 1;
	jet.Passengers.AddPassenger(&trooper);
	trooper.Answers = {1};
	trooper.Asked.clear();
	int const chutes = trooper.Chutes;
	jet.Drop_Paratrooper();
	Check("paratrooper refused: back on board", jet.Passengers.NumPassengers == 1 && trooper.Chutes == chutes
		&& trooper.Undiscovers == 1 && jet.Ammo == 3 && jet.NumParadropsLeft == 1);
	// The parachute fails: the same.
	trooper.Answers = {0};
	trooper.Asked.clear();
	trooper.ChuteResult = false;
	jet.Drop_Paratrooper();
	Check("paratrooper: no parachute, back on board", jet.Passengers.NumPassengers == 1
		&& trooper.Chutes == chutes + 1 && trooper.Undiscovers == 2 && jet.Ammo == 3);
	trooper.ChuteResult = true;
	jet.Passengers.RemoveFirstPassenger();
	// Nobody aboard: nothing, not even the ammunition.
	jet.Drop_Paratrooper();
	Check("paratrooper: nobody aboard", jet.Ammo == 3);

	// LIBRARY Delta6 ParadropMission=, AIParadropMission= (Phobos 0.5): a
	// vehicle out under its parachute is given a mission (gamemd and
	// Delta 5: none, the infantry's own SpawnParachuted gives one).
	auto drop = [&]() {
		jet.Ammo = 3;
		jet.Passengers.AddPassenger(&trooper);
		trooper.Answers = {0};
		trooper.Asked.clear();
		trooper.QueuedMission = Mission::None;
		jet.Drop_Paratrooper();
		return trooper.QueuedMission;
	};
	CCINIClass ini;
	std::strcpy(t.TrooperType.ID, "W13FPARA");
	auto choose = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&ini);
		Library::Read_Techno_Type(&t.TrooperType, &ini);
	};
	t.House.IsHumanPlayer = false;
	choose(Library::Id::Delta5);
	Check("delta5, paratrooper: an AI's vehicle, no mission", drop() == Mission::None);
	choose(Library::Id::Delta6);
	Check("delta6, paratrooper: an AI's vehicle hunts", drop() == Mission::Hunt);
	t.House.IsHumanPlayer = true;
	Check("delta6, paratrooper: a player's guards", drop() == Mission::Guard);
	ini.WriteString("General", "ParadropMission", "Area Guard");
	ini.WriteString("W13FPARA", "AIParadropMission", "Sticky");
	ini.WriteString("W13FPARA", "ParadropMission", "NoSuchMission");
	choose(Library::Id::Delta6);
	Check("delta6, paratrooper: [General] ParadropMission=Area Guard (the type's not a mission)",
		drop() == Mission::Area_Guard);
	t.House.IsHumanPlayer = false;
	Check("delta6, paratrooper: the type's AIParadropMission=Sticky", drop() == Mission::Sticky);
	Library::Clear();
	jet.Passengers.RemoveFirstPassenger();
	trooper.QueuedMission = Mission::None;
	t.TrooperType.ID[0] = '\0';
}

void TestOverfly(Things & t)
{
	Ready(t);
	Shooter & jet = t.Jet;
	Trooper & trooper = t.Cargo;
	// No target: Retreat.
	int targets = jet.TargetsSet;
	jet.QueuedMission = Mission::None;
	CheckIs("overfly: 5", jet.Mission_ParaDropOverfly(), 5);
	Check("overfly without target: target and destination dropped, Retreat", !jet.IsLocked
		&& jet.TargetsSet == targets + 1 && jet.LastTargetSet == nullptr && jet.DestinationsSet == 1
		&& jet.LastDestinationSet == nullptr && jet.QueuedMission == Mission::Retreat);
	// A target but nobody aboard: the same.
	jet.Target = &world->At(6, 6);
	jet.QueuedMission = Mission::None;
	jet.Mission_ParaDropOverfly();
	Check("overfly without passengers: Retreat", jet.QueuedMission == Mission::Retreat && jet.Target == nullptr);
	// A count without a list: the list (+0x118) is asked, not the count
	// (+0x114): Retreat too (12-09: the conversion had asked the count).
	jet.Target = &world->At(6, 5);
	jet.Passengers.NumPassengers = 1;
	jet.QueuedMission = Mission::None;
	jet.Mission_ParaDropOverfly();
	Check("overfly with a count but no list: Retreat", jet.QueuedMission == Mission::Retreat && jet.Target == nullptr
		&& !jet.IsLocked);
	jet.Passengers.NumPassengers = 0;
	// Far from the target with paradrops left: approach again.
	jet.Passengers.AddPassenger(&trooper);
	jet.Target = &world->At(12, 12); // (7 cells off in X and Y) beyond the default 0x400
	jet.NumParadropsLeft = 2;
	jet.QueuedMission = Mission::None;
	targets = jet.TargetsSet;
	jet.Mission_ParaDropOverfly();
	Check("overfly far: approach again", jet.QueuedMission == Mission::ParadropApproach && !jet.IsLocked
		&& jet.TargetsSet == targets && jet.Target == &world->At(12, 12));
	jet.NumParadropsLeft = 0;
	jet.QueuedMission = Mission::None;
	jet.Mission_ParaDropOverfly();
	Check("overfly far, none left: Retreat", jet.QueuedMission == Mission::Retreat && jet.Target == nullptr);
	// Over the target: a jump, locked.
	jet.Target = &world->At(6, 5);
	jet.Ammo = 3;
	jet.QueuedMission = Mission::None;
	trooper.Answers = {0};
	trooper.Asked.clear();
	trooper.ChuteResult = true;
	jet.Mission_ParaDropOverfly();
	Check("overfly near: one jumps, locked", jet.IsLocked && jet.Ammo == 2 && jet.Passengers.NumPassengers == 0
		&& jet.QueuedMission == Mission::None);
	// Outside the usable area: locked, nobody jumps.
	jet.Passengers.AddPassenger(&trooper);
	Place(jet, Centre(0, 0));
	jet.Target = &world->At(1, 0);
	trooper.Asked.clear();
	jet.Mission_ParaDropOverfly();
	Check("overfly outside the usable area: nobody jumps", jet.IsLocked && trooper.Asked.empty()
		&& jet.Passengers.NumPassengers == 1);
	jet.Passengers.RemoveFirstPassenger();
	jet.Target = nullptr;
	jet.IsLocked = false;
}

// FootClass's area guard (0x4D6AA0, converted in wave 13b; pinned in
// w13l_footguard_test) as the aircraft reaches it: away from its target it
// archives the cell under it, asks for an idle action (slot 286, counted by
// the fake) and answers Rate x 900 twice (an aircraft) plus 1 to 5. Its
// guard range is TechnoClass's (slot 199, 0x707E60, converted in wave
// 13b): with no GuardRange on the type, twice the longer weapon range, so
// the double's 0x180 makes 0x300. (The test's type does not
// CanPassiveAquire, so no target is looked for.)
int FootGuardAnswer(double rate)
{
	Randomizer copy = ScenarioClass::Instance->Random;
	int const delay = FPU::Ftol(FPU::Chop_Multiply(rate, 900.0)) * 2;
	return delay + copy.RandomRanged(1, 5);
}

void TestAreaGuard(Things & t)
{
	Ready(t);
	Shooter & jet = t.Jet;
	// Only whether the aircraft has a team is read: storage of a team's
	// size stands for one (no team constructed, nothing registered).
	alignas(TeamClass) static unsigned char teamBytes[sizeof(TeamClass)];
	TeamClass * const team = reinterpret_cast<TeamClass *>(teamBytes);
	jet.Range = 0x180; // the guard range (mode 1): 0x180 x 2 = 0x300
	jet.CurrentMission = Mission::Area_Guard;
	jet.QueuedMission = Mission::None;
	jet.ArchiveTarget = nullptr;
	jet.TargetingTimer = CDTimerClass{};
	MissionControlClass & control = MissionControlClass::Array[static_cast<int>(Mission::Area_Guard)];
	double const savedRate = control.Rate;
	control.Rate = 0.25; // 225 frames
	int const idleUpdates = jet.IdleActionUpdates;
	CellClass * const under = CellUnder(jet);
	t.Type.FlightLevel = 1500;
	// (The fake's height, slot 114, is its Height field.)
	// At its flight level: idle, 1; in a team: not even that.
	jet.Height = 1500;
	int idles = jet.EnterIdles;
	CheckIs("guard at flight level: 1", jet.Mission_AreaGuard(), 1);
	Check("guard at flight level: idle", jet.EnterIdles == idles + 1 && !jet.LastEnterIdleInitial
		&& jet.LastEnterIdleUnused && jet.IdleActionUpdates == idleUpdates && jet.ArchiveTarget == nullptr);
	jet.Team = team;
	CheckIs("guard at flight level in a team: 1", jet.Mission_AreaGuard(), 1);
	Check("guard at flight level in a team: not idle", jet.EnterIdles == idles + 1);
	jet.Team = nullptr;
	// The type's -1: [General] FlightLevel.
	t.Type.FlightLevel = -1;
	jet.Height = RulesClass::Instance->FlightLevel;
	jet.Mission_AreaGuard();
	Check("guard at the general flight level: idle", jet.EnterIdles == idles + 2
		&& jet.IdleActionUpdates == idleUpdates);
	t.Type.FlightLevel = 1500;
	// Lower, unarmed, no target: the foot's area guard answers.
	jet.Height = 200;
	int expected = FootGuardAnswer(control.Rate);
	CheckIs("guard below: the foot's answer", jet.Mission_AreaGuard(), expected);
	Check("guard below: the foot's guard ran (its cell archived, an idle action), not idle",
		jet.ArchiveTarget == under && jet.IdleActionUpdates == idleUpdates + 1 && jet.EnterIdles == idles + 2);
	// Armed and out of ammunition: idle, then on to the foot's.
	WeaponTypeClass gun;
	BulletTypeClass shell;
	gun.Projectile = &shell;
	t.Type.Weapon[0].WeaponType = &gun;
	jet.Ammo = 0;
	expected = FootGuardAnswer(control.Rate);
	CheckIs("guard armed, empty: the foot's answer", jet.Mission_AreaGuard(), expected);
	Check("guard armed, empty: idle first, the foot's guard ran", jet.EnterIdles == idles + 3
		&& jet.IdleActionUpdates == idleUpdates + 2);
	// With ammunition: not idle.
	jet.Ammo = 2;
	jet.Mission_AreaGuard();
	Check("guard armed with ammunition: not idle", jet.EnterIdles == idles + 3
		&& jet.IdleActionUpdates == idleUpdates + 3);
	jet.Ammo = 0;
	// In radio contact: not idle.
	TechnoClass * links[1] = {&t.Cargo};
	TechnoClass ** const savedLinks = jet.RadioLinks.Items;
	int const savedCapacity = jet.RadioLinks.Capacity;
	jet.RadioLinks.Items = links;
	jet.RadioLinks.Capacity = 1;
	jet.Mission_AreaGuard();
	Check("guard armed, empty, linked: not idle", jet.EnterIdles == idles + 3
		&& jet.IdleActionUpdates == idleUpdates + 4);
	jet.RadioLinks.Items = savedLinks;
	jet.RadioLinks.Capacity = savedCapacity;
	// With a target: Attack queued, 1, the foot's not asked (idle first
	// when armed and empty).
	jet.Target = &world->At(7, 7);
	jet.QueuedMission = Mission::None;
	CheckIs("guard with a target: 1", jet.Mission_AreaGuard(), 1);
	Check("guard with a target: Attack, idle first", jet.QueuedMission == Mission::Attack
		&& jet.IdleActionUpdates == idleUpdates + 4 && jet.EnterIdles == idles + 4);
	t.Type.Weapon[0].WeaponType = nullptr;
	jet.Target = nullptr;
	jet.ArchiveTarget = nullptr;
	jet.TargetingTimer = CDTimerClass{};
	jet.QueuedMission = Mission::None;
	jet.CurrentMission = Mission::None;
	jet.Height = 0;
	jet.Range = 0;
	t.Type.FlightLevel = 0;
	control.Rate = savedRate;
}

std::string Read(INIClass & ini, char const * section, char const * key)
{
	char buffer[0x200] = {};
	ini.ReadString(section, key, "", buffer, sizeof(buffer));
	return buffer;
}

void TestIni(Things & t)
{
	Ready(t);
	Shooter & jet = t.Jet;
	std::strcpy(t.House.PlainName, "Americans");
	std::strcpy(t.Type.ID, "ORCA");
	t.Type.Strength = 200;
	jet.Health = 100;
	jet.Location = CoordStruct{5 * 256 + 10, 6 * 256 + 200, 0};
	jet.PrimaryFacing.SetCurrent(Dir(0x4000));
	jet.CurrentMission = Mission::Guard;
	jet.Group = 2;
	jet.RecruitableA = false;
	jet.RecruitableB = true;
	Plane limbo;
	limbo.Type = &t.Type;
	limbo.Owner = &t.House;
	Place(limbo, Centre(3, 3));
	limbo.InLimbo = true;
	Plane dead;
	dead.Type = &t.Type;
	dead.Owner = &t.House;
	Place(dead, Centre(3, 3));
	dead.IsAlive = false;
	{
		AircraftClass * items[4] = {&limbo, nullptr, &dead, &jet};
		LentArray<AircraftClass *> lent(AircraftClass::Array, items, 4);
		CCINIClass ini;
		ini.WriteString("Aircraft", "7", "stale");
		AircraftClass::WriteINI(&ini);
		CheckIs("write: one line", ini.GetKeyCount("Aircraft"), 1);
		Check("write: the old section went", Read(ini, "Aircraft", "7").empty());
		// Health 100 of 200: 128; cell (5, 6); facing 0x4000: 64.
		Check("write: the line", Read(ini, "Aircraft", "3") == "Americans,ORCA,128,5,6,64,Guard,None,0,2,0,1");
	}
	// Read: the first line's aircraft is made and deleted again (it cannot
	// be put down); lines with unknown houses or types, or empty, are
	// skipped before the making. The type needs an index so the house can
	// count the aircraft (HouseClass::AddTracking 0x4FF700).
	t.Type.ArrayIndex = 0;
	HouseClass * houses[1] = {&t.House};
	HouseClass ** const savedHouses = HouseClass::ArrayItems;
	int const savedHouseCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 1;
	AircraftTypeClass * types[1] = {&t.Type};
	// The game registers its locomotor classes at start-up; the aircraft's
	// constructor makes the type's and raises a COM error without one, as
	// the executable does (FIX AircraftNewNoLocomotor).
	Platform_RegisterComClass(t.Type.Locomotor, MakeStandInLocomotor);
	{
		AircraftClass * items[1] = {&jet};
		LentArray<AircraftClass *> lent(AircraftClass::Array, items, 1);
		LentArray<AircraftTypeClass *> lentTypes(AircraftTypeClass::Array, types, 1);
		CCINIClass ini;
		ini.WriteString("Aircraft", "0", "Americans,ORCA,256,5,5,64,Guard,None,0,-1,0,0");
		ini.WriteString("Aircraft", "1", "Nobody,ORCA,256,5,5,64,Guard,None,0,-1,0,0");
		ini.WriteString("Aircraft", "2", "Americans,NOPE,256,5,5,64,Guard,None,0,-1,0,0");
		ini.WriteString("Aircraft", "3", "");
		AircraftClass::ReadINI(&ini);
		CheckIs("read: the aircraft made is deleted again", AircraftClass::Array.Count, 1);
		Check("read: the list keeps what it held", AircraftClass::Array.Items[0] == &jet);
	}
	HouseClass::ArrayItems = savedHouses;
	HouseClass::ArrayCount = savedHouseCount;
}

// The cell of the ring point `direction` (0, 16, ... 240) at `radius`
// around `around`: the formula of 0x4197C0.
CellStruct RingPoint(CoordStruct const & around, int direction, int radius)
{
	int const units = static_cast<int>(static_cast<short>(direction << 8)) - 0x3FFF;
	double const angle = FPU::Chop_Multiply(static_cast<double>(units), -0x1.9222d989f5e57p-14);
	double const r = static_cast<double>(radius);
	int const y = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(around.Y), FPU::Chop_Multiply(Math::sin(angle), r)));
	int const x = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle), r), static_cast<double>(around.X)));
	return CellStruct{static_cast<short>(x / 256), static_cast<short>(y / 256)};
}

void TestFireLocation(Things & t)
{
	Ready(t);
	Shooter & jet = t.Jet;
	jet.Spawned = true; // no AltFlags test
	CellClass * const target = &world->At(8, 8);
	Check("fire: none for none", jet.FindFireLocation(nullptr) == nullptr);
	// A strafing aircraft fires from the target itself.
	WeaponTypeClass gun;
	BulletTypeClass shell;
	gun.Projectile = &shell;
	shell.ROT = 1;
	t.Type.Weapon[0].WeaponType = &gun;
	Check("fire: strafing, the target", jet.FindFireLocation(target) == target && jet.LastRangeWeapon == -1);
	t.Type.Weapon[0].WeaponType = nullptr;
	// Range of two cells: no ring (the first would be one cell, not over
	// one).
	jet.Range = 0x200;
	Check("fire: too short a range, none", jet.FindFireLocation(target) == nullptr && jet.LastRangeWeapon == 0);
	// Range 3 cells: the ring at 2 cells around (8, 8). The model's ring
	// cells inside the usable area (all of them here: x + y > 0) and free;
	// the one nearest the aircraft (at (5, 5)) and the one best before it,
	// in the order tried.
	jet.Range = 0x300;
	CoordStruct around;
	target->GetCoords(&around);
	CoordStruct here;
	jet.GetCoords(&here);
	CellStruct best{0, 0};
	CellStruct before{0, 0};
	int bestDistance = -1;
	int beforeDistance = -1;
	for (int direction = 0; direction < 0xFF; direction += 0x10) {
		CellStruct const cell = RingPoint(around, direction, 0x200);
		// The point itself, not the cell's center, is measured: redo it.
		int const units = static_cast<int>(static_cast<short>(direction << 8)) - 0x3FFF;
		double const angle = FPU::Chop_Multiply(static_cast<double>(units), -0x1.9222d989f5e57p-14);
		int const y = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(around.Y), FPU::Chop_Multiply(Math::sin(angle), 512.0)));
		int const x = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle), 512.0), static_cast<double>(around.X)));
		int const dx = here.X - x;
		int const dy = here.Y - y;
		int const distance = FPU::Ftol(Math::sqrt(static_cast<double>(dx) * dx + static_cast<double>(dy) * dy));
		if (bestDistance == -1 || distance < bestDistance) {
			beforeDistance = bestDistance;
			bestDistance = distance;
			before = best;
			best = cell;
		}
	}
	if (beforeDistance == -1) {
		before = best;
	}
	Check("fire: the model's best is a ring cell toward the aircraft", best.X <= 8 && best.Y <= 8
		&& (best.X != before.X || best.Y != before.Y));
	Randomizer copy = ScenarioClass::Instance->Random;
	CellClass * const expected = copy.RandomRanged(0, 99) < 50 ? &world->At(best.X, best.Y) : &world->At(before.X, before.Y);
	Check("fire: the nearest ring cell or the one before it, at even odds", jet.FindFireLocation(target) == expected);
	// The other draw.
	Randomizer next = ScenarioClass::Instance->Random;
	CellClass * const second = next.RandomRanged(0, 99) < 50 ? &world->At(best.X, best.Y) : &world->At(before.X, before.Y);
	Check("fire: again", jet.FindFireLocation(target) == second);
	// Something standing on every ring cell: none (Is_Landing_Spot_Free,
	// the aircraft counted).
	std::vector<Vehicle *> blockers;
	FootClass * feet[16] = {};
	for (int direction = 0, i = 0; direction < 0xFF; direction += 0x10, ++i) {
		CellStruct const cell = RingPoint(around, direction, 0x200);
		Vehicle * const v = new Vehicle;
		Place(*v, Centre(cell.X, cell.Y));
		blockers.push_back(v);
		feet[i] = v;
	}
	{
		LentArray<FootClass *> lent(FootClass::Array, feet, 16);
		Check("fire: every ring cell taken, none", jet.FindFireLocation(target) == nullptr);
	}
	for (Vehicle * v : blockers) {
		delete v;
	}
	// In a campaign a non-Spawned aircraft needs AltFlags 0x10.
	jet.Spawned = false;
	int const mode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	Check("fire: campaign, no flagged cell", jet.FindFireLocation(target) == nullptr);
	world->At(best.X, best.Y).AltFlags |= 0x10u;
	Check("fire: campaign, the one flagged cell", jet.FindFireLocation(target) == &world->At(best.X, best.Y));
	world->At(best.X, best.Y).AltFlags &= ~0x10u;
	SessionClass::Instance.GameMode = mode;
	jet.Spawned = true;
	// A moving target: measured from its destination.
	Vehicle mover;
	Place(mover, Centre(8, 8));
	mover.Destination = &world->At(12, 8);
	jet.Range = 0x300;
	CoordStruct moverAt;
	mover.GetCoords(&moverAt);
	CellClass * const fromMover = static_cast<CellClass *>(jet.FindFireLocation(&mover));
	Check("fire: toward a moving target's destination", fromMover != nullptr
		&& fromMover->MapCoords.X >= 9);
	mover.Destination = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World w;
	world = &w;
	// The dock-spot search moves as speed type 0, which the wave 10a world
	// does not let cross anything: clear ground made passable for it.
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0] = 1.0f;
	static Things things;
	TestDockSpot(things);
	TestDropOff(things);
	TestParatrooper(things);
	TestOverfly(things);
	TestAreaGuard(things);
	TestIni(things);
	TestFireLocation(things);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
