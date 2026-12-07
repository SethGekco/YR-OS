// BuildingClass::Mission_Selling (0x449C30, slot 146; wave 21b lower range)
// on the wave 10a world. The building is a FakeBuilding whose answers
// beside the subject are the test's (crew, foundation, refund, the
// strange test) and whose other slots record (SetRepairState, VoiceDeploy,
// SendToEachLink, RegisterDestruction, Select, and the fakes' Limbo,
// Disappear, UnInit, SetTarget and UpdateCloak); the body is called by its
// qualified name. Passengers are recording soldiers (their Unlimbo answers
// as told); the crew and the vehicle are real InfantryClass and UnitClass
// objects put down on the world in a running game (Game::IsActive).
// Expected values by hand from the disassembly.
// VERIFIES 0x449C30
#include "w10a_world.h"
#include "w12a_typerules.h"
#include "w24l_standinlocomotor.h"

#include "anim/animclass.h"
#include "object/pointerexpirednotification.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "ground/groundtype.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "mission/missioncontrolclass.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "spawn/slavemanagerclass.h"
#include "trigger/destroyedobjects.h"
#include "types/tiberiumclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <vector>

using namespace W10a;

namespace {

World * world = nullptr;

CellStruct OneCell[2] = {{0, 0}, {0x7FFF, 0x7FFF}};
// Two passengers on one cell step past the end marker in the executable
// (FIX BuildingSellFoundationBound uses it again): without the fixes the
// two-passenger cases sell a building of two cells.
CellStruct TwoCells[3] = {{0, 0}, {1, 0}, {0x7FFF, 0x7FFF}};
CellStruct * const PassengerCells = Fixes::Enabled ? OneCell : TwoCells;

// A building whose answers beside the subject are the test's.
class Seller : public FakeBuilding
{
public:
	void SetRepairState(int state) override
	{
		++RepairStates;
		LastRepairState = state;
	}
	void VoiceDeploy() override { ++Voices; }
	void SendToEachLink(RadioCommand command) override { Sent.push_back(static_cast<int>(command)); }
	InfantryTypeClass * GetCrew() const override
	{
		InfantryTypeClass * const type = CrewAsked < static_cast<int>(CrewTypes.size()) ? CrewTypes[CrewAsked] : nullptr;
		++CrewAsked;
		return type;
	}
	int GetCrewCount() const override { return Crew; }
	CellStruct * GetFoundationData(bool includeBib) const override
	{
		++FoundationAsked;
		LastFoundationBib = includeBib;
		return Cells;
	}
	bool IsStrange() const override { return false; }
	int GetRefund() const override { return Refund; }
	void RegisterDestruction(TechnoClass * destroyer) override
	{
		++Destructions;
		LastDestroyer = destroyer;
	}
	bool Select() override
	{
		++Selects;
		return true;
	}

	void Clear()
	{
		RepairStates = 0;
		LastRepairState = -1;
		Voices = 0;
		Sent.clear();
		CrewAsked = 0;
		FoundationAsked = 0;
		Destructions = 0;
		Selects = 0;
		TargetsSet = 0;
		LastTargetSet = reinterpret_cast<AbstractClass *>(1);
		Limbos = 0;
		Disappears = 0;
		UnInits = 0;
		CloakUpdates = 0;
	}

