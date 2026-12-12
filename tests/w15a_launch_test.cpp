// VERIFIES 0x6CC390
// VERIFIES 0x65E660
// VERIFIES 0x6CE240
//
// SuperClass::Launch kind by kind, Reinforcements::Create_Paradrop and the
// coordinate sum (wave 15a), on the wave 10a world. Expected values by hand
// from the disassembly. The rules here name no animation, voice or sound:
// the animations a launch places end at once (W15aLaunch::Anims cuts them
// back) and nothing is heard. What each kind leaves is listed in
// w15a_launchprobe.h.
#include "w10a_world.h"
#include "ini/cciniclass.h"
#include "runtime/fixes.h"
#include "w12a_typerules.h"
#include "w15a_launchprobe.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "core/basicstructures.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/alpha1.h"
#include "library/alpha2.h"
#include "library/alpha3.h"
#include "library/alpha4.h"
#include "library/library.h"
#include "super/psydom.h"
#include "super/superweapontypeclass.h"
#include "team/reinforcements.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;

constexpr unsigned char BuildingFlags = static_cast<unsigned char>(AbstractFlag::Techno)
	| static_cast<unsigned char>(AbstractFlag::Object);
constexpr unsigned char FootFlags = BuildingFlags | static_cast<unsigned char>(AbstractFlag::Foot);

// Three houses lent to HouseClass's array: 0 the one launching, 1 its
// enemy, 2 its ally (each lists the other).
struct Houses
{
	Houses()
	{
		for (int i = 0; i < 3; ++i) {
			House[i].Type = &Country[i];
			House[i].ArrayIndex = i;
			Items[i] = &House[i];
		}
		House[0].Allies = 1u << 2;
		House[2].Allies = 1u << 0;
		SavedItems = HouseClass::ArrayItems;
		SavedCount = HouseClass::ArrayCount;
		HouseClass::ArrayItems = Items;
		HouseClass::ArrayCount = 3;
		HouseClass::CurrentPlayer = nullptr;
	}
	~Houses()
	{
		HouseClass::ArrayItems = SavedItems;
		HouseClass::ArrayCount = SavedCount;
	}
	HouseTypeClass Country[3];
	HouseClass House[3];
	HouseClass * Items[3];
	HouseClass ** SavedItems;
	int SavedCount;
};

// A present, ready weapon of `kind` for `house`, no sphere launched yet.
struct Weapon
{
	Weapon(HouseClass & house, int kind)
	{
		Type.Type = kind;
		Type.RechargeTime = 900;
		Type.StartSound = -1;
		Super.Type = &Type;
		Super.Owner = &house;
		Super.CustomChargeTime = -1;
		Super.IsPresent = true;
		Super.IsReady = true;
		Super.ChronoMapCoords = CellStruct{-9, -9};
	}
	~Weapon() { W15aLaunch::Anims::Forget(Super); }
	SuperWeaponTypeClass Type;
	SuperClass Super{};
};

template<class T>
T & Place(T & object, HouseClass * owner, int x, int y, unsigned char flags)
{
	object.Owner = owner;
	object.Location = CoordStruct{x * 256 + 128, y * 256 + 128, 0};
	object.AbstractFlags = flags;
	object.IsOnMap = true;
	object.IsAlive = true;
	object.InLimbo = false;
	object.NextObject = nullptr;
	return object;
}

bool Is(CellStruct const & cell, int x, int y)
{
	return cell.X == x && cell.Y == y;
}

bool EventsAre(W15aLaunch::Radar const & radar, std::initializer_list<CellStruct> cells)
{
	std::vector<CellStruct> const events = radar.Cells();
	if (events.size() != cells.size()) {
		return false;
	}
	std::size_t i = 0;
	for (CellStruct const & cell : cells) {
		if (!Is(events[i++], cell.X, cell.Y)) {
			return false;
		}
	}
	return true;
}

// --- 0x6CE240 ---------------------------------------------------------------

void TestSum()
{
	Vector3D<int> const sum = Vector3D<int>(1, 2, 3) + Vector3D<int>(10, -20, 30);
	Check("sum: each axis added", sum.X == 11 && sum.Y == -18 && sum.Z == 33);
}

// --- 0x6CC390 ---------------------------------------------------------------

void TestRefused(World & world)
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	W15aLaunch::Anims anims;
	W15aLaunch::Radar radar;

	// Not ready: nothing, but for the warp (kind 4).
	Weapon curtain(house, 1);
	curtain.Super.IsReady = false;
	curtain.Super.Launch(CellStruct{5, 5}, false);
	Check("refused: a curtain not ready", radar.Cells().empty());
	Weapon warp(house, 4);
	warp.Super.IsReady = false;
	warp.Super.ChronoMapCoords = CellStruct{6, 6};
	warp.Super.Launch(CellStruct{7, 7}, false);
	Check("refused: not the warp, launched unready", EventsAre(radar, {{6, 6}, {7, 7}}));
	radar.Clear();

	// Kinds outside 0..11: nothing, not even the player's tail.
	for (int kind : {-1, 12, 13}) {
		Weapon odd(house, kind);
		house.RecheckTechTree = false;
		Unsorted::CurrentSWType = 99;
		odd.Super.Launch(CellStruct{5, 5}, true);
		Check("refused: a kind past the table", radar.Cells().empty() && Unsorted::CurrentSWType == 99
			&& !house.RecheckTechTree && Is(odd.Super.ChronoMapCoords, -9, -9));
	}
	Unsorted::CurrentSWType = -1;
}

