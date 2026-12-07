// BuildingClass: a factory's rally point and a building taking its place on
// the map (wave 11b, lower range).
// VERIFIES 0x443860 (BuildingClass::SetRallypoint)
// VERIFIES 0x445F80 (BuildingClass::Place)
//
// Expected values by hand from the disassembly, with one exception: the
// rally point a naval yard sends when no water place is found ((2, 2), the
// zero cell plus two) is checked against the converted
// MapClass::NearByLocation asked with SetRallypoint's arguments (a model).
// The animations are real (the wave 10a world). UnitClass and AircraftClass
// are concrete since wave 21a: the free unit is made but cannot be put down
// (Game::IsActive is off, so ObjectClass::Unlimbo refuses), so it is
// refunded and deleted; the pad aircraft is made and stays in limbo for the
// same reason. The EVA voices are
// not observable (no VoxClass entries) and RevealToAll is left off
// (RadarEventClass::Kinds has 6 of the executable's 16 kinds, NEEDS).
#include "w11y_common.h"
#include "w12a_typerules.h"
#include "w24l_standinlocomotor.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "event/eventclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "lighting/lightsourceclass.h"
#include "object/pointerexpirednotification.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "trigger/destroyedobjects.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>

using namespace W11y;

namespace {

unsigned char const KindCell = 11;     // TargetClass's kind for a cell
unsigned char const KindAbstract = 52; // and for an object

bool Alive(AbstractClass const * object)
{
	DynamicVectorClass<AbstractClass *> const & listeners = PointerExpiredNotification::NotifyInvalidObject.Array;
	for (int i = 0; i < listeners.Count; ++i) {
		if (listeners.Items[i] == object) {
			return true;
		}
	}
	return false;
}

// Frees the animations made since it was built.
struct Cleanup
{
	int Anims = AnimClass::Array.Count;
	int Destroyed = DestroyedObjects.Count;
	~Cleanup()
	{
		while (AnimClass::Array.Count > Anims) {
			AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
			--AnimClass::Array.Count;
			if (Alive(anim)) {
				delete anim;
			}
		}
		DestroyedObjects.Count = Destroyed;
	}
};

AnimTypeClass * typeItems[4];

AnimTypeClass & Named(int index, char const * id)
{
	static AnimTypeClass types[4];
	AnimTypeClass & type = types[index];
	std::strcpy(type.ID, id);
	type.End = 10;
	type.LoopEnd = 8;
	type.LoopCount = 2;
	type.Rate = 3;
	typeItems[index] = &type;
	return type;
}

struct Types
{
	Types()
		: Alpha(Named(0, "ALPHA")), Beta(Named(1, "BETA")), Gamma(Named(2, "GAMMA")), WallC(Named(3, "WALL_C")),
		  OldItems(AnimTypeClass::ArrayItems), OldCount(AnimTypeClass::ArrayCount)
	{
		AnimTypeClass::ArrayItems = typeItems;
		AnimTypeClass::ArrayCount = 4;
	}
	~Types()
	{
		AnimTypeClass::ArrayItems = OldItems;
		AnimTypeClass::ArrayCount = OldCount;
	}
	AnimTypeClass & Alpha;
	AnimTypeClass & Beta;
	AnimTypeClass & Gamma;
	AnimTypeClass & WallC;
	AnimTypeClass ** OldItems;
	int OldCount;
};

void Name(BuildingTypeClass & type, BuildingAnimSlot slot, char const * anim, char const * damaged, char const * garrisoned)
{
	BuildingTypeClass::BuildingAnimData & data = type.BuildingAnim[static_cast<int>(slot)];
	std::strcpy(data.Anim, anim);
	std::strcpy(data.Damaged, damaged);
	std::strcpy(data.Garrisoned, garrisoned);
}

BuildingTypeClass & FreshType(Foundation shape = Foundation::_2x2)
{
	static BuildingTypeClass types[16];
	static int used = 0;
	BuildingTypeClass & type = types[used++];
	type.Strength = 100;
	type.Shape = shape;
	return type;
}

// A building whose sensor, disguise-detector and gap slots record their
// calls.
class Placed : public FakeBuilding
{
public:
	void SensorArrayActivate(CellStruct cell) override
	{
		++Sensors;
		SensorCell = cell;
	}
	void DisguiseDetectorActivate(CellStruct cell) override
	{
		++Detectors;
		DetectorCell = cell;
	}
	void CreateGap() override { ++Gaps; }
	// The destructor is real (tests/fakes.h); the animations Place made
	// stay with the test's cleanup.
	~Placed() override
	{
		for (AnimClass *& anim : Anims) {
			anim = nullptr;
		}
		Retire(*this);
	}
	int Sensors = 0;
	CellStruct SensorCell{-1, -1};
	int Detectors = 0;
	CellStruct DetectorCell{-1, -1};
	int Gaps = 0;
};

// The building's cell is (6, 6): its Location is that cell's corner.
void Stand(Placed & building, BuildingTypeClass & type, HouseClass & house)
{
	building.Type = &type;
	building.Owner = &house;
	building.Location = CoordStruct{6 * 256, 6 * 256, 0};
	building.Health = 100;
}

struct Owner
{
	Owner()
	{
		House.Type = &Country;
		House.ArrayIndex = 3;
	}
	HouseTypeClass Country;
	HouseClass House;
};

AnimClass * Slot(BuildingClass & building, BuildingAnimSlot slot)
{
	return building.Anims[static_cast<int>(slot)];
}

void Forget(BuildingClass & building)
{
	for (AnimClass *& anim : building.Anims) {
		anim = nullptr;
	}
}

EventQueue<128> & Out()
{
	return EventClass::OutList;
}

void ClearOut()
{
	Out().Count = 0;
	Out().Head = 0;
	Out().Tail = 0;
}

// The cost of moving as `speedType` over clear ground (0 forbids it).
float & ClearCost(int speedType)
{
	return GroundType::Array[static_cast<int>(LandType::Clear)].Cost[speedType];
}

bool Archive(EventClass const & event, BuildingClass const & from, int cellId)
{
	return event.Type == EventType::Archive && event.HouseIndex == 3
		&& event.Archive.Whom1.ID == from.Fetch_ID() && event.Archive.Whom1.RTTI == KindAbstract
		&& event.Archive.Whom2.ID == cellId && event.Archive.Whom2.RTTI == KindCell;
}

void Test_SetRallypoint(World & world)
{
	world.Reset();
	ClearOut();
	float const oldFoot = ClearCost(0);
	float const oldAmphibious = ClearCost(6);
	Owner owner;
	BuildingTypeClass & type = FreshType(Foundation::_3x3);
	Placed building;
	Stand(building, type, owner.House);
	Unsorted::CurrentFrame = 100;
	CellStruct target{8, 8};

	// Nothing can walk on clear ground: no place, nothing sent.
	ClearCost(0) = 0.0f;
	building.SetRallypoint(&target, true);
	CheckIs("rally: no place, nothing sent", Out().Count, 0);

	// Walking allowed: the cell asked is free, the event names it.
	ClearCost(0) = 1.0f;
	building.SetRallypoint(&target, true);
	Check("rally: one event queued at the tail", Out().Count == 1 && Out().Head == 0 && Out().Tail == 1);
	Check("rally: an Archive event from the building to (8, 8)", Archive(Out()[0], building, 8008));
	CheckIs("rally: stamped with the frame", Out()[0].Frame, 100);
	target = CellStruct{9, 8};
	building.SetRallypoint(&target, false);
	Check("rally: the next one behind it", Out().Count == 2 && Out().Tail == 2 && Archive(Out()[1], building, 8009));

	// The tail wraps at 128; a full queue takes nothing.
	Out().Tail = 127;
	Out().Count = 5;
	building.SetRallypoint(&target, false);
	Check("rally: the tail wraps", Out().Count == 6 && Out().Tail == 0 && Archive(Out()[127], building, 8009));
	Out().Count = 128;
	Out().Tail = 7;
	building.SetRallypoint(&target, false);
	Check("rally: a full queue refuses", Out().Count == 128 && Out().Tail == 7);
	ClearOut();

	// An aircraft factory looks for a place as Winged (anywhere), a naval
	// yard as Amphibious, ahead of the aircraft factory's choice.
	target = CellStruct{8, 8};
	ClearCost(0) = 0.0f;
	type.Factory = AbstractType::AircraftType;
	building.SetRallypoint(&target, false);
	Check("rally, aircraft: found where nothing walks", Out().Count == 1 && Archive(Out()[0], building, 8008));
	ClearOut();
	type.Naval = true;
	ClearCost(6) = 0.0f;
	building.SetRallypoint(&target, false);
	CheckIs("rally, naval: no amphibious way", Out().Count, 0);
	ClearCost(6) = 1.0f;
	building.SetRallypoint(&target, false);
	Check("rally, naval: amphibious", Out().Count == 1 && Archive(Out()[0], building, 8008));
	ClearOut();
	type.Naval = false;
	type.Factory = AbstractType::None;

	// No place for a human's construction yard in a multiplayer game with
	// MCVRedeploy: the event names the cell under the yard's centre (a
	// 3 x 3 yard on (6, 6): (7, 7)).
	ClearCost(0) = 0.0f;
	type.ConstructionYard = true;
	owner.House.IsHumanPlayer = true;
	SessionClass::Instance.GameMode = 1;
	Unsorted::MCVRedeploy = true;
	building.SetRallypoint(&target, true);
	Check("rally, redeploy: the yard's own cell", Out().Count == 1 && Archive(Out()[0], building, 7007));
	ClearOut();
	Unsorted::MCVRedeploy = false;
	building.SetRallypoint(&target, true);
	CheckIs("rally, redeploy: not without MCVRedeploy", Out().Count, 0);
	Unsorted::MCVRedeploy = true;
	building.MindControlledBy = &building; // only compared with null
	building.SetRallypoint(&target, true);
	CheckIs("rally, redeploy: not while mind-controlled", Out().Count, 0);
	building.MindControlledBy = nullptr;
	SessionClass::Instance.GameMode = 0;
	building.SetRallypoint(&target, true);
	CheckIs("rally, redeploy: not in a campaign", Out().Count, 0);
	SessionClass::Instance.GameMode = 1;
	owner.House.IsHumanPlayer = false;
	building.SetRallypoint(&target, true);
	CheckIs("rally, redeploy: not for a computer", Out().Count, 0);
	owner.House.IsHumanPlayer = true;
	type.ConstructionYard = false;
	building.SetRallypoint(&target, true);
	CheckIs("rally, redeploy: not for another building", Out().Count, 0);

	SessionClass::Instance.GameMode = 0;
	Unsorted::MCVRedeploy = false;
	ClearCost(0) = oldFoot;
	ClearCost(6) = oldAmphibious;
	ClearOut();
}

void Test_PlaceFirst(World & world)
{
	world.Reset();
	Types types;
	Cleanup cleanup;
	Owner owner;
	HouseClass & house = owner.House;
	world.Rules.ConditionYellow = 0.5;
	Unsorted::CurrentFrame = 100;
	BuildingTypeClass & type = FreshType();
	Placed building;
	Stand(building, type, house);
	InfantryClass * const soldier = reinterpret_cast<InfantryClass *>(0x10); // only counted
	building.Occupants.AddItem(soldier);

	Name(type, BuildingAnimSlot::Idle, "ALPHA", "BETA", "GAMMA");
	Name(type, BuildingAnimSlot::Active, "ALPHA", "ALPHA", "BETA");
	Name(type, BuildingAnimSlot::ActiveTwo, "BETA", "ALPHA", "GAMMA");
	type.ProduceCashDelay = 50;
	type.OrePurifier = true;
	type.InfantryGainSelfHeal = 2;
	type.UnitsGainSelfHeal = 3;
	type.Helipad = true;
	type.NumberOfDocks = 4;
	type.LightIntensity = 40;
	type.LightVisibility = 600;
	type.LightRedTint = 10;
	type.LightGreenTint = 20;
	type.LightBlueTint = 30;
	type.SensorArray = true;
	type.DetectDisguise = true;
	type.GapGenerator = true;
	house.NumOrePurifiers = 1;
	house.InfantrySelfHeal = 1;
	house.AirportDocks = 2;
	TabClass::Instance.ActiveTabIndex = 3;
	TabClass::Instance.SidebarNeedsRedraw = false;

	// Already on the map and not captured: nothing at all.
	building.ActuallyPlacedOnMap = true;
	building.BuildingClass::Place(false);
	Check("place, placed: nothing", building.CashProductionTimer.TimeLeft == 0 && !house.RecheckTechTree
		&& house.NumOrePurifiers == 1 && !building.IsReadyToCommence && Slot(building, BuildingAnimSlot::Idle) == nullptr);

	building.ActuallyPlacedOnMap = false;
	int const lights = LightSourceClass::Array.Count;
	building.BuildingClass::Place(false);
	Check("place: the cash timer runs from now", building.CashProductionTimer.StartTime == 100
		&& building.CashProductionTimer.TimeLeft == 50);
	Check("place: Idle and Active by occupants, the others not",
		Slot(building, BuildingAnimSlot::Idle) != nullptr && Slot(building, BuildingAnimSlot::Idle)->Type == &types.Gamma
		&& Slot(building, BuildingAnimSlot::Active) != nullptr && Slot(building, BuildingAnimSlot::Active)->Type == &types.Beta
		&& Slot(building, BuildingAnimSlot::ActiveTwo) != nullptr && Slot(building, BuildingAnimSlot::ActiveTwo)->Type == &types.Beta
		&& Slot(building, BuildingAnimSlot::ActiveThree) == nullptr);
	Check("place: the owner's counters", house.NumOrePurifiers == 2 && house.InfantrySelfHeal == 3
		&& house.UnitsSelfHeal == 3 && house.AirportDocks == 6);
	Check("place: the sidebar tab redrawn", TabClass::Instance.SidebarNeedsRedraw);
	LightSourceClass * const light = building.LightSource;
	Check("place: a light made and listed", light != nullptr && LightSourceClass::Array.Count == lights + 1);
	if (light != nullptr) {
		// The centre of a 2 x 2 building on (6, 6).
		Check("place: the light at the centre", light->Location.X == 6 * 256 + 128 && light->Location.Y == 6 * 256 + 128
			&& light->Location.Z == 0);
		Check("place: the type's light", light->LightVisibility == 600 && light->LightIntensity == 40
			&& light->LightTint[0] == 10 && light->LightTint[1] == 20 && light->LightTint[2] == 30);
		Check("place: the light switched on", light->Activated);
	}
	Check("place: the sensors on the zero cell", building.Sensors == 1 && building.SensorCell.X == 0 && building.SensorCell.Y == 0);
	Check("place: the disguise detector on the zero cell", building.Detectors == 1 && building.DetectorCell.X == 0
		&& building.DetectorCell.Y == 0);
	Check("place: ready, on the map", building.IsReadyToCommence && building.ActuallyPlacedOnMap);
	Check("place: the owner rechecks", house.RecheckTechTree && house.RecheckPower && house.RecheckRadar);
	CheckIs("place: a gap generator's gap", building.Gaps, 1);

	// Placed again: nothing. Captured: the first-time part is skipped,
	// the rest is done again.
	house.RecheckTechTree = false;
	building.BuildingClass::Place(false);
	Check("place again: nothing", !house.RecheckTechTree && building.Gaps == 1);
	building.CashProductionTimer.TimeLeft = 0;
	building.BuildingClass::Place(true);
	Check("place, captured: the cash timer again", building.CashProductionTimer.TimeLeft == 50);
	Check("place, captured: the counters and the light kept", house.NumOrePurifiers == 2 && house.AirportDocks == 6
		&& building.LightSource == light && building.Sensors == 1);
	Check("place, captured: the owner rechecks, a new gap", house.RecheckTechTree && building.Gaps == 2);

	// A light that is there is switched on, not made again.
	if (light != nullptr) {
		light->Activated = false;
		building.ActuallyPlacedOnMap = false;
		building.BuildingClass::Place(false);
		Check("place: an old light switched on", building.LightSource == light && light->Activated
			&& LightSourceClass::Array.Count == lights + 1);
		delete light;
		building.LightSource = nullptr;
	}
	building.Occupants.Clear();
	Forget(building);
	TabClass::Instance.ActiveTabIndex = 0;
}

void Test_PlaceRefinery(World & world)
{
	world.Reset();
	Types types;
	Cleanup cleanup;
	Owner owner;
	world.Rules.ConditionYellow = 0.5;
	BuildingTypeClass & type = FreshType();
	type.Refinery = true;
	type.Storage = 100;
	Name(type, BuildingAnimSlot::Idle, "GAMMA", "GAMMA", "GAMMA");
	Name(type, BuildingAnimSlot::Active, "ALPHA", "ALPHA", "ALPHA");
	Name(type, BuildingAnimSlot::ActiveThree, "BETA", "GAMMA", "ALPHA");
	Name(type, BuildingAnimSlot::ActiveFour, "GAMMA", "GAMMA", "GAMMA");
	{
		Placed building;
		Stand(building, type, owner.House);
		building.Tiberium.AddAmount(60.0f, 0);
		building.BuildingClass::Place(false);
		CheckIs("refinery: 60 of 100 is two quarters", building.StorageFilledSlots, 2);
		Check("refinery: ActiveThree only", Slot(building, BuildingAnimSlot::ActiveThree) != nullptr
			&& Slot(building, BuildingAnimSlot::ActiveThree)->Type == &types.Beta
			&& Slot(building, BuildingAnimSlot::Idle) == nullptr && Slot(building, BuildingAnimSlot::Active) == nullptr);
		Forget(building);
	}
	{
		Placed building;
		Stand(building, type, owner.House);
		building.Health = 50; // not above ConditionYellow: damaged
		building.Tiberium.AddAmount(70.0f, 1);
		building.BuildingClass::Place(false);
		Check("refinery, damaged: the Damaged name", building.StorageFilledSlots == 2
			&& Slot(building, BuildingAnimSlot::ActiveThree) != nullptr
			&& Slot(building, BuildingAnimSlot::ActiveThree)->Type == &types.Gamma);
		Forget(building);
	}
	{
		Placed building;
		Stand(building, type, owner.House);
		building.Tiberium.AddAmount(100.0f, 0);
		building.BuildingClass::Place(false);
		Check("refinery, full: four, ActiveFour", building.StorageFilledSlots == 4
			&& Slot(building, BuildingAnimSlot::ActiveFour) != nullptr && Slot(building, BuildingAnimSlot::ActiveThree) == nullptr);
		Forget(building);
	}
	{
		Placed building;
		Stand(building, type, owner.House);
		building.StorageFilledSlots = 3;
		building.BuildingClass::Place(false);
		Check("refinery, empty: none, Active", building.StorageFilledSlots == 0
			&& Slot(building, BuildingAnimSlot::Active) != nullptr && Slot(building, BuildingAnimSlot::Active)->Type == &types.Alpha);
		Forget(building);
	}
}

void Test_PlaceSuper(World & world)
{
	world.Reset();
	Types types;
	Cleanup cleanup;
	Owner owner;
	world.Rules.ConditionYellow = 0.5;
	Unsorted::CurrentFrame = 100;
	BuildingTypeClass & type = FreshType();
	type.SuperWeapon = 2;
	Name(type, BuildingAnimSlot::Super, "ALPHA", "ALPHA", "ALPHA");
	Name(type, BuildingAnimSlot::SuperThree, "BETA", "BETA", "BETA");
	// Quirk kept: the weapon's kind (Type) is what is compared with the
	// building's SuperWeapon, not its index.
	SuperWeaponTypeClass weapon{};
	weapon.ArrayIndex = 5;
	weapon.Type = 2;
	SuperClass super{};
	super.Type = &weapon;
	super.RechargeTimer.StartTime = 100;
	super.RechargeTimer.TimeLeft = 14;
	owner.House.Supers.AddItem(&super);
	{
		Placed building;
		Stand(building, type, owner.House);
		building.BuildingClass::Place(false);
		Check("super, 14 left: SuperThree", Slot(building, BuildingAnimSlot::SuperThree) != nullptr
			&& Slot(building, BuildingAnimSlot::Super) == nullptr);
		Forget(building);
	}
	super.RechargeTimer.TimeLeft = 15;
	{
		Placed building;
		Stand(building, type, owner.House);
		building.BuildingClass::Place(false);
		Check("super, 15 left: Super", Slot(building, BuildingAnimSlot::Super) != nullptr
			&& Slot(building, BuildingAnimSlot::Super)->Type == &types.Alpha
			&& Slot(building, BuildingAnimSlot::SuperThree) == nullptr);
		Forget(building);
	}
	weapon.Type = 5; // the index's value as the kind: no match
	{
		Placed building;
		Stand(building, type, owner.House);
		building.BuildingClass::Place(false);
		Check("super, another kind: neither", Slot(building, BuildingAnimSlot::Super) == nullptr
			&& Slot(building, BuildingAnimSlot::SuperThree) == nullptr);
		Forget(building);
	}
	owner.House.Supers.Clear();
}

void Test_PlaceTurret(World & world)
{
	world.Reset();
	Types types;
	Cleanup cleanup;
	Owner owner;
	world.Rules.ConditionYellow = 0.5;
	BuildingTypeClass & type = FreshType();
	type.Turret = true;
	Name(type, BuildingAnimSlot::Turret, "ALPHA", "ALPHA", "ALPHA");
	{
		// The slot's own animation, standing still on the facing's frame:
		// 0x4000 is step 16 of 64, frame index 8, picture 20.
		Placed building;
		Stand(building, type, owner.House);
		building.WallTowerTurret = -1;
		building.PrimaryFacing.SetCurrent(DirStruct{0x4000, 0});
		building.BuildingClass::Place(false);
		AnimClass * const turret = Slot(building, BuildingAnimSlot::Turret);
		Check("turret: the slot's animation", turret != nullptr && turret->Type == &types.Alpha);
		Check("turret: the facing's frame, standing", turret != nullptr && turret->Animation.Value == 20
			&& turret->Animation.Step == 0);
		CheckIs("turret: no wall tower", building.WallTowerTurret, -1);
		Forget(building);
	}
	{
		// A wall tower's second turret: "<ImageFile>_C"; 0x0C00 is index
		// 2, picture 26.
		Placed building;
		Stand(building, type, owner.House);
		std::strcpy(type.ImageFile, "WALL");
		building.WallTowerTurret = 1;
		building.PrimaryFacing.SetCurrent(DirStruct{0x0C00, 0});
		building.BuildingClass::Place(false);
		AnimClass * const turret = Slot(building, BuildingAnimSlot::Turret);
		Check("wall tower: WALL_C", turret != nullptr && turret->Type == &types.WallC);
		Check("wall tower: the facing's frame", turret != nullptr && turret->Animation.Value == 26);
		CheckIs("wall tower: the turret kept", building.WallTowerTurret, 1);
		Forget(building);
	}
	{
		// A voxel turret: no picture.
		Placed building;
		Stand(building, type, owner.House);
		type.TurretAnimIsVoxel = true;
		building.WallTowerTurret = -1;
		building.BuildingClass::Place(false);
		Check("turret, voxel: none", Slot(building, BuildingAnimSlot::Turret) == nullptr);
		type.TurretAnimIsVoxel = false;
		Forget(building);
	}
}

void Test_PlaceNaval(World & world)
{
	world.Reset();
	ClearOut();
	float const oldFloat = ClearCost(5);
	float const oldAmphibious = ClearCost(6);
	Owner owner;
	BuildingTypeClass & type = FreshType();
	type.WeaponsFactory = true;
	type.Naval = true;
	ClearCost(5) = 1.0f;
	ClearCost(6) = 1.0f;
	{
		// A free 5 x 5 water place from the yard's own cell (6, 6): the
		// rally point two cells on, (8, 8).
		Placed building;
		Stand(building, type, owner.House);
		building.BuildingClass::Place(false);
		Check("naval: a rally point to (8, 8)", Out().Count == 1 && Archive(Out()[0], building, 8008));
	}
	ClearOut();
	{
		Placed building;
		Stand(building, type, owner.House);
		building.ArchiveTarget = &world.At(9, 9);
		building.BuildingClass::Place(false);
		CheckIs("naval: not with a rally point", Out().Count, 0);
	}
	{
		// No water place: the zero cell plus two, (2, 2), is still sent on.
		ClearCost(5) = 0.0f;
		Placed building;
		Stand(building, type, owner.House);
		building.BuildingClass::Place(false);
		CellStruct const from{2, 2};
		int const zone = MapClass::Instance.GetMovementZoneType(CellStruct{6, 6}, MovementZone::AmphibiousCrusher, false);
		CellStruct expected;
		MapClass::Instance.NearByLocation(expected, from, 6, zone, MovementZone::AmphibiousCrusher, false, 1, 1, false, false,
			false, true, CellStruct{0, 0}, false, false);
		Check("naval, no water: a place near (2, 2)", (expected.X != 0 || expected.Y != 0) && Out().Count == 1
			&& Archive(Out()[0], building, expected.X + expected.Y * 1000));
	}
	ClearOut();
	ClearCost(5) = oldFloat;
	ClearCost(6) = oldAmphibious;
}

void Test_PlaceFreeUnit(World & world)
{
	world.Reset();
	Owner owner;
	HouseClass & house = owner.House;
	house.CostUnitsMult = 0.5f;
	// Static (types die announcing themselves to the rules) and with an
	// index, so the house can count the unit while it exists
	// (HouseClass::AddTracking 0x4FF700).
	static UnitTypeClass harvester;
	harvester.ArrayIndex = 0;
	harvester.Cost = 300;
	// The game registers its locomotor classes at start-up; the vehicle's
	// constructor makes the type's (Drive) and raises a COM error without
	// one, as the executable does (FIX UnitNewNoLocomotor).
	Platform_RegisterComClass(harvester.Locomotor, MakeStandInLocomotor);
	BuildingTypeClass & type = FreshType();
	type.Cost = 2000;
	type.FreeUnit = &harvester;
	CheckIs("free unit: the building's price less the unit's", type.GetCost(), 1700);
	// The unit cannot be put down, south of the building or near it: its
	// refund, 300 at half the plant price (a computer house: no
	// RefundPercent; the full price asked anyway), and the unit is deleted.
	int const units = UnitClass::Array.Count;
	auto place = [&](bool captured, int value) {
		Placed building;
		Stand(building, type, house);
		building.Value = value;
		house.Balance = 1000;
		building.BuildingClass::Place(captured);
		CheckIs("free unit: no unit left behind", UnitClass::Array.Count, units);
		return house.Balance;
	};
	CheckIs("free unit: refunded", place(false, 0), 1150);
	CheckIs("free unit: not when captured", place(true, 0), 1000);
	Unsorted::ScenarioInit = 1;
	CheckIs("free unit: not during setup", place(false, 0), 1000);
	Unsorted::ScenarioInit = 0;
	Unsorted::ArmageddonMode = true;
	CheckIs("free unit: not in Armageddon", place(false, 0), 1000);
	Unsorted::ArmageddonMode = false;
	// A human's building comes with it only when it cost more than the
	// type's price.
	house.IsHumanPlayer = true;
	CheckIs("free unit, human: paid the price, none", place(false, 1700), 1000);
	CheckIs("free unit, human: paid more", place(false, 1701), 1150);
	CheckIs("free unit, human: no value", place(false, 0), 1150);
	house.IsHumanPlayer = false;
}

void Test_PlaceHoverPad(World & world)
{
	world.Reset();
	// Static: the aircraft made below stays in AircraftClass::Array with
	// this house as its owner; the pad type has an index so the house can
	// count it (HouseClass::AddTracking 0x4FF700).
	static Owner owner;
	static AircraftTypeClass pad;
	pad.ArrayIndex = 0;
	BuildingTypeClass & type = FreshType();
	type.HoverPad = true;
	// The test's pad alone on the list (the world's stand-ins taken off),
	// with one dock that is no building: the building costs read the first
	// pad's first dock unchecked (w29_padaircraft.h).
	world.Rules.PadAircraft.Clear();
	if (pad.Dock.Count == 0) {
		pad.Dock.AddItem(nullptr);
	}
	world.Rules.PadAircraft.AddItem(&pad);
	world.Rules.SeparateAircraft = false;
	int const aircraft = AircraftClass::Array.Count;
	{
		Placed building;
		Stand(building, type, owner.House);
		building.BuildingClass::Place(false);
		CheckIs("hover pad: setup mode ended again", Unsorted::ScenarioInit, 0);
		// AircraftClass is concrete since wave 21a: one aircraft of the
		// first pad type, for the building's owner.
		CheckIs("hover pad: one aircraft made", AircraftClass::Array.Count, aircraft + 1);
		AircraftClass * const made = AircraftClass::Array.Count > aircraft ? AircraftClass::Array.Items[aircraft] : nullptr;
		Check("hover pad: of the pad type, for the owner", made != nullptr && made->Type == &pad && made->Owner == &owner.House);
	}
	world.Rules.PadAircraft.Clear();
	if constexpr (Fixes::Enabled) {
		// An empty list makes nothing under FIX PadAircraftEmptyList (the
		// executable reads its first entry regardless).
		Placed building;
		Stand(building, type, owner.House);
		building.BuildingClass::Place(false);
		CheckIs("hover pad, no pad aircraft: setup mode ended again", Unsorted::ScenarioInit, 0);
	}
	W29PadAircraft::Fill(world.Rules);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World world;
	Test_SetRallypoint(world);
	Test_PlaceFirst(world);
	Test_PlaceRefinery(world);
	Test_PlaceSuper(world);
	Test_PlaceTurret(world);
	Test_PlaceNaval(world);
	Test_PlaceFreeUnit(world);
	Test_PlaceHoverPad(world);
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