	int RepairStates = 0;
	int LastRepairState = -1;
	int Voices = 0;
	std::vector<int> Sent;
	std::vector<InfantryTypeClass *> CrewTypes;
	mutable int CrewAsked = 0;
	int Crew = 0;
	CellStruct * Cells = OneCell;
	mutable int FoundationAsked = 0;
	mutable bool LastFoundationBib = true;
	int Refund = 0;
	int Destructions = 0;
	TechnoClass * LastDestroyer = reinterpret_cast<TechnoClass *>(1);
	int Selects = 0;
};

// A passenger recording what it is told.
class Rider : public FakeInfantry
{
public:
	~Rider() override { ++Deleted; }
	bool Unlimbo(CoordStruct const & coords, DirType facing) override
	{
		InitWhenPut = Unsorted::ScenarioInit;
		return FakeInfantry::Unlimbo(coords, facing);
	}
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		++Scatters;
		LastScatter = coords;
		LastScatterFlags[0] = ignoreMission;
		LastScatterFlags[1] = ignoreDestination;
	}
	void RegisterDestruction(TechnoClass * destroyer) override
	{
		++Destructions;
		LastDestroyer = destroyer;
	}
	void QueueMission(Mission mission, bool start) override
	{
		++Queued;
		LastQueued = mission;
		LastQueuedStart = start;
	}
	static inline int Deleted = 0;
	int InitWhenPut = -1;
	int Scatters = 0;
	CoordStruct LastScatter{-1, -1, -1};
	bool LastScatterFlags[2] = {};
	int Destructions = 0;
	TechnoClass * LastDestroyer = reinterpret_cast<TechnoClass *>(1);
	int Queued = 0;
	Mission LastQueued = Mission::None;
	bool LastQueuedStart = true;
};

// An upgrade whose CreateObject makes a recording building (already
// retired: no type, no owner, in limbo) with a fixed refund.
class UpgradePiece : public FakeBuilding
{
public:
	~UpgradePiece() override { ++Deleted; }
	int GetRefund() const override { return 150; }
	static inline int Deleted = 0;
};

class UpgradeType : public BuildingTypeClass
{
public:
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		++Made;
		LastOwner = owner;
		UpgradePiece * const piece = new UpgradePiece();
		piece->InLimbo = true;
		return piece;
	}
	int Made = 0;
	HouseClass * LastOwner = nullptr;
};

// Never destroyed (static never-unregistering objects): their
// destructors would announce themselves after the notification lists are
// gone.
HouseTypeClass & country = *new HouseTypeClass();
HouseClass & house = *new HouseClass();
BuildingTypeClass & type = *new BuildingTypeClass();
UnitTypeClass & vehicleType = *new UnitTypeClass();
InfantryTypeClass & engineerType = *new InfantryTypeClass();
InfantryTypeClass & rifleType = *new InfantryTypeClass();
// Never destroyed: its destructor would announce itself after the
// notification lists are gone (a static never-unregistering object).
Seller & building = *new Seller();

void Prepare(int status)
{
	world->Reset();
	// The occupation bits the real soldiers of earlier cases left (Reset
	// keeps them).
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world->At(x, y).OccupationFlags = 0;
			world->At(x, y).AltOccupationFlags = 0;
		}
	}
	building.Clear();
	building.Type = &type;
	building.Owner = &house;
	building.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	building.Health = 100;
	building.IsAlive = true;
	building.InLimbo = false;
	building.MissionStatus = status;
	building.IsReadyToCommence = true;
	building.IsTether = false;
	building.ArchiveTarget = nullptr;
	building.SlaveManager = nullptr;
	building.IsSelected = false;
	building.NoCrew = false;
	building.Crew = 0;
	building.CrewTypes.clear();
	type.UndeploysInto = nullptr;
	type.Artillary = false;
	type.TickTank = false;
	type.ConstructionYard = false;
	type.LaserFencePost = false;
	type.CloakGenerator = false;
	type.InfantryAbsorb = false;
	type.UnitAbsorb = false;
	type.Shape = Foundation::_1x1;
	house.RecheckTechTree = false;
	house.RecheckPower = false;
	house.RecheckRadar = false;
}

// What UnInit leaves behind is put back (the building is a static that
// goes on being used).
struct KeepDestroyed
{
	int Count = DestroyedObjects.Count;
	~KeepDestroyed()
	{
		DestroyedObjects.Count = Count;
		building.IsAlive = true;
	}
};