void TestNuke(World & world)
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	W15aLaunch::Anims anims;
	// The silo types: 0 a silo for another weapon, 1 not a silo, 2 a silo
	// for this one by its second weapon, 3 by its first. The weapon's index
	// is 3.
	static BuildingTypeClass * types[4] = {new BuildingTypeClass, new BuildingTypeClass, new BuildingTypeClass,
		new BuildingTypeClass};
	types[0]->NukeSilo = true;
	types[0]->SuperWeapon = 5;
	types[1]->SuperWeapon = 3;
	types[2]->NukeSilo = true;
	types[2]->SuperWeapon = 7;
	types[2]->SuperWeapon2 = 3;
	types[3]->NukeSilo = true;
	types[3]->SuperWeapon = 3;
	LentArray<BuildingTypeClass *> lent(BuildingTypeClass::Array, types, 4);
	FakeBuilding second;
	FakeBuilding first;
	for (int i = 0; i < 2; ++i) {
		FakeBuilding & silo = i == 0 ? second : first;
		Place(silo, &house, 3 + i, 3, BuildingFlags);
		silo.Type = types[2 + i];
		silo.FiringSWType = -1;
		silo.CurrentMission = Mission::Guard;
		silo.QueuedMission = Mission::None;
		house.Buildings.AddItem(&silo);
		house.OwnedBuildingTypes.Increment(2 + i);
	}
	Weapon nuke(house, 0);
	nuke.Type.ArrayIndex = 3;
	house.NukeTarget = CellStruct{-9, -9};
	Unsorted::CurrentSWType = 99;
	nuke.Super.Launch(CellStruct{6, 4}, true);
	Check("nuke: the first silo type's building fires", Is(house.NukeTarget, 6, 4) && second.FiringSWType == 0
		&& second.CurrentMission == Mission::Missile && second.QueuedMission == Mission::None);
	Check("nuke: the other silo left alone", first.FiringSWType == -1 && first.CurrentMission == Mission::Guard);
	Check("nuke: the tech tree rechecked, the player's line silenced", house.RecheckTechTree
		&& Unsorted::CurrentSWType == -1);

	// Without a building of the first silo type the search ends there: the
	// other silo does not fire.
	house.Buildings.RemoveItem(house.Buildings.FindItemIndex(&second));
	house.OwnedBuildingTypes.Decrement(2);
	house.NukeTarget = CellStruct{-9, -9};
	house.RecheckTechTree = false;
	Unsorted::CurrentSWType = 99;
	nuke.Super.Launch(CellStruct{8, 8}, false);
	Check("nuke: none of the first silo type: nothing fired", Is(house.NukeTarget, -9, -9) && first.FiringSWType == -1
		&& first.CurrentMission == Mission::Guard);
	Check("nuke: the tech tree rechecked all the same, the computer's", house.RecheckTechTree
		&& Unsorted::CurrentSWType == 99);

	// A one-time missile without a NukePayload weapon: nothing fired (FIX
	// NukePayloadMissing; the executable reads before the weapon list),
	// the tech tree rechecked.
	if constexpr (Fixes::Enabled) {
		nuke.Super.IsOneTime = true;
		house.RecheckTechTree = false;
		nuke.Super.Launch(CellStruct{6, 4}, false);
		Check("nuke: one-time, no NukePayload: nothing (FIX)", Is(house.NukeTarget, -9, -9) && first.FiringSWType == -1
			&& house.RecheckTechTree);
	}

	// Library Alpha 2 (RockPatch 1.05b): a Type=NewNuke clone (the
	// executable's kind none, -1) launches from its own silo as the
	// missile does, the silo told the clone's index (the executable tells
	// it the kind); not ready, nothing.
	{
		house.Buildings.AddItem(&second);
		house.OwnedBuildingTypes.Increment(2);
		second.FiringSWType = -1;
		second.CurrentMission = Mission::Guard;
		Weapon weapon(house, -1);
		weapon.Type.ArrayIndex = 3;
		std::strcpy(weapon.Type.ID, "W15ANUKE");
		CCINIClass ini;
		ini.WriteString("W15ANUKE", "Type", "NewNuke");
		Library::Select(Library::Id::Alpha2);
		Library::Read_Super_Weapon_Type(&weapon.Type, &ini);
		Check("alpha2 nuke clone made", Library::Alpha2::Is_Nuke_Clone(&weapon.Type) && weapon.Type.Type == -1);
		house.NukeTarget = CellStruct{-9, -9};
		house.RecheckTechTree = false;
		Unsorted::CurrentSWType = 99;
		weapon.Super.Launch(CellStruct{7, 5}, true);
		Check("alpha2 nuke clone: its silo fires, told the clone's index", Is(house.NukeTarget, 7, 5)
			&& second.FiringSWType == 3 && second.CurrentMission == Mission::Missile);
		Check("alpha2 nuke clone: the tech tree rechecked, the player's line silenced", house.RecheckTechTree
			&& Unsorted::CurrentSWType == -1);
		second.FiringSWType = -1;
		second.CurrentMission = Mission::Guard;
		house.NukeTarget = CellStruct{-9, -9};
		weapon.Super.IsReady = false;
		weapon.Super.Launch(CellStruct{7, 5}, false);
		Check("alpha2 nuke clone: not ready: nothing", Is(house.NukeTarget, -9, -9) && second.FiringSWType == -1);
		weapon.Super.IsReady = true;
		Library::Clear();
		weapon.Super.Launch(CellStruct{7, 5}, false);
		Check("nuke clone without the library: nothing", Is(house.NukeTarget, -9, -9) && second.FiringSWType == -1);
		house.Buildings.RemoveItem(house.Buildings.FindItemIndex(&second));
		house.OwnedBuildingTypes.Decrement(2);
	}

	house.Buildings.RemoveItem(house.Buildings.FindItemIndex(&first));
	house.OwnedBuildingTypes.Decrement(3);
	Retire(first);
	Retire(second);
	Unsorted::CurrentSWType = -1;
}

void TestCurtain(World & world)
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	W15aLaunch::Anims anims;
	W15aLaunch::Radar radar;
	static UnitTypeClass tank;
	static BuildingTypeClass hut;
	FakeUnit unit, still, far, low, high;
	FakeBuilding building;
	for (FakeUnit * foot : {&unit, &still, &far, &low, &high}) {
		foot->Type = &tank;
	}
	building.Type = &hut;
	// The nine cells around (5, 5): a unit there, an immobilized one at
	// (6, 5), a building at (4, 4); a unit at (7, 5) is outside. At (5, 6), a
	// bridge head, the bridge layer is curtained, the ground is not.
	world.At(5, 5).FirstObject = &Place(unit, &houses.House[1], 5, 5, FootFlags);
	world.At(6, 5).FirstObject = &Place(still, &house, 6, 5, FootFlags);
	still.IsImmobilized = true;
	world.At(4, 4).FirstObject = &Place(building, &house, 4, 4, BuildingFlags);
	world.At(7, 5).FirstObject = &Place(far, &house, 7, 5, FootFlags);
	world.At(5, 6).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	world.At(5, 6).FirstObject = &Place(low, &house, 5, 6, FootFlags);
	world.At(5, 6).AltObject = &Place(high, &house, 5, 6, FootFlags);
	world.Rules.IronCurtainDuration = 300;
	Unsorted::CurrentSWType = 99;

	Weapon curtain(house, 1);
	curtain.Super.Launch(CellStruct{5, 5}, false);
	Check("curtain: the event at the cell", EventsAre(radar, {{5, 5}}));
	Check("curtain: the unit, the building and the bridge layer", unit.IronCurtains == 1 && building.IronCurtains == 1
		&& high.IronCurtains == 1);
	Check("curtain: the iron curtain's time, not a force shield", unit.IronCurtainTimer.TimeLeft == 300
		&& unit.ForceShielded == 0 && building.IronCurtainTimer.TimeLeft == 300);
	Check("curtain: not the immobilized, the one outside or the ground under the bridge", still.IronCurtains == 0
		&& far.IronCurtains == 0 && low.IronCurtains == 0);
	Check("curtain: the computer's: no line silenced", Unsorted::CurrentSWType == 99);
	curtain.Super.Launch(CellStruct{9, 9}, true);
	Check("curtain: the player's line silenced", Unsorted::CurrentSWType == -1 && EventsAre(radar, {{5, 5}, {9, 9}}));

	world.Rules.IronCurtainDuration = 0;
	world.Reset();
	Retire(building);
}

