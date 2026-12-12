// UnitClass slot 107 (wave 15b, upper range): whether a vehicle may move
// into a cell, run by its qualified name on the wave 10a ground. Expected
// values by hand from the disassembly of 0x73F0A0: the destination (6, 5)
// entered facing east (2) at level 0 from the cell behind it (5, 5), flat
// clear ground with speed 1 for speed type 0; a vehicle without a
// locomotor (FootClass's answer 0) of house 0, house 1 its enemy. The
// head-on case: the vehicle at the centre of (5, 5) facing east (raw
// 0x4000, direction (4 + 1) >> 1 = 2), a friend at the centre of (6, 5)
// facing west (raw 0xC000; reversed 0x3FFF, direction 2); atan2(0, 256)
// is 0, (0 - pi / 2) * -65536 / (2 pi) = 16383.99 truncated to 0x3FFF,
// direction 2; 256 leptons apart, within 0x1FF.
//
// Library Alpha 2 (RockPatch 1.05, TrainBridgeSet): a type kept to other
// ground crosses a rail bridge overlay (0x3B, 0x3C) above its cell's level
// as it crosses a wood one (0xED, 0xEE).
// VERIFIES 0x73F0A0
#include "alpha2_rail.h"
#include "w12n_common.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ground/groundtype.h"
#include "house/houseclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "session/sessionclass.h"
#include "tube/tubeclass.h"
#include "unittype/unittypeclass.h"

using namespace W12n;

namespace {

World * world = nullptr;

void SetFacing(UnitClass & unit, unsigned short raw)
{
	unit.PrimaryFacing.SetCurrent(Dir(raw));
}

} // namespace