void Test_StartSale()
{
	Prepare(0);
	FakeAnim fire;
	building.DamageFireAnims[3] = &fire;
	int const answer = building.BuildingClass::Mission_Selling();
	CheckIs("start: answer 1", answer, 1);
	Check("start: the repair dropped (SetRepairState(0))", building.RepairStates == 1 && building.LastRepairState == 0);
	Check("start: a sale keeps its target, says nothing", building.TargetsSet == 0 && building.Voices == 0);
	Check("start: NotifyLeave (23) to each link", building.Sent == std::vector<int>{23});
	Check("start: the damage fire out and forgotten", fire.UnInits == 1 && building.DamageFireAnims[3] == nullptr);
	Check("start: not ready", !building.IsReadyToCommence);
	CheckIs("start: status 1", building.MissionStatus, 1);
}

// The slave manager's move (SlaveManagerClass::Relocate, 0x6B0DB0, real
// since wave 22a) is seen on a manager owned by a vehicle (not a
// building): it queues the owner's Guard and turns Ready with its last
// scan at the current frame; otherwise it stays Working with its last
// scan at 7. (Without an owner the executable queues Guard through null:
// see FIX SlaveRelocateNoOwner.)
SlaveManagerClass * const manager = new SlaveManagerClass;

void ArmManager()
{
	manager->State = SlaveManagerClass::Working;
	manager->LastScanFrame = 7;
}

bool Moved()
{
	return manager->State == SlaveManagerClass::Ready && manager->LastScanFrame == Unsorted::CurrentFrame;
}

void Test_StartPackUp()
{
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 123;
	FakeUnit miner;
	miner.Owner = &house;
	manager->Owner = &miner;

	// An Artillary that may pack up: its target goes, it says VoiceDeploy
	// (no DeploySound: -1). A slave miner's base sent to an ore cell (7, 7):
	// the manager moves on.
	Prepare(0);
	type.UndeploysInto = &vehicleType;
	type.Artillary = true;
	building.SlaveManager = manager;
	world->At(7, 7).Land = LandType::Tiberium;
	building.ArchiveTarget = &world->At(7, 7);
	ArmManager();
	building.BuildingClass::Mission_Selling();
	Check("pack-up: Artillary drops its target", building.TargetsSet == 1 && building.LastTargetSet == nullptr);
	CheckIs("pack-up: VoiceDeploy", building.Voices, 1);
	Check("pack-up: the slave manager moves on", Moved());
	Check("pack-up: then as a sale (NotifyLeave, status 1)", building.Sent == std::vector<int>{23}
		&& building.MissionStatus == 1);

	// A TickTank drops its target too; the ore cell its own: no move.
	Prepare(0);
	type.UndeploysInto = &vehicleType;
	type.TickTank = true;
	building.SlaveManager = manager;
	world->At(5, 5).Land = LandType::Tiberium;
	building.ArchiveTarget = &world->At(5, 5);
	ArmManager();
	building.BuildingClass::Mission_Selling();
	Check("pack-up: TickTank drops its target", building.TargetsSet == 1);
	Check("pack-up: its own cell: no move", !Moved());

	// Neither: the target kept; a cell that is not ore: no move.
	Prepare(0);
	type.UndeploysInto = &vehicleType;
	building.SlaveManager = manager;
	building.ArchiveTarget = &world->At(7, 7);
	ArmManager();
	building.BuildingClass::Mission_Selling();
	Check("pack-up: no Artillary, no TickTank: target kept", building.TargetsSet == 0 && building.Voices == 1);
	Check("pack-up: clear ground: no move", !Moved());

	// No slave manager: no move.
	Prepare(0);
	world->At(7, 7).Land = LandType::Tiberium;
	building.ArchiveTarget = &world->At(7, 7);
	ArmManager();
	building.BuildingClass::Mission_Selling();
	Check("no manager: no move", !Moved());

	// A construction yard in the campaign may not pack up: no target
	// dropped, no voice.
	Prepare(0);
	type.UndeploysInto = &vehicleType;
	type.ConstructionYard = true;
	type.Artillary = true;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	building.BuildingClass::Mission_Selling();
	Check("yard in the campaign: as a sale", building.TargetsSet == 0 && building.Voices == 0
		&& building.MissionStatus == 1);
	SessionClass::Instance.GameMode = savedMode;
	building.SlaveManager = nullptr;
	building.ArchiveTarget = nullptr;
	manager->Owner = nullptr;
	Unsorted::CurrentFrame = savedFrame;
}