void TestStormAndDominator(World & world)
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	W15aLaunch::Anims anims;
	W15aLaunch::Storm guard;
	W15aLaunch::Radar radar;

	// The storm is booked with the rules' deferment and duration.
	Weapon storm(house, 2);
	Unsorted::CurrentSWType = 99;
	storm.Super.Launch(CellStruct{6, 6}, true);
	Check("storm: booked at the cell for the owner", W15aLaunch::Storm::At(6, 6, &house)
		&& LightningStorm::Deferment == 250 && LightningStorm::Duration == 900 && !LightningStorm::Active);
	Check("storm: no event yet, the player's line silenced", radar.Cells().empty() && Unsorted::CurrentSWType == -1);

	// The dominator: its event; PsyDom::Start does nothing here (no
	// animation types in the rules).
	Weapon dominator(house, 7);
	unsigned const status = PsyDom::Status;
	Unsorted::CurrentSWType = 99;
	dominator.Super.Launch(CellStruct{5, 5}, false);
	Check("dominator: the event at the cell", EventsAre(radar, {{5, 5}}) && PsyDom::Status == status
		&& Unsorted::CurrentSWType == 99);

	// The psychic reveal: only the player's tail is seen here (nobody is
	// the player at this computer, so nothing is revealed).
	Weapon reveal(house, 11);
	reveal.Super.Launch(CellStruct{5, 5}, true);
	Check("reveal: no event, the player's line silenced", EventsAre(radar, {{5, 5}})
		&& Unsorted::CurrentSWType == -1);

	// Library Alpha 2 (RockPatch 1.05): a Type=NewDominator clone (the
	// executable's kind none, -1) launches as the dominator: its event, the
	// player's line silenced; not ready, nothing; while a Dominator runs
	// its click is refused.
	{
		Weapon weapon(house, -1);
		std::strcpy(weapon.Type.ID, "W15ADOM");
		CCINIClass ini;
		ini.WriteString("W15ADOM", "Type", "NewDominator");
		Library::Select(Library::Id::Alpha2);
		Library::Read_Super_Weapon_Type(&weapon.Type, &ini);
		Check("alpha2 dominator clone made", Library::Alpha2::Is_Dominator_Clone(&weapon.Type) && weapon.Type.Type == -1);
		radar.Clear();
		unsigned const status = PsyDom::Status;
		Unsorted::CurrentSWType = 99;
		weapon.Super.Launch(CellStruct{4, 4}, true);
		Check("alpha2 dominator clone: the event, the player's line", EventsAre(radar, {{4, 4}})
			&& PsyDom::Status == status && Unsorted::CurrentSWType == -1);
		weapon.Super.IsReady = false;
		weapon.Super.Launch(CellStruct{4, 4}, false);
		Check("alpha2 dominator clone: not ready: nothing", EventsAre(radar, {{4, 4}}));
		weapon.Super.IsReady = true;
		weapon.Super.RechargeTimer.StartTime = 0;
		PsyDom::Status = 2;
		Check("alpha2 dominator clone: refused while a Dominator runs",
			!weapon.Super.ClickFire(false, CellStruct{4, 4}) && EventsAre(radar, {{4, 4}}));
		PsyDom::Status = status;
		Library::Clear();
		weapon.Super.Launch(CellStruct{4, 4}, false);
		Check("dominator clone without the library: nothing", EventsAre(radar, {{4, 4}}));
	}
}

void TestChronosphere(World & world)
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	W15aLaunch::Anims anims;
	DynamicVectorClass<AbstractClass *> & watchers = PointerExpiredNotification::NotifyInvalidAnim.Array;

	// The player's sphere: the cell noted, the warp aimed next, the
	// animation made and watched.
	Weapon sphere(house, 3);
	Unsorted::CurrentSWType = 99;
	int const listed = watchers.Count;
	sphere.Super.Launch(CellStruct{5, 5}, true);
	Check("sphere: the cell noted, the warp aimed next", Is(sphere.Super.ChronoMapCoords, 5, 5)
		&& Unsorted::CurrentSWType == 4);
	Check("sphere: its animation watched", sphere.Super.Animation != nullptr && watchers.Count == listed + 1
		&& watchers.FindItemIndex(&sphere.Super) != -1);

	// The computer's: its animation hidden at once.
	Weapon hidden(house, 3);
	Unsorted::CurrentSWType = 99;
	hidden.Super.Launch(CellStruct{6, 6}, false);
	Check("sphere: the computer's: noted, the animation hidden", Is(hidden.Super.ChronoMapCoords, 6, 6)
		&& Unsorted::CurrentSWType == 99 && hidden.Super.Animation != nullptr && hidden.Super.Animation->Invisible);

	// The warp: the events at the sphere's cell and the target; the living
	// in the nine cells around the sphere die of the trip (their strength
	// from C4Warhead, defences ignored); one in the air and a building stay.
	static WarheadTypeClass c4;
	world.Rules.C4Warhead = &c4;
	static InfantryTypeClass person;
	person.Organic = true;
	person.Strength = 125;
	FakeInfantry man, flyer;
	FakeBuilding building;
	static BuildingTypeClass hut;
	man.Type = &person;
	flyer.Type = &person;
	building.Type = &hut;
	world.At(5, 5).FirstObject = &Place(man, &houses.House[1], 5, 5, FootFlags);
	world.At(6, 6).FirstObject = &Place(flyer, &houses.House[1], 6, 6, FootFlags);
	flyer.Height = 300;
	world.At(4, 5).FirstObject = &Place(building, &houses.House[1], 4, 5, BuildingFlags);
	W15aLaunch::Radar radar;
	Weapon warp(house, 4);
	warp.Super.ChronoMapCoords = CellStruct{5, 5};
	Unsorted::CurrentSWType = 99;
	warp.Super.Launch(CellStruct{9, 9}, true);
	Check("warp: the events, the sphere's cell first", EventsAre(radar, {{5, 5}, {9, 9}}));
	Check("warp: the living die", man.DamagesReceived == 1 && man.LastDamage == 125 && man.LastDamageWarhead == &c4
		&& man.LastDamageIgnoredDefenses && man.LastDamageAttacker == nullptr && man.LastDamageHouse == &house);
	Check("warp: not in the air, not a building", flyer.DamagesReceived == 0 && building.DamagesReceived == 0);
	Check("warp: the player's line silenced", Unsorted::CurrentSWType == -1);

	world.Rules.C4Warhead = nullptr;
	world.Reset();
	Retire(building);
}

