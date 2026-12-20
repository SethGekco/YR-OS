// VERIFIES 0x6F3330 (TechnoClass::SelectWeapon)
// Slot 185, the weapon slot an object uses against a target. The fakes
// answer the slot with 0, so the body is called by its qualified name.
// Expected values are worked out by hand from the pseudocode and the
// disassembly.
#include "fakes.h"
#include "w12a_typerules.h"
#include "w13a_lastingrules.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <cstring>

namespace
{

int failures = 0;

void CheckIs(char const * what, int got, int expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %d, expected %d\n", what, got, expected);
		++failures;
	}
}

class PlainTechnoType : public TechnoTypeClass
{
public:
	PlainTechnoType() = default;
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
};

// A shooter whose naval answer (slot 186) the test sets.
struct Shooter : FakeTechno
{
	using FakeTechno::FakeTechno;
	int SelectNavalTargeting(AbstractClass * target) const override
	{
		++NavalAsked;
		LastNavalTarget = target;
		return Naval;
	}
	int Naval = -1;
	mutable int NavalAsked = 0;
	mutable AbstractClass * LastNavalTarget = nullptr;
};

// A target that says where it is.
struct Victim : FakeTechno
{
	using FakeTechno::FakeTechno;
	bool IsInAir() const override { return Flying; }
	CellClass * GetCell() const override { return Under; }
	bool Flying = false;
	CellClass * Under = nullptr;
};

