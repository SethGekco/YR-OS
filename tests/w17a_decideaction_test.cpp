// The mouse action over the battlefield without the cursor (wave 17a):
// DisplayClass::DecideAction and the superweapon type's own answer it asks
// for (SuperWeaponTypeClass::MouseOverObject, slot 27), on the wave 10a
// world. Expected values by hand from the disassembly. The objects answer
// CanBeSelected, CanBeRepaired, CanBeSold and IsStrange as each case sets
// them (those slots are tested elsewhere); the houses, the cells, the
// planning paths, the beacons, the keys and the superweapon types are
// the converted code's own.
// VERIFIES 0x692610
// VERIFIES 0x6CEF80
#include "w10a_world.h"

#include "beacon/beaconclass.h"
#include "beacon/beaconmanagerclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "game/gameoptionsclass.h"
#include "game/initialvalues.h"
#include "infantrytype/infantrytypeclass.h"
#include "map/waypointpathclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "platform/keyboard.h"
#include "session/sessionclass.h"
#include "super/superweapontypeclass.h"

using namespace W10a;

namespace {

// The answers each case sets, and what a selected object was asked.
template<class Base>
struct Answering : Base
{
	using Base::Base;
	bool CanBeSelected() const override { return Selectable; }
	bool CanBeRepaired() const override { return Repairable; }
	bool CanBeSold() const override { return Sellable; }
	bool IsStrange() const override { return Strange; }
	int MouseOverCell(CellStruct const * cell, bool checkFog, bool ignoreForce) const override
	{
		AskedCell = *cell;
		AskedFog = checkFog;
		AskedForce = ignoreForce;
		return 3;
	}
	int MouseOverObject(ObjectClass const * object, bool ignoreForce) const override
	{
		AskedObject = object;
		AskedForce = ignoreForce;
		return 5;
	}

	bool Selectable = true;
	bool Repairable = false;
	bool Sellable = false;
	bool Strange = false;
	mutable CellStruct AskedCell{-9, -9};
	mutable bool AskedFog = false;
	mutable bool AskedForce = true;
	mutable ObjectClass const * AskedObject = nullptr;
};

using Thing = Answering<FakeObject>;
using Techno = Answering<FakeTechno>;
using Plant = Answering<FakeBuilding>;

struct Scene
{
	explicit Scene(World & world)
	{
		world.Rules.MaxWaypointPathLength = 12;
		player = new HouseClass; // kept: the executable's houses live on
		player->ArrayIndex = 2;
		player->IsHumanPlayer = true;
		enemy = new HouseClass;
		enemy->ArrayIndex = 3;
		houses[2] = player;
		houses[3] = enemy;
		HouseClass::ArrayItems = houses;
		HouseClass::ArrayCount = 4;
		HouseClass::CurrentPlayer = player;
		SessionClass::Instance.GameMode = 0; // a campaign: control is IsHumanPlayer
		// Path 4: its first waypoint in the cell (3, 9), its second in (5, 5).
		player->PlanningPaths[4] = new WaypointPathClass(4);
		player->PlanningPaths[4]->Waypoints.AddItem(WaypointClass{3 * 256 + 10, 9 * 256 + 10, 0});
		player->PlanningPaths[4]->Waypoints.AddItem(WaypointClass{5 * 256 + 128, 5 * 256 + 200, 0});
		player->SelectedPathIndex = -1;

		thing.Owner = player;
		techno.TypePtr = &infantryType;
		techno.Owner = enemy;
		plant.Type = &buildingType;
		plant.Owner = player;
		plant.IsOwnedByCurrentPlayer = true;
		buildingType.TogglePower = true;
		buildingType.Drain = 10;

		wall = new OverlayTypeClass("WALL"); // kept
		wall->Wall = true;
		CellClass * const walled = MapClass::Instance.GetCellAt(CellStruct{6, 6});
		walled->OverlayTypeIndex = wall->ArrayIndex;
		walled->WallOwnerIndex = 2;

		supers[0].Action = 0x14;
		supers[1].Action = 0x15;
		supers[1].Type = 10;
		superItems[0] = &supers[0];
		superItems[1] = &supers[1];
		SuperWeaponTypeClass::ArrayItems = superItems;
		SuperWeaponTypeClass::ArrayCount = 2;

		GameOptionsClass::Instance.KeyForceSelect1 = 0x11;
		GameOptionsClass::Instance.KeyForceSelect2 = 0x12;
	}