void TestMutator(World & world)
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	W15aLaunch::Anims anims;
	W15aLaunch::Radar radar;
	static WarheadTypeClass mutate;
	world.Rules.MutateWarhead = &mutate;
	static InfantryTypeClass person;
	person.Strength = 90;
	static UnitTypeClass tank;
	// Infantry in the nine cells around (5, 5) take their strength from
	// MutateWarhead, defences ignored; a unit there does not; nor does
	// infantry two cells off. The second of a cell's list is reached too.
	FakeInfantry first, second, outside;
	FakeUnit unit;
	for (FakeInfantry * man : {&first, &second, &outside}) {
		man->Type = &person;
	}
	unit.Type = &tank;
	world.At(5, 4).FirstObject = &Place(unit, &houses.House[1], 5, 4, FootFlags);
	unit.NextObject = &Place(first, &houses.House[1], 5, 4, FootFlags);
	world.At(6, 6).FirstObject = &Place(second, &houses.House[2], 6, 6, FootFlags);
	world.At(5, 7).FirstObject = &Place(outside, &houses.House[1], 5, 7, FootFlags);
	Weapon mutator(house, 9);
	Unsorted::CurrentSWType = 99;
	mutator.Super.Launch(CellStruct{5, 5}, false);
	Check("mutator: the event at the cell", EventsAre(radar, {{5, 5}}));
	Check("mutator: the infantry, friend or foe", first.DamagesReceived == 1 && first.LastDamage == 90
		&& first.LastDamageWarhead == &mutate && first.LastDamageIgnoredDefenses && first.LastDamageHouse == &house
		&& second.DamagesReceived == 1);
	Check("mutator: not a unit, not two cells off", unit.DamagesReceived == 0 && outside.DamagesReceived == 0);
	Check("mutator: the computer's", Unsorted::CurrentSWType == 99);
	world.Rules.MutateWarhead = nullptr;
	world.Reset();
}

void TestForceShield(World & world)
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	W15aLaunch::Anims anims;
	static BuildingTypeClass hut; // 1 x 1: a building's place is its Location
	FakeBuilding mine, allied, enemy, distant;
	FakeBuilding * buildings[4] = {&mine, &allied, &enemy, &distant};
	Place(mine, &house, 5, 5, BuildingFlags);
	Place(allied, &houses.House[2], 8, 8, BuildingFlags);       // 3 * 256 * sqrt 2 = 1086 off
	Place(enemy, &houses.House[1], 6, 6, BuildingFlags);
	Place(distant, &house, 15, 15, BuildingFlags);              // 10 * 256 * sqrt 2 = 3620 off
	for (FakeBuilding * building : buildings) {
		building->Type = &hut;
	}
	BuildingClass * items[4] = {&mine, &allied, &enemy, &distant};
	LentArray<BuildingClass *> lent(BuildingClass::Array, items, 4);
	Weapon shield(house, 10);
	Unsorted::CurrentSWType = 99;
	Unsorted::CurrentFrame = 100;
	// Radius 10 cells (2560 leptons), 400 frames, the fade 50 before the
	// end, a blackout of 800.
	shield.Super.Launch(CellStruct{5, 5}, true);
	Check("shield: the sound 350 frames on at the centre", shield.Super.SpecialSoundDuration == 350
		&& shield.Super.SpecialSoundLocation.X == 5 * 256 + 128 && shield.Super.SpecialSoundLocation.Y == 5 * 256 + 128
		&& shield.Super.SpecialSoundLocation.Z == 0);
	Check("shield: the owner's power out for 800", house.RecheckPower && house.PowerBlackoutTimer.TimeLeft == 800
		&& house.PowerBlackoutTimer.StartTime == 100);
	Check("shield: its own and the ally's buildings near", mine.IronCurtains == 1 && allied.IronCurtains == 1
		&& mine.IronCurtainTimer.TimeLeft == 400 && mine.ForceShielded == 1 && allied.ForceShielded == 1);
	Check("shield: not the enemy's, not one far off", enemy.IronCurtains == 0 && distant.IronCurtains == 0);
	Check("shield: the player's line silenced", Unsorted::CurrentSWType == -1);

	// At the cell (0, 0) the centre is (128, 128, 0): nobody is shielded.
	mine.Location = CoordStruct{128, 128, 0};
	shield.Super.Launch(CellStruct{0, 0}, false);
	Check("shield: at (0, 0): the sound placed, nobody shielded", shield.Super.SpecialSoundLocation.X == 128
		&& shield.Super.SpecialSoundLocation.Y == 128 && mine.IronCurtains == 1);
	for (FakeBuilding * building : buildings) {
		Retire(*building);
	}
}