void Test_UpgradeSale()
{
	Prepare(0);
	static UpgradeType upgrade;
	upgrade.SuperWeapon = -1;
	upgrade.Turret = false;
	building.UpgradeLevel = 1;
	building.Upgrades[0] = &upgrade;
	building.IsOwnedByCurrentPlayer = true;
	house.Balance = 1000;
	UpgradePiece::Deleted = 0;
	int const answer = building.BuildingClass::Mission_Selling();
	CheckIs("upgrade: answer 1", answer, 1);
	Check("upgrade: one made for the owner and deleted", upgrade.Made == 1 && upgrade.LastOwner == &house
		&& UpgradePiece::Deleted == 1);
	CheckIs("upgrade: its refund paid", house.Balance, 1150);
	Check("upgrade: taken off", building.UpgradeLevel == 0 && building.Upgrades[0] == nullptr);
	Check("upgrade: power and radar rechecked", house.RecheckPower && house.RecheckRadar);
	Check("upgrade: Guard queued", building.QueuedMission == Mission::Guard);
	Check("upgrade: nothing else (no link told, status 0)", building.Sent.empty() && building.MissionStatus == 0
		&& building.IsReadyToCommence);
	building.IsOwnedByCurrentPlayer = false;
	building.QueuedMission = Mission::None;
}

void Test_Tethered()
{
	Prepare(1);
	building.IsTether = true;
	building.Crew = 2;
	building.CrewTypes = {&rifleType, &rifleType};
	CheckIs("tethered: answer 1", building.BuildingClass::Mission_Selling(), 1);
	Check("tethered: NotifyUnlink (3) to each link, nothing more", building.Sent == std::vector<int>{3}
		&& building.CrewAsked == 0 && building.FoundationAsked == 0 && building.MissionStatus == 1);
}