	~Scene()
	{
		ObjectClass::CurrentObjects.Clear();
		SuperWeaponTypeClass::ArrayItems = nullptr;
		SuperWeaponTypeClass::ArrayCount = 0;
		HouseClass::ArrayItems = nullptr;
		HouseClass::ArrayCount = 0;
		HouseClass::CurrentPlayer = nullptr;
		Retire(plant);
	}

	// Every mode off, nothing selected, no beacon, no key down.
	void Fresh()
	{
		ObjectClass::CurrentObjects.Clear();
		DisplayClass & display = DisplayClass::Instance;
		display.RepairMode = false;
		display.SellMode = false;
		display.PowerToggleMode = false;
		display.PlanningMode = false;
		display.PlaceBeaconMode = false;
		display.CurrentSWTypeIndex = -1;
		display.unknown_11BC = nullptr;
		display.CurrentBuildingType = nullptr;
		BeaconManagerClass::Instance.AllocatedCount = 0;
		BeaconManagerClass::Instance.Beacons[0][0] = nullptr;
		Platform::Keyboard_AsyncStates[0x11] = 0;
		Platform::Keyboard_AsyncStates[0x12] = 0;
		player->SelectedPathIndex = -1;
		for (Thing * object : {&thing, &other}) {
			object->Selectable = true;
			object->Repairable = false;
			object->Sellable = false;
			object->Strange = false;
		}
		techno.IsOwnedByCurrentPlayer = false;
		techno.CloakState = 0;
		techno.Spawned = false;
		infantryType.Invisible = false;
		plant.Translucency = 0;
		plant.IsFogged = false;
		plant.IsOwnedByCurrentPlayer = true;
		plant.Owner = player;
		plant.Sellable = false;
		plant.Strange = false;
		buildingType.Powered = false;
		buildingType.Drain = 10;
		for (int y = 0; y < World::Side; ++y) {
			for (int x = 0; x < World::Side; ++x) {
				CellClass * const cell = MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(x), static_cast<short>(y)});
				cell->AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped);
				cell->SensorsOfHouses[2] = 0;
			}
		}
	}

	HouseClass * houses[4] = {};
	HouseClass * player = nullptr;
	HouseClass * enemy = nullptr;
	InfantryTypeClass infantryType;
	BuildingTypeClass buildingType;
	OverlayTypeClass * wall = nullptr;
	Thing thing{AbstractType::Terrain};
	Thing other{AbstractType::Terrain};
	Techno techno{AbstractType::Unit};
	Plant plant;
	SuperWeaponTypeClass supers[2]{};
	SuperWeaponTypeClass * superItems[2] = {};
};

Scene * scene = nullptr;

CellStruct const plain{6, 5};   // nothing there
CellStruct const marked{5, 5};  // path 4's second waypoint
CellStruct const first{3, 9};   // path 4's first waypoint
CellStruct const walled{6, 6};  // the player's wall

int Decide(CellStruct const & cell, ObjectClass * object, unsigned flags = 0)
{
	return DisplayClass::Instance.DecideAction(cell, object, flags);
}

void TestSelection()
{
	scene->Fresh();
	Thing & doer = scene->other;
	ObjectClass::CurrentObjects.AddItem(&doer);
	Check("selection: over an object, the doer's answer", Decide(plain, &scene->thing) == 5
		&& doer.AskedObject == &scene->thing && !doer.AskedForce);
	Check("selection: over a cell, the doer's answer", Decide(plain, nullptr, 0x101) == 3
		&& doer.AskedCell.X == 6 && doer.AskedCell.Y == 5 && doer.AskedFog && !doer.AskedForce);
	Check("selection: only the low byte of the flags", Decide(plain, nullptr, 0x100) == 3 && !doer.AskedFog);
	// Even while placing a building.
	DisplayClass::Instance.CurrentBuildingType = &scene->buildingType;
	Check("selection: placing, still the doer's", Decide(plain, nullptr) == 3);
	ObjectClass::CurrentObjects.Clear();
}