// A cell that says whether it is ground.
struct Ground : CellClass
{
	bool IsOnFloor() const override { return OnFloor; }
	bool IsInAir() const override { return InAir; }
	bool OnFloor = true;
	bool InAir = false;
};

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	// Type destructors tell the rules (w13a_lastingrules.h).
	W13a::UseLastingRules();
	static PlainTechnoType type;
	static PlainTechnoType victimType;
	static WeaponTypeClass primary;
	static WeaponTypeClass secondary;
	static WarheadTypeClass primaryWarhead;
	static WarheadTypeClass secondaryWarhead;
	static BulletTypeClass primaryBullet;
	static BulletTypeClass secondaryBullet;
	static HouseClass house;
	static HouseClass enemy;
	house.ArrayIndex = 0;
	enemy.ArrayIndex = 1;
	primary.Warhead = &primaryWarhead;
	primary.Projectile = &primaryBullet;
	secondary.Warhead = &secondaryWarhead;
	secondary.Projectile = &secondaryBullet;
	// Both warheads hurt nothing unless a test says so.
	for (double & verse : primaryWarhead.Verses) {
		verse = 0.0;
	}
	for (double & verse : secondaryWarhead.Verses) {
		verse = 0.0;
	}
	type.Weapon[0].WeaponType = &primary;
	type.Weapon[1].WeaponType = &secondary;
	type.OpenTransportWeapon = -1;
	type.LandTargeting = 0;
	victimType.Armor = 3;

	Shooter shooter;
	shooter.TypePtr = &type;
	shooter.Owner = &house;
	static CellClass land;
	land.Land = LandType::Clear;
	static CellClass water;
	water.Land = LandType::Water;
	static CellClass beach;
	beach.Land = LandType::Beach;
	Victim victim;
	victim.TypePtr = &victimType;
	victim.Owner = &enemy;
	victim.Under = &land;
	AbstractClass * const target = &victim;
	auto const pick = [&](AbstractClass * what) { return shooter.TechnoClass::SelectWeapon(what); };

	CheckIs("nothing special: the primary", pick(target), 0);
	CheckIs("no target", pick(nullptr), 0);

	// A multi-turret type answers its current weapon number.
	type.TurretCount = 3;
	shooter.CurrentWeaponNumber = 2;
	CheckIs("multi-turret: the current weapon", pick(target), 2);
	shooter.CurrentWeaponNumber = -1;
	CheckIs("multi-turret: none current", pick(target), 0);
	shooter.CurrentWeaponNumber = 2;
	CheckIs("multi-turret: without a target too", pick(nullptr), 2);
	type.TurretCount = 0;
	shooter.CurrentWeaponNumber = 0;

	// Missing weapons, NeverUse.
	type.Weapon[1].WeaponType = nullptr;
	secondary.AreaFire = true;
	shooter.CurrentMission = Mission::Unload;
	CheckIs("no secondary", pick(target), 0);
	type.Weapon[1].WeaponType = &secondary;
	CheckIs("area fire while unloading", pick(target), 1);
	type.Weapon[0].WeaponType = nullptr;
	CheckIs("no primary", pick(target), 0);
	type.Weapon[0].WeaponType = &primary;
	secondary.NeverUse = true;
	CheckIs("a secondary never to be used", pick(target), 0);
	secondary.NeverUse = false;
	shooter.CurrentMission = Mission::Guard;
	CheckIs("area fire while guarding", pick(target), 0);
	secondary.AreaFire = false;

	// A passenger of an open-topped transport.
	shooter.InOpenToppedTransport = true;
	CheckIs("open topped: no weapon named", pick(target), 0);
	type.OpenTransportWeapon = 1;
	CheckIs("open topped: the type's weapon", pick(target), 1);
	type.OpenTransportWeapon = 0;
	secondary.AreaFire = true;
	shooter.CurrentMission = Mission::Unload;
	CheckIs("open topped: weapon 0 before anything else", pick(target), 0);
	shooter.InOpenToppedTransport = false;
	CheckIs("not riding: the rest decides", pick(target), 1);
	secondary.AreaFire = false;
	shooter.CurrentMission = Mission::Guard;
	type.OpenTransportWeapon = -1;

	// A gattling: twice the stage, plus one against aircraft with AA.
	type.IsGattling = true;
	shooter.CurrentGattlingStage = 2;
	CheckIs("gattling: ground", pick(target), 4);
	secondaryBullet.AA = true;
	CheckIs("gattling: AA but a ground target", pick(target), 4);
	victim.Flying = true;
	CheckIs("gattling: AA against a flying target", pick(target), 5);
	secondaryBullet.AA = false;
	CheckIs("gattling: no AA", pick(target), 4);
	// A multi-turret gattling is a gattling.
	type.TurretCount = 3;
	shooter.CurrentWeaponNumber = 1;
	CheckIs("gattling: with several turrets", pick(target), 4);
	type.TurretCount = 0;
	shooter.CurrentWeaponNumber = 0;
	victim.Flying = false;
	type.IsGattling = false;
	shooter.CurrentGattlingStage = 0;

	// A locomotor primary against a building.
	primaryWarhead.IsLocomotor = true;
	CheckIs("locomotor: a vehicle target", pick(target), 0);
	Victim hut(AbstractType::Building);
	hut.TypePtr = &victimType;
	hut.Owner = &enemy;
	hut.Under = &land;
	CheckIs("locomotor: a building target", pick(&hut), 1);
	// LIBRARY Delta6 (Phobos 0.5's fix): not when the secondary is a
	// locomotor weapon too.
	secondaryWarhead.IsLocomotor = true;
	CheckIs("locomotor: both, gamemd's secondary", pick(&hut), 1);
	Library::Clear();
	Library::Select(Library::Id::Delta6);
	CheckIs("locomotor, delta6: both, the primary", pick(&hut), 0);
	secondaryWarhead.IsLocomotor = false;
	CheckIs("locomotor, delta6: a plain secondary", pick(&hut), 1);
	Library::Clear();
	primaryWarhead.IsLocomotor = false;
	CheckIs("no locomotor: a building target", pick(&hut), 0);

	// A drain weapon.
	secondary.DrainWeapon = true;
	CheckIs("drain: the target cannot be drained", pick(target), 0);
	victimType.Drainable = true;
	CheckIs("drain: an enemy that can", pick(target), 1);
	shooter.DrainTarget = &hut;
	CheckIs("drain: already draining", pick(target), 0);
	shooter.DrainTarget = nullptr;
	victim.Owner = &house;
	CheckIs("drain: an ally", pick(target), 0);
	victim.Owner = &enemy;
	secondary.DrainWeapon = false;
	CheckIs("drain: no drain weapon", pick(target), 0);
	victimType.Drainable = false;

	// A cell: land (or a bridge head for a Naval type) with LandTargeting 2.
	Ground cell;
	cell.Land = LandType::Clear;
	CheckIs("cell: land targeting 0", pick(&cell), 0);
	type.LandTargeting = 2;
	CheckIs("cell: land targeting 2 on land", pick(&cell), 1);
	cell.InAir = true;
	CheckIs("cell: in the air", pick(&cell), 0);
	cell.InAir = false;
	cell.OnFloor = false;
	CheckIs("cell: not ground", pick(&cell), 0);
	cell.OnFloor = true;
	cell.Land = LandType::Water;
	CheckIs("cell: water", pick(&cell), 0);
	cell.Flags = 0x100;
	CheckIs("cell: a bridge head over water, not a naval type", pick(&cell), 0);
	type.Naval = true;
	CheckIs("cell: a bridge head over water, a naval type", pick(&cell), 1);
	cell.Flags = 0;
	CheckIs("cell: water, a naval type", pick(&cell), 0);
	type.Naval = false;
	type.LandTargeting = 0;

	// What the warheads can hurt (the target's armor is 3).
	secondaryWarhead.Verses[3] = 0.5;
	CheckIs("verses: only the secondary hurts it", pick(target), 1);
	primaryWarhead.Verses[3] = 1.0;
	CheckIs("verses: both hurt it, on land", pick(target), 0);
	type.LandTargeting = 2;
	CheckIs("verses: on land with land targeting 2", pick(target), 1);
	victim.Flying = true;
	CheckIs("verses: flying, no AA", pick(target), 0);
	secondaryBullet.AA = true;
	CheckIs("verses: flying, AA", pick(target), 1);
	secondaryBullet.AA = false;
	victim.Flying = false;
	type.LandTargeting = 0;
	// On water (or a beach), off a bridge and not flying: slot 186.
	victim.Under = &water;
	shooter.Naval = 7;
	CheckIs("water: the naval answer", pick(target), 7);
	shooter.Naval = -1;
	CheckIs("water: no naval answer", pick(target), 0);
	victim.Under = &beach;
	shooter.Naval = 1;
	CheckIs("beach: the naval answer", pick(target), 1);
	int const asked = shooter.NavalAsked;
	victim.OnBridge = true;
	type.LandTargeting = 2;
	CheckIs("on a bridge: as on land", pick(target), 1);
	CheckIs("on a bridge: slot 186 is not asked", shooter.NavalAsked, asked);
	victim.OnBridge = false;
	victim.Flying = true;
	CheckIs("flying over water: not naval, not land", pick(target), 0);
	CheckIs("flying over water: slot 186 is not asked", shooter.NavalAsked, asked);
	victim.Flying = false;
	type.LandTargeting = 0;
	victim.Under = &land;
	// A secondary that cannot hurt it never gets that far.
	secondaryWarhead.Verses[3] = 0.0;
	victim.Under = &water;
	CheckIs("verses: the secondary cannot hurt it", pick(target), 0);
	victim.Under = &land;
	primaryWarhead.Verses[3] = 0.0;

	// An electric assault secondary against an Overpowerable building of
	// a house the owner may overpower (its own).
	{
		static BuildingTypeClass coil;
		FakeBuilding tesla;
		tesla.Type = &coil;
		tesla.Owner = &house;
		secondaryWarhead.ElectricAssault = true;
		CheckIs("overpower: a type that cannot be overpowered", pick(&tesla), 0);
		coil.Overpowerable = true;
		CheckIs("overpower: an own tesla coil", pick(&tesla), 1);
		tesla.Owner = &enemy;
		CheckIs("overpower: an enemy's", pick(&tesla), 0);
		tesla.Owner = &house;
		secondaryWarhead.ElectricAssault = false;
		CheckIs("overpower: no electric assault", pick(&tesla), 0);

		// An air strike secondary: only a CanC4 building that is not both
		// a resource gatherer and a resource destination.
		secondaryWarhead.Airstrike = true;
		CheckIs("air strike: not a CanC4 building", pick(&tesla), 0);
		coil.CanC4 = true;
		CheckIs("air strike: a CanC4 building", pick(&tesla), 1);
		coil.ResourceDestination = true;
		CheckIs("air strike: a destination only", pick(&tesla), 1);
		coil.ResourceGatherer = true;
		CheckIs("air strike: gatherer and destination", pick(&tesla), 0);
		coil.ResourceDestination = false;
		CheckIs("air strike: a gatherer only", pick(&tesla), 1);
		// Nothing else chooses the secondary with an air strike weapon.
		secondary.AreaFire = true;
		shooter.CurrentMission = Mission::Unload;
		CheckIs("air strike: a vehicle target", pick(target), 0);
		secondary.AreaFire = false;
		shooter.CurrentMission = Mission::Guard;
		// LIBRARY Delta6 AirstrikeTargets= (Phobos 0.5): a vehicle with
		// units; a CanC4 building no more with units alone.
		{
			CCINIClass ini;
			std::strcpy(secondaryWarhead.ID, "W8USTRIKE");
			ini.WriteString("W8USTRIKE", "AirstrikeTargets", "units");
			Library::Clear();
			Library::Select(Library::Id::Delta6);
			Library::Read_Warhead_Type(&secondaryWarhead, &ini);
			CheckIs("delta6, AirstrikeTargets=units: a vehicle target", pick(target), 1);
			CheckIs("delta6, AirstrikeTargets=units: a CanC4 building", pick(&tesla), 0);
			Library::Clear();
			Library::Select(Library::Id::Delta5);
			Library::Read_Warhead_Type(&secondaryWarhead, &ini);
			CheckIs("delta5: a vehicle target, gamemd's", pick(target), 0);
			CheckIs("delta5: a CanC4 building, gamemd's", pick(&tesla), 1);
			Library::Clear();
			secondaryWarhead.ID[0] = '\0';
		}
		secondaryWarhead.Airstrike = false;

		// An overpowered building picks its secondary.
		coil.Weapon[0].WeaponType = &primary;
		coil.Weapon[1].WeaponType = &secondary;
		coil.OpenTransportWeapon = -1;
		tesla.IsOverpowered = false;
		CheckIs("building: not overpowered", tesla.TechnoClass::SelectWeapon(target), 0);
		tesla.IsOverpowered = true;
		CheckIs("building: overpowered", tesla.TechnoClass::SelectWeapon(target), 1);
		coil.Weapon[0].WeaponType = nullptr;
		coil.Weapon[1].WeaponType = nullptr;
	}

	// A kamikaze aircraft.
	{
		static AircraftTypeClass planeType;
		FakeAircraft plane;
		plane.Type = &planeType;
		plane.Owner = &house;
		planeType.Weapon[0].WeaponType = &primary;
		planeType.Weapon[1].WeaponType = &secondary;
		planeType.OpenTransportWeapon = -1;
		plane.IsKamikaze = false;
		CheckIs("aircraft: not a kamikaze", plane.TechnoClass::SelectWeapon(target), 0);
		plane.IsKamikaze = true;
		CheckIs("aircraft: a kamikaze", plane.TechnoClass::SelectWeapon(target), 1);
		planeType.Weapon[0].WeaponType = nullptr;
		planeType.Weapon[1].WeaponType = nullptr;
	}

	type.Weapon[0].WeaponType = nullptr;
	type.Weapon[1].WeaponType = nullptr;
	W13a::UseLastingRules();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