void TestDrops(World & world)
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	W15aLaunch::Anims anims;
	W15aLaunch::Fleet fleet(world.Rules);
	RulesClass & rules = world.Rules;
	static InfantryTypeClass * nobody = new InfantryTypeClass; // ArrayIndex -1: no plane
	InfantryTypeClass * const trooper = W15aLaunch::Fleet::Trooper();
	auto fill = [](DynamicVectorClass<InfantryTypeClass *> & kinds, DynamicVectorClass<int> & numbers,
		std::initializer_list<InfantryTypeClass *> types, int counted) {
		kinds = DynamicVectorClass<InfantryTypeClass *>{};
		numbers = DynamicVectorClass<int>{};
		for (InfantryTypeClass * type : types) {
			kinds.AddItem(type);
		}
		for (int i = 0; i < counted; ++i) {
			numbers.AddItem(2);
		}
	};
	// Allied two planes (and one entry without an index), American one,
	// Yuri three, Soviet four (one count only: not compared).
	fill(rules.AllyParaDropInf, rules.AllyParaDropNum, {trooper, nobody, trooper}, 3);
	fill(rules.AmerParaDropInf, rules.AmerParaDropNum, {trooper}, 1);
	fill(rules.YuriParaDropInf, rules.YuriParaDropNum, {trooper, trooper, trooper}, 3);
	fill(rules.SovParaDropInf, rules.SovParaDropNum, {trooper, trooper, trooper, trooper}, 1);
	auto drop = [&](int kind, int side, bool isPlayer) {
		W15aLaunch::Planes().clear();
		house.SideIndex = side;
		Weapon weapon(house, kind);
		Unsorted::CurrentSWType = 99;
		weapon.Super.Launch(CellStruct{6, 6}, isPlayer);
		return W15aLaunch::Fleet::SentTo("PDPLANE", 6, 6, &house);
	};
	Check("paradrop: the Allies' list", drop(5, 0, true) == 2 && W15aLaunch::Planes().size() == 2
		&& Unsorted::CurrentSWType == -1);
	Check("paradrop: Yuri's list", drop(5, 2, false) == 3 && Unsorted::CurrentSWType == 99);
	if constexpr (Fixes::Enabled) {
		// FIX ParadropNumbersBound (the executable reads the numbers past
		// their count).
		Check("paradrop: the Soviets', the counts not compared (FIX)", drop(5, 1, false) == 4);
	}
	Check("paradrop: the American one whatever the side", drop(6, 2, false) == 1);
	rules.YuriParaDropNum.RemoveItem(2);
	Check("paradrop: Yuri's counts short: none", drop(5, 2, false) == 0 && W15aLaunch::Planes().empty());

	// Off the map (the InvalidCell): no plane, the player's line all the
	// same.
	W15aLaunch::Planes().clear();
	house.SideIndex = 0;
	{
		Weapon weapon(house, 5);
		Unsorted::CurrentSWType = 99;
		weapon.Super.Launch(CellStruct{600, 600}, true);
		Check("paradrop: off the map: none", W15aLaunch::Planes().empty() && Unsorted::CurrentSWType == -1);
	}

	// Library Alpha 1 (RockPatch 1.04b): a Type=NewParaDrop clone (the
	// executable's kind none, -1) drops its own lists from its own plane;
	// lists of two lengths drop none; not ready, nothing.
	{
		Weapon weapon(house, -1);
		std::strcpy(weapon.Type.ID, "W15ACLONE");
		CCINIClass ini;
		ini.WriteString("W15ACLONE", "Type", "NewParaDrop");
		ini.WriteString("W15ACLONE", "ParaDropPlane", "SPYP");
		Library::Select(Library::Id::Alpha1);
		Library::Read_Super_Weapon_Type(&weapon.Type, &ini);
		auto * const clone = const_cast<Library::Alpha1::ParaDropClone *>(Library::Alpha1::Para_Drop_Clone(&weapon.Type));
		Check("alpha1 clone made", clone != nullptr && weapon.Type.Type == -1);
		if (clone != nullptr) {
			clone->Infantry.AddItem(trooper);
			clone->Infantry.AddItem(nobody);
			clone->Infantry.AddItem(trooper);
			for (int i = 0; i < 3; ++i) {
				clone->Numbers.AddItem(2);
			}
			W15aLaunch::Planes().clear();
			Unsorted::CurrentSWType = 99;
			weapon.Super.Launch(CellStruct{6, 6}, true);
			Check("alpha1 clone: its list from its plane, the player's line", W15aLaunch::Fleet::SentTo("SPYP", 6, 6, &house) == 2
				&& W15aLaunch::Planes().size() == 2 && Unsorted::CurrentSWType == -1);
			clone->Numbers.RemoveItem(2);
			W15aLaunch::Planes().clear();
			weapon.Super.Launch(CellStruct{6, 6}, false);
			Check("alpha1 clone: the counts short: none", W15aLaunch::Planes().empty());
			clone->Numbers.AddItem(2);
			weapon.Super.IsReady = false;
			weapon.Super.Launch(CellStruct{6, 6}, false);
			Check("alpha1 clone: not ready: none", W15aLaunch::Planes().empty());
			weapon.Super.IsReady = true;
		}
		Library::Clear();
		W15aLaunch::Planes().clear();
		weapon.Super.Launch(CellStruct{6, 6}, false);
		Check("clone without the library: kind -1, nothing", W15aLaunch::Planes().empty()
			&& Library::Alpha1::Para_Drop_Clone(&weapon.Type) == nullptr);
	}

	// Library Alpha 4 (RockPatch 1.07): the clone's ParaDropUnits= come
	// after its infantry, a plane per entry with an index.
	{
		static UnitTypeClass * tank = new UnitTypeClass;
		static UnitTypeClass * none = new UnitTypeClass; // ArrayIndex -1: no plane
		std::strcpy(tank->ID, "W15ADROPTANK");
		std::strcpy(none->ID, "W15ADROPNONE");
		tank->ArrayIndex = 0;
		none->ArrayIndex = -1;
		UnitTypeClass * units[2] = {tank, none}; // both found by name, none allocated
		LentArray<UnitTypeClass *> lentUnits(UnitTypeClass::Array, units, 2);
		Weapon weapon(house, -1);
		std::strcpy(weapon.Type.ID, "W15AMIXED");
		CCINIClass ini;
		ini.WriteString("W15AMIXED", "Type", "NewParaDrop");
		ini.WriteString("W15AMIXED", "ParaDropUnits", "W15ADROPTANK,W15ADROPNONE,W15ADROPTANK");
		ini.WriteString("W15AMIXED", "ParaDropUnitsNum", "2,1,1");
		Library::Select(Library::Id::Alpha4);
		Library::Read_Super_Weapon_Type(&weapon.Type, &ini);
		auto * const clone = const_cast<Library::Alpha1::ParaDropClone *>(Library::Alpha1::Para_Drop_Clone(&weapon.Type));
		Check("alpha4 clone made", clone != nullptr);
		if (clone != nullptr) {
			clone->Infantry.AddItem(trooper);
			clone->Numbers.AddItem(2);
			W15aLaunch::Planes().clear();
			weapon.Super.Launch(CellStruct{6, 6}, false);
			Check("alpha4 clone: its infantry and its vehicles, a plane per entry", W15aLaunch::Fleet::SentTo("PDPLANE", 6, 6, &house) == 3
				&& W15aLaunch::Planes().size() == 3);
		}
		Library::Clear();
	}

	// The spy plane: one for each entry of the Allied paradrop list (three,
	// the one without an index too), whatever the side.
	house.SideIndex = 1;
	{
		W15aLaunch::Planes().clear();
		Weapon weapon(house, 8);
		weapon.Super.Launch(CellStruct{7, 5}, false);
		Check("spy plane: one per Allied paradrop entry", W15aLaunch::Fleet::SentTo("SPYP", 7, 5, &house) == 3
			&& W15aLaunch::Planes().size() == 3);
		// Library Alpha 1 (RockPatch 1.04): the defaults are the
		// executable's; Spyplane= names the type, SpyplanesNum= the count.
		Library::Select(Library::Id::Alpha1);
		W15aLaunch::Planes().clear();
		weapon.Super.Launch(CellStruct{7, 5}, false);
		Check("alpha1 spy plane, the defaults: as the executable", W15aLaunch::Fleet::SentTo("SPYP", 7, 5, &house) == 3
			&& W15aLaunch::Planes().size() == 3);
		std::strcpy(Library::Alpha1::General.Spyplane, "PDPLANE");
		Library::Alpha1::General.SpyplanesNum = 2;
		W15aLaunch::Planes().clear();
		weapon.Super.Launch(CellStruct{7, 5}, false);
		Check("alpha1 spy plane: Spyplane= and SpyplanesNum=", W15aLaunch::Fleet::SentTo("PDPLANE", 7, 5, &house) == 2
			&& W15aLaunch::Planes().size() == 2);
		std::strcpy(Library::Alpha1::General.Spyplane, "NOSUCH");
		W15aLaunch::Planes().clear();
		Unsorted::CurrentSWType = 99;
		weapon.Super.Launch(CellStruct{7, 5}, true);
		Check("alpha1 spy plane, an unknown type: none, the player's line", W15aLaunch::Planes().empty()
			&& Unsorted::CurrentSWType == -1);
		// Library Alpha 3 (RockPatch 1.06): a Type=NewSpyPlane clone (the
		// executable's kind none) sends SpyPlane= SpyPlanesNum= times; the
		// spy plane's own type and count without them; not ready, none.
		{
			Library::Clear();
			Library::Select(Library::Id::Alpha3);
			Weapon clone(house, -1);
			std::strcpy(clone.Type.ID, "W15ASPY");
			CCINIClass ini;
			ini.WriteString("W15ASPY", "Type", "NewSpyPlane");
			Library::Read_Super_Weapon_Type(&clone.Type, &ini);
			Check("alpha3 spy plane clone made", Library::Alpha3::Is_Spy_Plane_Clone(&clone.Type)
				&& clone.Type.Type == -1 && !Library::Alpha3::Is_Airstrike(&clone.Type));
			W15aLaunch::Planes().clear();
			Unsorted::CurrentSWType = 99;
			clone.Super.Launch(CellStruct{7, 5}, true);
			Check("alpha3 spy plane clone, no keys: the spy plane's", W15aLaunch::Fleet::SentTo("SPYP", 7, 5, &house) == 3
				&& W15aLaunch::Planes().size() == 3 && Unsorted::CurrentSWType == -1);
			ini.WriteString("W15ASPY", "SpyPlane", "PDPLANE");
			ini.WriteString("W15ASPY", "SpyPlanesNum", "2");
			ini.WriteString("W15ASPY", "IsAirstrike", "yes");
			Library::Read_Super_Weapon_Type(&clone.Type, &ini);
			W15aLaunch::Planes().clear();
			clone.Super.Launch(CellStruct{7, 5}, false);
			Check("alpha3 spy plane clone: SpyPlane=, SpyPlanesNum=", W15aLaunch::Fleet::SentTo("PDPLANE", 7, 5, &house) == 2
				&& W15aLaunch::Planes().size() == 2 && Library::Alpha3::Is_Airstrike(&clone.Type));
			clone.Super.IsReady = false;
			W15aLaunch::Planes().clear();
			clone.Super.Launch(CellStruct{7, 5}, false);
			Check("alpha3 spy plane clone: not ready: none", W15aLaunch::Planes().empty());
			clone.Super.IsReady = true;
			Library::Clear();
			Library::Select(Library::Id::Alpha2);
			clone.Super.Launch(CellStruct{7, 5}, false);
			Check("alpha3 spy plane clone, alpha2: none", W15aLaunch::Planes().empty()
				&& !Library::Alpha3::Is_Spy_Plane_Clone(&clone.Type));
		}
		Library::Clear();
		rules.AllyParaDropNum.RemoveItem(0);
		W15aLaunch::Planes().clear();
		Unsorted::CurrentSWType = 99;
		weapon.Super.Launch(CellStruct{7, 5}, true);
		Check("spy plane: the Allied counts short: none", W15aLaunch::Planes().empty()
			&& Unsorted::CurrentSWType == -1);
	}
	house.SideIndex = 0;
}