void TestSelect()
{
	scene->Fresh();
	Check("select: nothing, nothing", Decide(plain, nullptr) == 0);
	Check("select: a selectable object", Decide(plain, &scene->thing) == 7);
	scene->thing.Selectable = false;
	Check("select: not selectable", Decide(plain, &scene->thing) == 0);

	// A techno not the player's: cloaked on a cell the player does not
	// sense, or of an Invisible type, is not told apart.
	Techno & techno = scene->techno;
	techno.Location = CoordStruct{6 * 256 + 128, 5 * 256 + 128, 0};
	Check("select: an enemy techno", Decide(plain, &techno) == 7);
	techno.CloakState = 2;
	Check("select: cloaked, not sensed", Decide(plain, &techno) == 0);
	MapClass::Instance.GetCellAt(plain)->SensorsOfHouses[2] = 1;
	Check("select: cloaked, sensed", Decide(plain, &techno) == 7);
	scene->infantryType.Invisible = true;
	Check("select: cloaked, sensed, Invisible", Decide(plain, &techno) == 0);
	techno.CloakState = 0;
	Check("select: Invisible", Decide(plain, &techno) == 0);
	techno.IsOwnedByCurrentPlayer = true;
	Check("select: the player's own, Invisible", Decide(plain, &techno) == 7);
	techno.Spawned = true;
	Check("select: spawned", Decide(plain, &techno) == 0);

	// A building: fogged, not; an enemy one at translucency 15 only on a
	// sensed cell.
	scene->Fresh();
	Plant & plant = scene->plant;
	plant.Location = CoordStruct{5 * 256 + 128, 6 * 256 + 128, 0};
	Check("select: a building", Decide(plain, &plant) == 7);
	plant.IsFogged = true;
	Check("select: a fogged building", Decide(plain, &plant) == 0);
	plant.IsFogged = false;
	plant.Translucency = 15;
	Check("select: the player's, translucent", Decide(plain, &plant) == 7);
	plant.IsOwnedByCurrentPlayer = false;
	Check("select: an enemy's, translucent, not sensed", Decide(plain, &plant) == 0);
	MapClass::Instance.GetCellAt(CellStruct{5, 6})->SensorsOfHouses[2] = 1;
	Check("select: an enemy's, translucent, sensed", Decide(plain, &plant) == 7);
	plant.Translucency = 14;
	MapClass::Instance.GetCellAt(CellStruct{5, 6})->SensorsOfHouses[2] = 0;
	Check("select: an enemy's, 14", Decide(plain, &plant) == 7);
}

void TestBeacon()
{
	scene->Fresh();
	BeaconClass beacon;
	beacon.Coord = CoordStruct{6 * 256 + 128 + 100, 5 * 256 + 128, 0};
	BeaconManagerClass & beacons = BeaconManagerClass::Instance;
	beacons.Beacons[0][0] = &beacon;
	beacons.AllocatedCount = 1;
	Check("beacon: over one", Decide(plain, nullptr) == 0x3D);
	Check("beacon: over one, past the select", Decide(plain, &scene->thing) == 0x3D);
	beacon.Coord.X += 28;
	Check("beacon: 128 off", Decide(plain, nullptr) == 0);
	// The cell's level times 104 (0xB056C0) is the height asked.
	beacon.Coord = CoordStruct{6 * 256 + 128, 5 * 256 + 128, 2 * 104};
	Check("beacon: the level constant", InitialValues::g_b056c0 == 104);
	Check("beacon: level 0, 208 below", Decide(plain, nullptr) == 0);
	MapClass::Instance.GetCellAt(plain)->Level = 2;
	Check("beacon: level 2", Decide(plain, nullptr) == 0x3D);
	MapClass::Instance.GetCellAt(plain)->Level = 0;
	// A hidden techno over the beacon: not asked.
	scene->techno.CloakState = 2;
	scene->techno.Location = CoordStruct{6 * 256 + 128, 5 * 256 + 128, 0};
	beacon.Coord = CoordStruct{6 * 256 + 128, 5 * 256 + 128, 0};
	Check("beacon: under a hidden techno, nothing", Decide(plain, &scene->techno) == 0);
	beacons.Beacons[0][0] = nullptr;
	beacons.AllocatedCount = 0;
}