void Test_Passengers()
{
	// Two passengers of a bio reactor (InfantryAbsorb) come out at the
	// building on its cell's height, facing as the building (0x4000: 64 of
	// 256); a computer house's go hunting. The first was not yet counted
	// as the house's infantry; the second was.
	Prepare(1);
	type.InfantryAbsorb = true;
	house.IsHumanPlayer = false;
	house.OwnedInfantry = 3;
	DirStruct east{};
	east.Raw = 0x4000;
	building.PrimaryFacing.SetCurrent(east);
	Rider * const first = new Rider();
	Rider * const second = new Rider();
	first->Owner = &house;
	second->Owner = &house;
	second->CountedAsOwnedSpecial = true;
	first->Absorbed = true;
	second->Absorbed = true;
	building.OnBridge = true;
	building.Passengers.AddPassenger(second);
	building.Passengers.AddPassenger(first);
	building.Cells = PassengerCells;
	building.IsSelected = true;
	Rider::Deleted = 0;
	CoordStruct centre;
	int const z = world->At(5, 5).GetCoords(&centre)->Z;
	building.BuildingClass::Mission_Selling();
	Check("passengers: all out", building.Passengers.NumPassengers == 0);
	for (Rider * rider : {first, second}) {
		Check("passenger: put down at the building, its cell's height", rider->Unlimbos == 1
			&& rider->LastUnlimboCoords == CoordStruct{5 * 256 + 128, 5 * 256 + 128, z});
		CheckIs("passenger: facing 64", static_cast<int>(rider->LastUnlimboFacing), 64);
		CheckIs("passenger: a scenario being set up while it is put down", rider->InitWhenPut, 1);
		Check("passenger: on the bridge as the building", rider->OnBridge);
		Check("passenger: no longer absorbed", !rider->Absorbed && rider->CountedAsOwnedSpecial);
		Check("passenger: scattered from nowhere (true, false)", rider->Scatters == 1
			&& rider->LastScatter == CoordStruct{0, 0, 0} && rider->LastScatterFlags[0] && !rider->LastScatterFlags[1]);
		Check("passenger: a computer's hunts", rider->Queued == 1 && rider->LastQueued == Mission::Hunt
			&& !rider->LastQueuedStart);
	}
	CheckIs("passengers: counted once more where not yet counted", house.OwnedInfantry, 4);
	CheckIs("passengers: none deleted", Rider::Deleted, 0);
	Check("passengers: then NotifyUnlink, status 2, not ready", building.Sent == std::vector<int>{3}
		&& building.MissionStatus == 2 && !building.IsReadyToCommence);
	CheckIs("passengers: selected again", building.Selects, 1);
	CheckIs("passengers: the scenario count back", Unsorted::ScenarioInit, 0);
	building.Cells = OneCell;
	CheckIs("passengers: the foundation asked twice (no bib)", building.FoundationAsked, 2);
	Check("passengers: no bib", !building.LastFoundationBib);

	// A human house's: no mission. A passenger that cannot be put down
	// and every passenger of a building with NoCrew dies (no source) and
	// is deleted.
	Prepare(1);
	type.UnitAbsorb = true;
	house.IsHumanPlayer = true;
	Rider * const placed = new Rider();
	Rider * const refused = new Rider();
	placed->Owner = &house;
	refused->Owner = &house;
	refused->UnlimboResult = false;
	building.Passengers.AddPassenger(refused);
	building.Passengers.AddPassenger(placed);
	building.Cells = PassengerCells;
	Rider::Deleted = 0;
	building.BuildingClass::Mission_Selling();
	building.Cells = OneCell;
	Check("human: put down, no mission", placed->Unlimbos == 1 && placed->Queued == 0 && placed->Scatters == 1);
	CheckIs("refused: deleted", Rider::Deleted, 1);
	delete placed;

	Prepare(1);
	type.InfantryAbsorb = true;
	building.NoCrew = true;
	Rider * const doomed = new Rider();
	doomed->Owner = &house;
	building.Passengers.AddPassenger(doomed);
	Rider::Deleted = 0;
	building.BuildingClass::Mission_Selling();
	CheckIs("NoCrew: the passenger deleted", Rider::Deleted, 1);
	Check("NoCrew: all out", building.Passengers.NumPassengers == 0);
	house.IsHumanPlayer = false;
}

void Test_Crew()
{
	// Three of the crew: an Engineer, then (an Engineer asked again until
	// another comes) two riflemen; GetCrew is asked six times. Each soldier
	// is put down on the building's one foundation cell, scattered and sent
	// moving; the Engineer type is Nominal, so that soldier is a
	// technician.
	Prepare(1);
	building.Crew = 3;
	building.CrewTypes = {&engineerType, &engineerType, &rifleType, &engineerType, &engineerType, &rifleType};
	int const before = InfantryClass::Array.Count;
	// The soldiers' constructors make their types' locomotors (in the game
	// one is always registered); without one Unlimbo's Mark asks the
	// missing locomotor its layer and the executable raises E_POINTER
	// (FootClass::InWhichLayer 0x4DB7E0, FIX FootLayerNoLocomotor).
	Platform_RegisterComClass(engineerType.Locomotor, MakeStandInLocomotor);
	Platform_RegisterComClass(rifleType.Locomotor, MakeStandInLocomotor);
	Game::IsActive = true;
	building.BuildingClass::Mission_Selling();
	Game::IsActive = false;
	Platform_ClearComClasses();
	CheckIs("crew: GetCrew asked six times", building.CrewAsked, 6);
	CheckIs("crew: three soldiers", InfantryClass::Array.Count, before + 3);
	if (InfantryClass::Array.Count == before + 3) {
		InfantryTypeClass * const expected[3] = {&engineerType, &rifleType, &rifleType};
		for (int i = 0; i < 3; ++i) {
			InfantryClass * const soldier = InfantryClass::Array.Items[before + i];
			Check("crew: of the type asked", soldier->Type == expected[i]);
			Check("crew: the owner's, put down", soldier->Owner == &house && !soldier->InLimbo);
			Check("crew: on the foundation cell (5, 5)", soldier->Location.X / 256 == 5 && soldier->Location.Y / 256 == 5);
			Check("crew: sent moving", soldier->QueuedMission == Mission::Move);
			Check("crew: a technician only from a Nominal type", soldier->Technician == (i == 0));
		}
	}
	CheckIs("crew: the scenario count back", Unsorted::ScenarioInit, 0);
	CheckIs("crew: status 2", building.MissionStatus, 2);
}