// Library Alpha 3 (RockPatch 1.06): Type=Fire, the house's pulse cannon
// for the clone fires at the cell (told the house's EMPTarget, its
// Mission_Missile); Type=Animation, Animation= at the cell.
void TestFireAndAnimationClones(World & world)
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	W15aLaunch::Anims anims;
	// 0 a pulse cannon for another weapon, 1 not a pulse cannon, 2 a pulse
	// cannon for the clone (index 4) by its second weapon.
	static BuildingTypeClass * types[3] = {new BuildingTypeClass, new BuildingTypeClass, new BuildingTypeClass};
	types[0]->EMPulseCannon = true;
	types[0]->SuperWeapon = 5;
	types[1]->SuperWeapon = 4;
	types[2]->EMPulseCannon = true;
	types[2]->SuperWeapon = 7;
	types[2]->SuperWeapon2 = 4;
	LentArray<BuildingTypeClass *> lent(BuildingTypeClass::Array, types, 3);
	FakeBuilding other;
	FakeBuilding cannon;
	for (int i = 0; i < 2; ++i) {
		FakeBuilding & building = i == 0 ? other : cannon;
		Place(building, &house, 3 + i, 3, BuildingFlags);
		building.Type = types[1 + i];
		building.CurrentMission = Mission::Guard;
		building.QueuedMission = Mission::None;
		house.Buildings.AddItem(&building);
		house.OwnedBuildingTypes.Increment(1 + i);
	}
	Library::Clear();
	Library::Select(Library::Id::Alpha3);
	{
		Weapon fire(house, -1);
		fire.Type.ArrayIndex = 4;
		std::strcpy(fire.Type.ID, "W15AFIRE");
		CCINIClass ini;
		ini.WriteString("W15AFIRE", "Type", "Fire");
		Library::Read_Super_Weapon_Type(&fire.Type, &ini);
		Check("alpha3 fire clone made", Library::Alpha3::Is_Fire_Clone(&fire.Type) && fire.Type.Type == -1);
		house.EMPTarget = CellStruct{-9, -9};
		Unsorted::CurrentSWType = 99;
		fire.Super.Launch(CellStruct{8, 6}, true);
		Check("alpha3 fire clone: its pulse cannon told the cell", Is(house.EMPTarget, 8, 6)
			&& cannon.CurrentMission == Mission::Missile && other.CurrentMission == Mission::Guard
			&& Unsorted::CurrentSWType == -1);
		cannon.CurrentMission = Mission::Guard;
		house.EMPTarget = CellStruct{-9, -9};
		fire.Super.IsReady = false;
		fire.Super.Launch(CellStruct{8, 6}, false);
		Check("alpha3 fire clone: not ready: nothing", Is(house.EMPTarget, -9, -9)
			&& cannon.CurrentMission == Mission::Guard);
		fire.Super.IsReady = true;
		// No building of the cannon's type: nothing.
		house.Buildings.RemoveItem(house.Buildings.FindItemIndex(&cannon));
		house.OwnedBuildingTypes.Decrement(2);
		fire.Super.Launch(CellStruct{8, 6}, false);
		Check("alpha3 fire clone: no cannon: nothing", Is(house.EMPTarget, -9, -9));
	}
	{
		static AnimTypeClass * const flash = new AnimTypeClass;
		std::strcpy(flash->ID, "W15AFLASH");
		AnimTypeClass * animTypes[1] = {flash};
		LentArray<AnimTypeClass *> lentAnims(AnimTypeClass::Array, animTypes, 1);
		Weapon show(house, -1);
		std::strcpy(show.Type.ID, "W15ASHOW");
		CCINIClass ini;
		ini.WriteString("W15ASHOW", "Type", "Animation");
		ini.WriteString("W15ASHOW", "Animation", "W15AFLASH");
		Library::Read_Super_Weapon_Type(&show.Type, &ini);
		Check("alpha3 animation clone made", Library::Alpha3::Is_Animation_Clone(&show.Type)
			&& Library::Alpha3::Clone_Animation(&show.Type) == flash);
		int const before = AnimClass::Array.Count;
		Unsorted::CurrentSWType = 99;
		// (The animation is put down only in a game.)
		bool const active = Game::IsActive;
		Game::IsActive = true;
		show.Super.Launch(CellStruct{6, 7}, true);
		Game::IsActive = active;
		AnimClass const * const made = AnimClass::Array.Count == before + 1 ? AnimClass::Array.Items[before] : nullptr;
		Check("alpha3 animation clone: Animation= at the cell's centre", made != nullptr && made->Type == flash
			&& made->Location.X == 6 * 256 + 128 && made->Location.Y == 7 * 256 + 128
			&& Unsorted::CurrentSWType == -1);
		show.Super.IsReady = false;
		show.Super.Launch(CellStruct{6, 7}, false);
		Check("alpha3 animation clone: not ready: none", AnimClass::Array.Count == before + 1);
	}
	Library::Clear();
	house.Buildings.RemoveItem(house.Buildings.FindItemIndex(&other));
	house.OwnedBuildingTypes.Decrement(1);
	Retire(other);
	Retire(cannon);
	Unsorted::CurrentSWType = -1;
}