void TestRepairAndPower()
{
	scene->Fresh();
	DisplayClass & display = DisplayClass::Instance;
	display.RepairMode = true;
	Check("repair: nothing, 0xF", Decide(plain, nullptr) == 0xF);
	Check("repair: not repairable, 0xF", Decide(plain, &scene->thing) == 0xF);
	scene->thing.Repairable = true;
	Check("repair: the player's, repairable", Decide(plain, &scene->thing) == 10);
	scene->thing.Owner = scene->enemy;
	Check("repair: an enemy's, 0xF", Decide(plain, &scene->thing) == 0xF);
	scene->thing.Owner = nullptr;
	Check("repair: no house, 0xF", Decide(plain, &scene->thing) == 0xF);
	scene->thing.Owner = scene->player;
	display.RepairMode = false;

	display.PowerToggleMode = true;
	Plant & plant = scene->plant;
	Check("power: nothing, 0x22", Decide(plain, nullptr) == 0x22);
	Check("power: not a building, 0x22", Decide(plain, &scene->thing) == 0x22);
	Check("power: the player's draining building", Decide(plain, &plant) == 0x21);
	scene->buildingType.Drain = 0;
	Check("power: no drain, not Powered", Decide(plain, &plant) == 0x22);
	scene->buildingType.Powered = true;
	Check("power: Powered", Decide(plain, &plant) == 0x21);
	scene->buildingType.TogglePower = false;
	Check("power: no TogglePower", Decide(plain, &plant) == 0x22);
	scene->buildingType.TogglePower = true;
	plant.Strange = true;
	Check("power: strange", Decide(plain, &plant) == 0x22);
	plant.Strange = false;
	plant.Selectable = false;
	Check("power: not selectable", Decide(plain, &plant) == 0x22);
	plant.Selectable = true;
	plant.Owner = scene->enemy;
	Check("power: an enemy's", Decide(plain, &plant) == 0x22);
	// Repair and power together: power's answer.
	plant.Owner = scene->player;
	display.RepairMode = true;
	Check("power: after repair", Decide(plain, &plant) == 0x21);
}

void TestPlanning()
{
	scene->Fresh();
	DisplayClass & display = DisplayClass::Instance;
	HouseClass * const player = scene->player;
	// Outside planning mode a waypoint under an otherwise empty answer
	// makes it 0x2C.
	Check("planning: off, over a waypoint", Decide(marked, nullptr) == 0x2C);
	Check("planning: off, over a selectable object on a waypoint", Decide(marked, &scene->thing) == 7);

	display.PlanningMode = true;
	Check("planning: no path selected", Decide(plain, nullptr) == 0x2B);
	player->SelectedPathIndex = 4;
	Check("planning: the path has room, a usable cell", Decide(plain, nullptr) == 0x2A);
	player->PlanningPaths[4]->CurrentWaypointIndex = 0;
	Check("planning: a current waypoint, no room", Decide(plain, nullptr) == 0x2B);
	player->PlanningPaths[4]->CurrentWaypointIndex = -1;
	Check("planning: over a waypoint", Decide(marked, nullptr) == 0x2E);
	Check("planning: over the first waypoint, no key", Decide(first, nullptr) == 0x2E);
	Platform::Keyboard_AsyncStates[0x12] = static_cast<short>(0x8000);
	Check("planning: force, the first (one after it)", Decide(first, nullptr) == 0x2F);
	Check("planning: force, the last (none after it)", Decide(marked, nullptr) == 0x2E);
	Platform::Keyboard_AsyncStates[0x12] = 0;
	Platform::Keyboard_AsyncStates[0x11] = static_cast<short>(0x8000);
	Check("planning: the other key", Decide(first, nullptr) == 0x2F);
	player->SelectedPathIndex = 3;
	player->PlanningPaths[3] = new WaypointPathClass(3);
	Check("planning: force, another path selected", Decide(first, nullptr) == 0x2E);
	player->SelectedPathIndex = 4;
	display.unknown_11BC = &player->PlanningPaths[4]->Waypoints.Items[0];
	Check("planning: moving a waypoint", Decide(first, nullptr) == 0x30 && Decide(plain, nullptr) == 0x30);
	display.unknown_11BC = nullptr;
	// Planning over power.
	display.PowerToggleMode = true;
	Check("planning: after power", Decide(plain, &scene->plant) == 0x2A);
	display.PowerToggleMode = false;
	display.PlanningMode = false;
}