void Test_NotReady()
{
	Prepare(2);
	building.IsReadyToCommence = false;
	house.RecheckTechTree = false;
	CheckIs("not ready: answer 1", building.BuildingClass::Mission_Selling(), 1);
	Check("not ready: nothing done", !house.RecheckTechTree && building.TargetsSet == 0 && building.Limbos == 0
		&& building.MissionStatus == 2);
}

void Test_SaleDone()
{
	KeepDestroyed keep;
	Prepare(2);
	static TiberiumClass ore;
	static TiberiumClass gems;
	ore.Value = 25;
	gems.Value = 100;
	TiberiumClass * ores[2] = {&ore, &gems};
	TiberiumClass ** const savedOres = TiberiumClass::Array.Items;
	int const savedCount = TiberiumClass::Array.Count;
	TiberiumClass::Array.Items = ores;
	TiberiumClass::Array.Count = 2;
	country.IncomeMult = 1.0f;
	house.Balance = 1000;
	house.PointTotal = 0;
	building.Refund = 300;
	building.Tiberium.AddAmount(2.5f, 0);
	building.Tiberium.AddAmount(0.75f, 1);
	building.OwnerCountryIndex = 0;
	type.CloakGenerator = true;
	type.CloakRadiusInCells = 5;
	building.CloakRadius = 0;
	building.HasCloakingData = 1;
	building.NeedsRedraw = false;
	CheckIs("sold: answer 1", building.BuildingClass::Mission_Selling(), 1);
	Check("sold: the owner rechecks its tech tree, the target goes", house.RecheckTechTree
		&& building.TargetsSet == 1 && building.LastTargetSet == nullptr);
	CheckIs("sold: the country index gone", building.OwnerCountryIndex, -1);
	Check("sold: its destruction registered (no source)", building.Destructions == 1
		&& building.LastDestroyer == nullptr);
	// 1000 + 300; the ore 2.5 -> 2 units of 25, the gems 0.75 -> 0.
	CheckIs("sold: refund and whole ore units", house.Balance, 1350);
	CheckIs("sold: the score for the ore (5 a unit)", house.PointTotal, 10);
	Check("sold: the storage empty", building.Tiberium.GetAmount(0) == 0.0f && building.Tiberium.GetAmount(1) == 0.0f);
	Check("sold: in limbo twice (Limbo, then UnInit's)", building.Limbos == 2 && building.UnInits == 1);
	Check("sold: no disappearance", building.Disappears == 0);
	Check("sold: the cloak taken back (-1, radius 1 kept as quirk)", building.HasCloakingData == -1
		&& building.CloakRadius == 1 && building.NeedsRedraw && building.CloakUpdates == 1);
	TiberiumClass::Array.Items = savedOres;
	TiberiumClass::Array.Count = savedCount;
	type.CloakGenerator = false;
}