// Library Alpha 4 (RockPatch 1.07): Type=Money gives Money= credits,
// Type=SpySat uncovers the map for its owner, AutoFire=yes fires a charged
// weapon from the house's update (moneysw.htm, tags_swtypes.htm).
void TestMoneyAndSpySatClones(World & world)
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	Library::Clear();
	{
		Weapon money(house, -1);
		std::strcpy(money.Type.ID, "W15AMONEY");
		CCINIClass ini;
		ini.WriteString("W15AMONEY", "Type", "money");
		ini.WriteString("W15AMONEY", "Money", "2000");
		Library::Select(Library::Id::Alpha3);
		Library::Read_Super_Weapon_Type(&money.Type, &ini);
		Check("alpha3: no money clone", !Library::Alpha4::Is_Money_Clone(&money.Type));
		Library::Clear();
		Library::Select(Library::Id::Alpha4);
		Library::Read_Super_Weapon_Type(&money.Type, &ini);
		Check("alpha4 money clone made", Library::Alpha4::Is_Money_Clone(&money.Type)
			&& Library::Alpha4::Money(&money.Type) == 2000 && money.Type.Type == -1
			&& !Library::Alpha4::Auto_Fires(&money.Type));
		house.Balance = 100;
		Unsorted::CurrentSWType = 99;
		money.Super.Launch(CellStruct{8, 6}, true);
		Check("alpha4 money clone: Money= given", house.Balance == 2100 && Unsorted::CurrentSWType == -1);
		money.Super.IsReady = false;
		money.Super.Launch(CellStruct{8, 6}, false);
		Check("alpha4 money clone: not ready: nothing", house.Balance == 2100);
		money.Super.IsReady = true;

		// AutoFire=yes: fired from the house's list once charged, then
		// recharging; not while on hold, not charged or not the house's.
		CCINIClass later;
		later.WriteString("W15AMONEY", "AutoFire", "yes");
		Library::Read_Super_Weapon_Type(&money.Type, &later);
		Check("alpha4 AutoFire read, the clone kept", Library::Alpha4::Auto_Fires(&money.Type)
			&& Library::Alpha4::Money(&money.Type) == 2000);
		Check("alpha4 AutoFire: not in the house's list: not fired",
			!Library::Alpha4::Auto_Fire(&house, &money.Super) && house.Balance == 2100);
		house.Supers.AddItem(&money.Super);
		money.Super.RechargeTimer.StartTime = Unsorted::CurrentFrame;
		money.Super.RechargeTimer.TimeLeft = 0;
		money.Super.IsSuspended = true;
		Check("alpha4 AutoFire: on hold: not fired", !Library::Alpha4::Auto_Fire(&house, &money.Super)
			&& house.Balance == 2100);
		money.Super.IsSuspended = false;
		Check("alpha4 AutoFire: charged: fired", Library::Alpha4::Auto_Fire(&house, &money.Super)
			&& house.Balance == 4100 && !money.Super.IsReady && money.Super.RechargeTimer.TimeLeft == 900);
		Check("alpha4 AutoFire: recharging: not fired again", !Library::Alpha4::Auto_Fire(&house, &money.Super)
			&& house.Balance == 4100);
		house.Supers.RemoveItem(house.Supers.FindItemIndex(&money.Super));

		// Another Type= ends the clone; AutoFire stays the type's.
		CCINIClass stock;
		stock.WriteString("W15AMONEY", "Type", "Nuke");
		Library::Read_Super_Weapon_Type(&money.Type, &stock);
		Check("alpha4: Type=Nuke ends the clone", !Library::Alpha4::Is_Clone(&money.Type)
			&& Library::Alpha4::Money(&money.Type) == 0 && Library::Alpha4::Auto_Fires(&money.Type));
	}
	{
		Weapon sat(house, -1);
		std::strcpy(sat.Type.ID, "W15ASPYSAT");
		CCINIClass ini;
		ini.WriteString("W15ASPYSAT", "Type", "SpySat");
		Library::Read_Super_Weapon_Type(&sat.Type, &ini);
		Check("alpha4 spy satellite clone made", Library::Alpha4::Is_Spy_Sat_Clone(&sat.Type)
			&& !Library::Alpha4::Is_Money_Clone(&sat.Type) && Library::Alpha3::AI_Kind(&sat.Type) == 0);
		house.MapIsClear = false;
		Unsorted::CurrentSWType = 99;
		sat.Super.Launch(CellStruct{8, 6}, true);
		Check("alpha4 spy satellite clone: the map uncovered for its owner", house.MapIsClear
			&& Unsorted::CurrentSWType == -1);
		house.MapIsClear = false;
		sat.Super.IsReady = false;
		sat.Super.Launch(CellStruct{8, 6}, false);
		Check("alpha4 spy satellite clone: not ready: nothing", !house.MapIsClear);
	}
	Library::Clear();
	Unsorted::CurrentSWType = -1;
}

// --- 0x65E660 ---------------------------------------------------------------

// An aircraft that notes ScenarioInit when it is put down.
struct Craft final : FakeAircraft
{
	bool Unlimbo(CoordStruct const & coords, DirType facing) override
	{
		InitAtUnlimbo = Unsorted::ScenarioInit;
		return FakeAircraft::Unlimbo(coords, facing);
	}
	int InitAtUnlimbo = -1;
};

// Makes Crafts; the `Fail`th one made (from 0) and those after it cannot be
// put down; with `None` it makes nothing.
struct CraftType final : AircraftTypeClass
{
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		InitAtCreate = Unsorted::ScenarioInit;
		++Asked;
		if (None) {
			return nullptr;
		}
		Craft * const craft = new Craft;
		craft->Owner = owner;
		craft->UnlimboResult = static_cast<int>(Made.size()) < Fail;
		Made.push_back(craft);
		return craft;
	}
	std::vector<Craft *> Made;
	int Fail = 99;
	bool None = false;
	int Asked = 0;
	int InitAtCreate = -1;
};

struct ManType final : InfantryTypeClass
{
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		FakeInfantry * const man = new FakeInfantry;
		man->Owner = owner;
		man->AbstractFlags = FootFlags; // as the game's constructor leaves it
		Made.push_back(man);
		return man;
	}
	std::vector<FakeInfantry *> Made;
};

struct TankType final : UnitTypeClass
{
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		FakeUnit * const tank = new FakeUnit;
		tank->Owner = owner;
		tank->AbstractFlags = FootFlags;
		Made.push_back(tank);
		return tank;
	}
	std::vector<FakeUnit *> Made;
};