void TestBeaconSellAndSuper()
{
	scene->Fresh();
	DisplayClass & display = DisplayClass::Instance;
	display.PlaceBeaconMode = true;
	Check("beacon mode: 0x3C", Decide(plain, &scene->thing) == 0x3C);
	display.PlanningMode = true;
	Check("beacon mode: after planning", Decide(plain, nullptr) == 0x3C);
	display.PlanningMode = false;
	display.PlaceBeaconMode = false;

	display.SellMode = true;
	Check("sell: a plain cell", Decide(plain, nullptr) == 0xE);
	Check("sell: the player's wall", Decide(walled, nullptr) == 0xC);
	MapClass::Instance.GetCellAt(walled)->AltFlags &= ~static_cast<unsigned>(AltCellFlag::Mapped);
	Check("sell: the wall shrouded", Decide(walled, nullptr) == 0xE);
	MapClass::Instance.GetCellAt(walled)->AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped);
	MapClass::Instance.GetCellAt(walled)->WallOwnerIndex = 3;
	Check("sell: an enemy's wall", Decide(walled, nullptr) == 0xE);
	MapClass::Instance.GetCellAt(walled)->WallOwnerIndex = -1;
	Check("sell: a wall of nobody", Decide(walled, nullptr) == 0xE);
	MapClass::Instance.GetCellAt(walled)->WallOwnerIndex = 2;
	scene->wall->Wall = false;
	Check("sell: not a wall type", Decide(walled, nullptr) == 0xE);
	scene->wall->Wall = true;
	Check("sell: an unsellable object over the wall: the wall", Decide(walled, &scene->thing) == 0xC);
	scene->thing.Sellable = true;
	Check("sell: a sellable object, not a building", Decide(walled, &scene->thing) == 0xE);
	scene->plant.Sellable = true;
	Check("sell: a sellable building", Decide(plain, &scene->plant) == 0xC);
	scene->plant.Strange = true;
	Check("sell: a strange building", Decide(plain, &scene->plant) == 0xE);
	scene->plant.Owner = scene->enemy;
	Check("sell: an enemy building over the wall: the wall", Decide(walled, &scene->plant) == 0xC);
	display.SellMode = false;

	// Superweapons: the type's answer unless 0.
	display.CurrentSWTypeIndex = 0;
	Check("super: its action", Decide(plain, nullptr) == 0x14 && Decide(plain, &scene->thing) == 0x14);
	scene->supers[0].Action = 0;
	Check("super: 0 keeps the answer", Decide(plain, &scene->thing) == 7 && Decide(marked, nullptr) == 0x2C);
	scene->supers[0].Action = 0x14;
	// Type 10: an allied building, else 0x46.
	display.CurrentSWTypeIndex = 1;
	scene->plant.Owner = scene->player;
	Check("super 10: nothing, 0x46", Decide(plain, nullptr) == 0x46);
	Check("super 10: not a building, 0x46", Decide(plain, &scene->thing) == 0x46);
	Check("super 10: the player's building", Decide(plain, &scene->plant) == 0x15);
	scene->plant.Owner = scene->enemy;
	Check("super 10: an enemy's building", Decide(plain, &scene->plant) == 0x46);
	scene->enemy->Allies |= 1u << 2;
	Check("super 10: an ally's building", Decide(plain, &scene->plant) == 0x15);
	scene->enemy->Allies = 0;
	Check("super: the cell is not read", scene->supers[1].MouseOverObject(CellStruct{-1, -1}, nullptr) == 0x46
		&& scene->supers[0].MouseOverObject(CellStruct{-1, -1}, nullptr) == 0x14);
	display.CurrentSWTypeIndex = -1;

	// Placing a building: 0 whatever the modes say.
	display.CurrentBuildingType = &scene->buildingType;
	display.SellMode = true;
	Check("placing: 0", Decide(walled, nullptr) == 0 && Decide(marked, nullptr) == 0 && Decide(plain, &scene->thing) == 0);
	display.SellMode = false;
	display.CurrentBuildingType = nullptr;
}

} // namespace

int main()
{
	World world;
	scene = new Scene(world);
	TestSelection();
	TestSelect();
	TestBeacon();
	TestRepairAndPower();
	TestPlanning();
	TestBeaconSellAndSuper();
	delete scene;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w17a_decideaction: all passed\n");
	return 0;
}