// A vehicle whose SetTarget keeps the target, as the real one does, and
// remembers each one.
class Aimer : public FakeUnit
{
public:
	void SetTarget(AbstractClass * target) override
	{
		FakeUnit::SetTarget(target);
		Targets.push_back(target);
		Target = target;
	}
	std::vector<AbstractClass *> Targets;
};

bool Aimed(Aimer const & aimer, AbstractClass const * target)
{
	for (AbstractClass const * one : aimer.Targets) {
		if (one == target) {
			return true;
		}
	}
	return false;
}

void Test_PackUp()
{
	// The vehicle (speed type 0) must be able to stand on clear ground.
	float & clearCost = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0];
	float const savedCost = clearCost;
	clearCost = 1.0f;
	// The vehicle's constructor makes its type's locomotor (in the game one
	// is always registered); without one Unlimbo's Mark asks the missing
	// locomotor its layer and the executable raises E_POINTER
	// (FootClass::InWhichLayer 0x4DB7E0, FIX FootLayerNoLocomotor).
	Platform_RegisterComClass(vehicleType.Locomotor, MakeStandInLocomotor);
	// An Artillary not at its start facings turns first: nothing made.
	{
		KeepDestroyed keep;
		Prepare(2);
		type.UndeploysInto = &vehicleType;
		type.Artillary = true;
		type.BarrelStartPitch = 0x110; // low byte 0x10
		type.field_ED8 = 0x20;
		DirStruct zero{};
		building.BarrelFacing.SetCurrent(zero);
		building.PrimaryFacing.SetCurrent(zero);
		int const before = UnitClass::Array.Count;
		CheckIs("turning: answer 1", building.BuildingClass::Mission_Selling(), 1);
		Check("turning: barrel and body turn to 0x1000 and 0x2000", building.BarrelFacing.DesiredFacing.Raw == 0x1000
			&& building.PrimaryFacing.DesiredFacing.Raw == 0x2000);
		Check("turning: nothing made, nothing gone", UnitClass::Array.Count == before && building.Disappears == 0
			&& building.UnInits == 0);
	}

	// At its facings: the vehicle is made at the building with its share
	// of health (100 of 400: a quarter of 200), the group, veterancy,
	// barrel facing and queued voice; whoever targeted the building (alive,
	// not the building) targets the vehicle; the building disappears.
	{
		KeepDestroyed keep;
		Prepare(2);
		type.UndeploysInto = &vehicleType;
		type.Artillary = true;
		type.Strength = 400;
		building.Health = 100;
		building.Group = 7;
		building.Veterancy.Veterancy = 1.5f;
		building.QueuedVoiceIndex = 5;
		building.unknown_4F4 = 6;
		DirStruct barrel{};
		barrel.Raw = 0x1000;
		DirStruct body{};
		body.Raw = 0x2000;
		building.BarrelFacing.SetCurrent(barrel);
		building.PrimaryFacing.SetCurrent(body);
		Aimer attacker;
		Aimer bystander;
		Aimer corpse;
		attacker.Target = &building;
		attacker.IsAlive = true;
		bystander.Target = &world->At(3, 3);
		bystander.IsAlive = true;
		corpse.Target = &building;
		corpse.IsAlive = false;
		building.Target = &building; // the building itself is left out
		TechnoClass * items[4] = {&attacker, &bystander, &corpse, &building};
		int before = UnitClass::Array.Count;
		{
			LentArray<TechnoClass *> lent(TechnoClass::Array, items, 4);
			attacker.TargetsSet = 0;
			corpse.TargetsSet = 0;
			bystander.TargetsSet = 0;
			Game::IsActive = true;
			CheckIs("packed: answer 1", building.BuildingClass::Mission_Selling(), 1);
			Game::IsActive = false;
		}
		building.Target = nullptr;
		CheckIs("packed: one vehicle", UnitClass::Array.Count, before + 1);
		if (UnitClass::Array.Count == before + 1) {
			UnitClass * const unit = UnitClass::Array.Items[before];
			Check("packed: the UndeploysInto type, the owner's, put down", unit->Type == &vehicleType
				&& unit->Owner == &house && !unit->InLimbo);
			Check("packed: at the building", unit->Location.X == 5 * 256 + 128 && unit->Location.Y == 5 * 256 + 128);
			Check("packed: a quarter of 200", unit->Health == 50 && unit->EstimatedHealth == 50);
			Check("packed: group and veterancy", unit->Group == 7 && unit->Veterancy.Veterancy == 1.5f);
			CheckIs("packed: the barrel at the start pitch", unit->BarrelFacing.Current().Raw, 0x1000);
			Check("packed: the queued voice moved over", unit->QueuedVoiceIndex == 5 && unit->unknown_4F4 == 6
				&& building.QueuedVoiceIndex == static_cast<unsigned>(-1) && building.unknown_4F4 == static_cast<unsigned>(-1));
			// (The building's UnInit then announces it gone: a techno
			// still aiming at it drops it, which is not this function's.)
			Check("packed: the attacker takes the vehicle", attacker.Targets.size() == 1 && attacker.Targets[0] == unit);
			Check("packed: the dead and the uninvolved not", !Aimed(corpse, unit) && bystander.Targets.empty());
		}
		Check("packed: the building gone (Disappear(true), UnInit)", building.Disappears == 1
			&& building.LastDisappearPermanent && building.UnInits == 1);
		Check("packed: no refund, no destruction", building.Destructions == 0);
		Check("packed: the target dropped first", building.TargetsSet == 1 && building.LastTargetSet == nullptr);
		attacker.Target = nullptr;
		corpse.Target = nullptr;
		bystander.Target = nullptr;
	}

	// A foundation 3 wide: the vehicle one cell down and right of the
	// location's cell, in its middle; full health; no Artillary.
	{
		KeepDestroyed keep;
		Prepare(2);
		type.UndeploysInto = &vehicleType;
		type.Shape = Foundation::_3x2;
		type.Strength = 400;
		building.Health = 400;
		int const before = UnitClass::Array.Count;
		Game::IsActive = true;
		building.BuildingClass::Mission_Selling();
		Game::IsActive = false;
		CheckIs("wide: one vehicle", UnitClass::Array.Count, before + 1);
		if (UnitClass::Array.Count == before + 1) {
			UnitClass * const unit = UnitClass::Array.Items[before];
			Check("wide: in cell (6, 6)", unit->Location.X == 6 * 256 + 128 && unit->Location.Y == 6 * 256 + 128);
			CheckIs("wide: all of 200", unit->Health, 200);
		}
		type.Shape = Foundation::_1x1;
	}
	clearCost = savedCost;
	Platform_ClearComClasses();
}

} // namespace

int main()
{
	RulesToTheEnd();
	// The building registered as a listener in its constructor (this
	// file's static initializer); the library's initializer of the list
	// empties it when it runs later (the native link order) and keeps it
	// when it ran first (the Windows one). The cases are written for a
	// building that hears no announcement: it is taken off in both.
	{
		DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidObject.Array;
		int const index = listeners.FindItemIndex(static_cast<AbstractClass *>(&building));
		if (index != -1) {
			listeners.RemoveItem(index);
		}
	}
	static World theWorld;
	world = &theWorld;
	country.ArrayIndex = 0;
	house.Type = &country;
	house.ArrayIndex = 0;
	type.Strength = 100;
	type.DeploySound = -1;
	vehicleType.ArrayIndex = 0;
	vehicleType.Strength = 200;
	engineerType.ArrayIndex = 0;
	engineerType.Engineer = true;
	engineerType.Nominal = true;
	rifleType.ArrayIndex = 1;
	Test_StartSale();
	Test_StartPackUp();
	Test_UpgradeSale();
	Test_Tethered();
	Test_Passengers();
	Test_NotReady();
	Test_SaleDone();
	Test_Crew();
	Test_PackUp();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