void TestCreateParadrop(World & world)
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	house.StartingEdge = 0;
	static CraftType * craftType = new CraftType;
	static ManType * manType = new ManType;
	AircraftTypeClass * crafts[1] = {craftType};
	InfantryTypeClass * men[1] = {manType};
	LentArray<AircraftTypeClass *> lentCrafts(AircraftTypeClass::Array, crafts, 1);
	LentArray<InfantryTypeClass *> lentMen(InfantryTypeClass::Array, men, 1);
	CellClass * const target = &world.At(6, 6);
	auto reset = [] {
		craftType->Made.clear();
		craftType->Fail = 99;
		craftType->None = false;
		craftType->Asked = 0;
		manType->Made.clear();
	};
	// The aircraft put down are the test's to delete (those that were not
	// are deleted already), and their passengers.
	auto forget = [] {
		for (std::size_t i = 0; i < craftType->Made.size() && static_cast<int>(i) < craftType->Fail; ++i) {
			Craft * const craft = craftType->Made[i];
			craft->Passengers.FirstPassenger = nullptr;
			craft->Passengers.NumPassengers = 0;
			delete craft;
		}
		for (FakeInfantry * man : manType->Made) {
			delete man;
		}
	};

	// Two, each with three of kind 0 aboard.
	reset();
	Unsorted::ScenarioInit = 0;
	int const made = Reinforcements::Create_Paradrop(&house, 0, 2, Mission::ParadropApproach, target, nullptr, 0, 3);
	Check("drop: two made", made == 2 && craftType->Made.size() == 2 && Unsorted::ScenarioInit == 0);
	bool each = true;
	for (Craft * craft : craftType->Made) {
		each = each && craft->Spawned && craft->Owner == &house && craft->CurrentMission == Mission::ParadropApproach
			&& craft->TargetsSet == 1 && craft->LastTargetSet == target && craft->DestinationsSet == 0
			&& craft->Unlimbos == 1 && craft->LastUnlimboFacing == static_cast<DirType>(0)
			&& craft->InitAtUnlimbo == 1 && craft->HasPassengers && craft->Passengers.NumPassengers == 3;
	}
	Check("drop: spawned, sent, put down in ScenarioInit, three aboard", each && craftType->InitAtCreate == 1);
	bool limbo = manType->Made.size() == 6;
	for (FakeInfantry * man : manType->Made) {
		limbo = limbo && man->Owner == &house && man->Limbos == 2; // once here, once by AddPassenger
	}
	Check("drop: six passengers, each out of the world", limbo);
	forget();

	// No passengers for kind -1 or a count of 0.
	reset();
	Check("drop: kind -1: none aboard", Reinforcements::Create_Paradrop(&house, 0, 1, Mission::Guard, target, nullptr, -1, 3) == 1
		&& !craftType->Made[0]->HasPassengers && manType->Made.empty()
		&& craftType->Made[0]->CurrentMission == Mission::Guard);
	forget();
	reset();
	Check("drop: none to carry: none aboard", Reinforcements::Create_Paradrop(&house, 0, 1, Mission::Guard, nullptr, nullptr, 0, 0) == 1
		&& !craftType->Made[0]->HasPassengers && craftType->Made[0]->TargetsSet == 0 && manType->Made.empty());
	forget();

	// The second cannot be put down: deleted, and the answer is one less
	// than the number made before it (0); the third is not tried.
	reset();
	craftType->Fail = 1;
	Check("drop: the second not put down: 0", Reinforcements::Create_Paradrop(&house, 0, 3, Mission::Guard, target, nullptr, 0, 1) == 0
		&& craftType->Asked == 2 && manType->Made.size() == 1);
	forget();
	reset();
	craftType->Fail = 0;
	Check("drop: the first not put down: -1", Reinforcements::Create_Paradrop(&house, 0, 2, Mission::Guard, target, nullptr, 0, 1) == -1
		&& craftType->Asked == 1 && manType->Made.empty());
	forget();

	// Nothing made: the number so far.
	reset();
	craftType->None = true;
	Check("drop: none made: 0", Reinforcements::Create_Paradrop(&house, 0, 2, Mission::Guard, target, nullptr, 0, 1) == 0
		&& craftType->Asked == 1 && Unsorted::ScenarioInit == 0);
	reset();

	// Library Alpha 4 (RockPatch 1.07): a Type=NewParaDrop clone's
	// ParaDropUnits= drop from its plane, ParaDropUnitsNum= of each aboard
	// one plane; the infantry path untouched otherwise.
	{
		static TankType * tankType = new TankType;
		std::strcpy(tankType->ID, "W15ATANK");
		tankType->ArrayIndex = 0;
		UnitTypeClass * tanks[1] = {tankType};
		LentArray<UnitTypeClass *> lentTanks(UnitTypeClass::Array, tanks, 1);
		SuperWeaponTypeClass type;
		std::strcpy(type.ID, "W15AVEHICLES");
		CCINIClass ini;
		ini.WriteString("W15AVEHICLES", "Type", "NewParaDrop");
		ini.WriteString("W15AVEHICLES", "ParaDropUnits", "W15ATANK,W15ATANK");
		ini.WriteString("W15AVEHICLES", "ParaDropUnitsNum", "2,1");
		Library::Select(Library::Id::Alpha4);
		Library::Read_Super_Weapon_Type(&type, &ini);
		reset();
		tankType->Made.clear();
		Library::Alpha4::Drop_Units(&house, 0, target, &type);
		bool aboard = craftType->Made.size() == 2 && manType->Made.empty() && tankType->Made.size() == 3;
		for (std::size_t i = 0; aboard && i < 2; ++i) {
			Craft const * const craft = craftType->Made[i];
			aboard = craft->HasPassengers && craft->Passengers.NumPassengers == (i == 0 ? 2 : 1)
				&& craft->CurrentMission == Mission::ParadropApproach && craft->LastTargetSet == target;
		}
		for (FakeUnit * tank : tankType->Made) {
			aboard = aboard && tank->Owner == &house && tank->Limbos == 2;
		}
		Check("alpha4 vehicles: one plane per entry, its number aboard, no infantry", aboard);
		forget();
		for (FakeUnit * tank : tankType->Made) {
			delete tank;
		}
		reset();
		tankType->Made.clear();
		Check("alpha4: outside the vehicle drop, infantry as before",
			Reinforcements::Create_Paradrop(&house, 0, 1, Mission::Guard, target, nullptr, 0, 2) == 1
			&& manType->Made.size() == 2 && tankType->Made.empty());
		forget();
		reset();
		ini.WriteString("W15AVEHICLES", "ParaDropUnitsNum", "2");
		Library::Read_Super_Weapon_Type(&type, &ini);
		Library::Alpha4::Drop_Units(&house, 0, target, &type);
		Check("alpha4 vehicles: counts short: none", craftType->Made.empty() && tankType->Made.empty());
		ini.WriteString("W15AVEHICLES", "ParaDropUnitsNum", "2,1");
		Library::Read_Super_Weapon_Type(&type, &ini);
		Library::Select(Library::Id::Alpha3);
		Library::Alpha4::Drop_Units(&house, 0, target, &type);
		Check("alpha4 vehicles, alpha3: none", craftType->Made.empty() && tankType->Made.empty());
		Library::Clear();
		reset();
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules
	static World theWorld;
	worldPointer = &theWorld;
	TestSum();
	TestRefused(theWorld);
	TestNuke(theWorld);
	TestCurtain(theWorld);
	TestStormAndDominator(theWorld);
	TestChronosphere(theWorld);
	TestMutator(theWorld);
	TestForceShield(theWorld);
	TestDrops(theWorld);
	TestFireAndAnimationClones(theWorld);
	TestMoneyAndSpySatClones(theWorld);
	TestCreateParadrop(theWorld);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