int main()
{
	world = new World; // never freed, as the other tests on this world
	GroundType::Data const savedClear = GroundType::Array[static_cast<int>(LandType::Clear)];
	GroundType::Data const savedRock = GroundType::Array[static_cast<int>(LandType::Rock)];
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0] = 1.0f;
	GroundType::Array[static_cast<int>(LandType::Rock)].Cost[0] = 0.0f;

	static HouseClass house;
	static HouseClass enemy;
	house.ArrayIndex = 0;
	enemy.ArrayIndex = 1;
	static UnitTypeClass type;
	FakeUnit unit;
	unit.Type = &type;
	unit.Owner = &house;
	Place(unit, Centre(5, 5));
	SetFacing(unit, 0x4000);

	CellClass & cell = world->At(6, 5);
	auto ask = [&](FacingType facing = static_cast<FacingType>(2), int level = 0) {
		return unit.UnitClass::IsCellOccupied(&cell, facing, level, nullptr, false);
	};
	auto clear = [&]() {
		cell.OccupationFlags = 0;
		cell.AltOccupationFlags = 0;
		cell.InfantryOwnerIndex = -1;
		cell.FirstObject = nullptr;
		cell.Land = LandType::Clear;
		cell.OverlayTypeIndex = -1;
		cell.WallOwnerIndex = -1;
	};

	// Bare clear ground: free.
	clear();
	CheckIs("clear ground", ask(), 0);
	// Ground the speed type cannot cross: no.
	cell.Land = LandType::Rock;
	CheckIs("rock (speed 0)", ask(), 7);
	clear();

	// A type kept to water: clear ground is no; a type kept to clear
	// ground passes.
	type.MovementRestrictedTo = LandType::Water;
	CheckIs("restricted to water", ask(), 7);
	type.MovementRestrictedTo = LandType::Clear;
	CheckIs("restricted to clear", ask(), 0);
	// Kept to water, over a bridge overlay: at the cell's level no; above
	// it a wood bridge passes this test. The overlays are plain types.
	{
		type.MovementRestrictedTo = LandType::Water;
		static OverlayTypeClass plain;
		static OverlayTypeClass * plains[0xF0];
		for (OverlayTypeClass *& entry : plains) {
			entry = &plain;
		}
		OverlayTypeClass ** const savedItems = OverlayTypeClass::ArrayItems;
		int const savedCount = OverlayTypeClass::ArrayCount;
		OverlayTypeClass::ArrayItems = plains;
		OverlayTypeClass::ArrayCount = 0xF0;
		cell.OverlayTypeIndex = 0xED;
		CheckIs("restricted, a wood bridge at the cell's level", ask(static_cast<FacingType>(2), 0), 7);
		int const wood = ask(static_cast<FacingType>(2), 4);
		Check("restricted, a wood bridge above the cell's level passes", wood != 7);
		for (int rail : {0x3B, 0x3C}) {
			cell.OverlayTypeIndex = rail;
			CheckIs("restricted, a rail bridge overlay without the library", ask(static_cast<FacingType>(2), 4), 7);
			Alpha2Rail::Choose(-1);
			CheckIs("restricted alpha2, a rail bridge above the cell's level as a wood one", ask(static_cast<FacingType>(2), 4),
				wood);
			CheckIs("restricted alpha2, a rail bridge at the cell's level", ask(static_cast<FacingType>(2), 0), 7);
			Library::Clear();
		}
		OverlayTypeClass::ArrayItems = savedItems;
		OverlayTypeClass::ArrayCount = savedCount;
		clear();
	}
	type.MovementRestrictedTo = static_cast<LandType>(-1);

	// Into a tube (face 8): no tube is no.
	CheckIs("face 8 without a tube", ask(static_cast<FacingType>(8)), 7);
	// A tube here with an exit cell: free; one without: no.
	CellStruct const mouth{6, 5};
	TubeClass * const tube = new TubeClass(&mouth, 2);
	tube->ExitCell = CellStruct{9, 5};
	int const tubeIndex = TubeClass::ArrayCount - 1;
	cell.TubeIndex = tubeIndex;
	CheckIs("face 8 with a tube's exit", ask(static_cast<FacingType>(8)), 0);
	tube->ExitCell = CellStruct{0, 0};
	CheckIs("face 8, the tube without an exit", ask(static_cast<FacingType>(8)), 7);
	// Across the tube's mouth: exit face 6 against facing 2 is 4 apart: no;
	// face 2 itself (0 apart) passes.
	tube->ExitFace = 6;
	CheckIs("across the tube", ask(), 7);
	tube->ExitFace = 2;
	CheckIs("along the tube", ask(), 0);
	delete tube; // the cell forgets it
	cell.TubeIndex = -1;

	// The occupation bits: one infantry spot of an enemy: an unarmed
	// vehicle (no weapon, not a train) cannot go.
	cell.OccupationFlags = 0x01;
	cell.InfantryOwnerIndex = 1;
	CheckIs("enemy infantry, unarmed", ask(), 7);
	// A crusher drives over them.
	type.Crusher = true;
	CheckIs("enemy infantry, crusher", ask(), 0);
	type.Crusher = false;
	// A train runs into them (5).
	type.IsTrain = true;
	CheckIs("enemy infantry, train", ask(), 5);
	type.IsTrain = false;
	// Its own house's infantry: wait (2).
	cell.InfantryOwnerIndex = 0;
	CheckIs("own infantry", ask(), 2);
	// A vehicle's bit: wait.
	cell.OccupationFlags = 0x20;
	cell.InfantryOwnerIndex = -1;
	CheckIs("vehicle bit", ask(), 2);
	// The vehicle's own bit is not counted once it is in the cell.
	cell.FirstObject = &unit;
	unit.NextObject = nullptr;
	CheckIs("its own vehicle bit", ask(), 0);
	clear();

	// An enemy vehicle standing there: unarmed is no; a train fights
	// through (5); a cloaked one only hints (1).
	UnitTypeClass otherType;
	// Standing on its locomotor: the vehicle's question asks a foot's
	// locomotor unchecked (FIX UnitCellNoLocomotor).
	FakeLocomotion legs;
	FakeUnit other;
	other.Locomotor = &legs;
	other.Type = &otherType;
	other.Owner = &enemy;
	Place(other, Centre(6, 5));
	other.NextObject = nullptr;
	cell.FirstObject = &other;
	CheckIs("enemy vehicle, unarmed", ask(), 7);
	type.IsTrain = true;
	CheckIs("enemy vehicle, train", ask(), 5);
	type.IsTrain = false;
	other.CloakState = 2;
	CheckIs("cloaked enemy", ask(), 1);
	other.CloakState = 0;

	// A friend standing still: 6; one facing the same way with a
	// destination (moving, FrozenStill as built): 2; without FrozenStill,
	// on a locomotor that does not jump tracks, it does not count (0).
	other.Owner = &house;
	CheckIs("friend standing", ask(), 6);
	other.Destination = &world->At(7, 5);
	SetFacing(other, 0x4000);
	CheckIs("friend moving away", ask(), 2);
	other.FrozenStill = false;
	CheckIs("friend moving, not frozen", ask(), 0);
	// Head-on, ahead and within 512 leptons: no.
	SetFacing(other, 0xC000);
	CheckIs("friend head-on", ask(), 7);
	// The same 768 leptons away (at (8, 5)): the distance lets it pass.
	other.Location = Centre(8, 5);
	CheckIs("friend head-on, far", ask(), 0);
	other.Location = Centre(6, 5);
	other.Destination = nullptr;
	other.FrozenStill = true;

	// A small visceroid meeting one: free at once.
	other.Owner = &enemy;
	type.SmallVisceroid = true;
	otherType.SmallVisceroid = true;
	CheckIs("visceroids", ask(), 0);
	type.SmallVisceroid = false;
	otherType.SmallVisceroid = false;
	cell.FirstObject = nullptr;

	// A friendly building: no; an invisible one is ignored.
	BuildingTypeClass buildingType;
	Concrete<BuildingClass> building;
	building.Type = &buildingType;
	building.Owner = &house;
	Place(building, Centre(6, 5));
	building.NextObject = nullptr;
	cell.FirstObject = &building;
	CheckIs("friendly building", ask(), 7);
	buildingType.InvisibleInGame = true;
	CheckIs("invisible building", ask(), 0);
	buildingType.InvisibleInGame = false;
	// An enemy firestorm wall: no while the firestorm is up, else ignored.
	building.Owner = &enemy;
	buildingType.FirestormWall = true;
	enemy.FirestormActive = true;
	CheckIs("firestorm up", ask(), 7);
	enemy.FirestormActive = false;
	CheckIs("firestorm down", ask(), 0);
	buildingType.FirestormWall = false;
	cell.FirstObject = nullptr;
	building.InLimbo = true;

	// The overlay types die at the end of this block, announcing it to
	// every object: the building still has its type then (its
	// PointerExpired reads it unchecked, FIX PointerExpiredNoType).
	{
		// The overlay: a crate stops a computer's vehicle in a campaign, not a
		// human's.
		OverlayTypeClass crate;
		crate.Crate = true;
		OverlayTypeClass wall;
		wall.Wall = true;
		wall.Crushable = true;
		OverlayTypeClass * overlays[2] = {&crate, &wall};
		OverlayTypeClass ** const savedItems = OverlayTypeClass::ArrayItems;
		int const savedCount = OverlayTypeClass::ArrayCount;
		OverlayTypeClass::ArrayItems = overlays;
		OverlayTypeClass::ArrayCount = 2;
		cell.OverlayTypeIndex = 0;
		CheckIs("crate, computer", ask(), 7);
		house.IsHumanPlayer = true;
		CheckIs("crate, human", ask(), 0);
		house.IsHumanPlayer = false;
		// A crushable wall: a crusher crushes an enemy's (0) and waits at its
		// own house's (4); a vehicle that is neither crusher nor armed cannot.
		cell.OverlayTypeIndex = 1;
		cell.WallOwnerIndex = 1;
		type.Crusher = true;
		CheckIs("enemy wall, crusher", ask(), 0);
		cell.WallOwnerIndex = 0;
		CheckIs("own wall, crusher", ask(), 4);
		type.Crusher = false;
		CheckIs("wall, unarmed", ask(), 7);
		clear();
		OverlayTypeClass::ArrayItems = savedItems;
		OverlayTypeClass::ArrayCount = savedCount;
	}

	// Clean up. The building, its type and the vehicles die announcing it
	// to every object, the dying one included: each keeps its owner (every
	// techno told reads its owner's index unchecked, FIX ExpiredNoOwner)
	// and the building its type (FIX PointerExpiredNoType); the houses are
	// static and the building's type outlives it.
	unit.Type = nullptr;
	unit.InLimbo = true;
	other.Type = nullptr;
	other.Locomotor = nullptr;
	other.InLimbo = true;
	GroundType::Array[static_cast<int>(LandType::Clear)] = savedClear;
	GroundType::Array[static_cast<int>(LandType::Rock)] = savedRock;
	world->Reset();
	if (failures == 0) {
		std::printf("w15u_unitcell: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
