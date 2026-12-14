// Library Delta 3 (Phobos 0.3 and 0.3.0.1), batch b, second part: 0.3's
// fixes of the firer and the weapon (src/library/delta3fixes.cpp) on the
// wave 10a world: the railgun's end at a building's TargetCoordOffset= and
// a bridge's height (TechnoClass::FireRailgun); the lead aim at a
// building's TargetCoordOffset= (TechnoClass::GetLeadAimCoords: the fire
// angle and the target lines); a projectile keeping its firer's house once
// the firer is gone (BulletClass::PointerExpired); an open-topped
// transport's range from a passenger's OpenTransportWeapon=
// (TechnoClass::GetWeaponRange); nested passengers dying by the
// transport's killer (TechnoClass::KillPassengers); an animation's owner;
// a building's laser of the weapon firing; the nuke's Bright=; the EMPulse
// projectile's weapon. The burst side of a laser is w13a_fire_test's; the
// creation sites of the owned animations (explosions, trailers, the Play
// Anim action, a bomb's) and of the nuke and EMPulse projectiles are
// checked by the code review. Delta 2 keeps gamemd's ways.
#include "w12n_common.h"
#include "fakes.h"
#include "anim/animclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullet/bulletclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "library/delta3.h"
#include "library/library.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"
#include <cstdio>
#include <memory>

using namespace W10a;
using namespace W12n;

namespace {

// A building standing where its Location says, taking no harm.
struct Tower : FakeBuilding
{
	CoordStruct * GetCoords(CoordStruct * result) const override
	{
		*result = Location;
		return result;
	}
	CoordStruct * GetCenterCoords(CoordStruct * result) const override
	{
		*result = Location;
		return result;
	}
	DamageState ReceiveDamage(int *, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *) override
	{
		++Hits;
		return DamageState::Unaffected;
	}
	int Hits = 0;
};

// A passenger telling who killed it.
struct Rider : FakeUnit
{
	void RegisterDestruction(TechnoClass * destroyer) override
	{
		Killer = destroyer;
		++Deaths;
	}
	TechnoClass * Killer = nullptr;
	int Deaths = 0;
};

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

void Choose(Library::Id id)
{
	Library::Clear();
	Library::Select(id);
}

void TestAim(World & world)
{
	world.Reset();
	HouseTypeClass & country = *new HouseTypeClass; // kept
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	static UnitTypeClass gunType;
	static BuildingTypeClass towerType;
	towerType.TargetCoordOffset = CoordStruct{40, -30, 300};
	static WarheadTypeClass warhead;
	static WeaponTypeClass rail;
	rail.Warhead = &warhead;
	rail.AmbientDamage = 0;
	FakeUnit gun;
	Place(gun, Centre(5, 5));
	gun.Type = &gunType;
	gun.Owner = house.get();
	Tower tower;
	Place(tower, Centre(8, 5));
	tower.Type = &towerType;
	tower.Owner = house.get();
	CoordStruct const source = Centre(5, 5, 100);
	CoordStruct const offset{8 * 256 + 128 + 40, 5 * 256 + 128 - 30, 300};

	Choose(Library::Id::Delta3);
	CoordStruct end{};
	gun.FireRailgun(&end, source, &tower, &rail);
	Check("railgun: to the building's TargetCoordOffset", Same(end, offset));
	gun.Target = &tower;
	CoordStruct aim{};
	gun.GetLeadAimCoords(&aim);
	Check("lead aim: the building's TargetCoordOffset", Same(aim, offset));
	CellClass & bridge = world.At(9, 6);
	bridge.Flags |= static_cast<unsigned>(CellFlag::BridgeHead);
	CoordStruct floor{};
	bridge.GetCoords(&floor);
	gun.FireRailgun(&end, source, &bridge, &rail);
	Check("railgun: a bridge at its height", end.X == floor.X && end.Y == floor.Y
		&& end.Z == floor.Z + Unsorted::BridgeHeight);

	Choose(Library::Id::Delta2);
	gun.FireRailgun(&end, source, &tower, &rail);
	Check("Delta2: the railgun to the building's position", Same(end, tower.Location));
	gun.GetLeadAimCoords(&aim);
	Check("Delta2: the lead aim at its centre", Same(aim, tower.Location));
	gun.FireRailgun(&end, source, &bridge, &rail);
	Check("Delta2: a bridge at the ground", end.Z == floor.Z);
	bridge.Flags &= ~static_cast<unsigned>(CellFlag::BridgeHead);
	gun.Target = nullptr;
	Library::Clear();
}

void TestFirers(World & world)
{
	world.Reset();
	HouseTypeClass & country = *new HouseTypeClass; // kept
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	auto other = std::make_unique<HouseClass>();
	other->Type = &country;
	static UnitTypeClass gunType;
	FakeUnit gun;
	gun.Type = &gunType;
	gun.Owner = house.get();

	// The firer's house kept.
	Choose(Library::Id::Delta3);
	BulletClass & shell = *new BulletClass; // kept
	shell.Owner = &gun;
	Check("bullet: the firer's house", Library::Delta3::Bullet_House(&shell) == house.get());
	shell.PointerExpired(&gun, true);
	Check("bullet: the firer gone, its house kept", shell.Owner == nullptr
		&& Library::Delta3::Bullet_House(&shell) == house.get());
	BulletClass & stray = *new BulletClass; // kept
	Check("bullet: never fired by anyone, no house", Library::Delta3::Bullet_House(&stray) == nullptr);
	Choose(Library::Id::Delta2);
	BulletClass & old = *new BulletClass; // kept
	old.Owner = &gun;
	old.PointerExpired(&gun, true);
	Check("Delta2: the firer gone, no house", Library::Delta3::Bullet_House(&old) == nullptr);

	// An animation's owner: given when it has none.
	Choose(Library::Id::Delta3);
	AnimClass anim;
	Library::Delta3::Own_Anim(&anim, house.get());
	Check("anim: owned", anim.Owner == house.get());
	Library::Delta3::Own_Anim(&anim, other.get());
	Check("anim: an owner kept", anim.Owner == house.get());
	Choose(Library::Id::Delta2);
	AnimClass plain;
	Library::Delta3::Own_Anim(&plain, house.get());
	Check("Delta2: no owner", plain.Owner == nullptr);

	// A building's laser, the nuke's Bright=, the EMPulse projectile.
	static WeaponTypeClass primary;
	static WeaponTypeClass secondary;
	primary.Bright = false;
	secondary.Bright = true;
	gunType.Weapon[0].WeaponType = &primary;
	gunType.Weapon[1].WeaponType = &secondary;
	Choose(Library::Id::Delta3);
	Check("laser: the weapon firing's", Library::Delta3::Laser_Weapon(&gun, &secondary) == &secondary);
	Check("nuke: the weapon's Bright", Library::Delta3::Nuke_Bright(&secondary, false)
		&& !Library::Delta3::Nuke_Bright(&primary, true));
	BulletClass & pulse = *new BulletClass; // kept
	Library::Delta3::Pulse_Weapon(&pulse, &secondary);
	Check("EMPulse: the projectile carries the weapon", pulse.WeaponType == &secondary);
	Choose(Library::Id::Delta2);
	Check("Delta2: the first weapon's laser", Library::Delta3::Laser_Weapon(&gun, &secondary) == &primary);
	Check("Delta2: gamemd's Bright", !Library::Delta3::Nuke_Bright(&secondary, false)
		&& Library::Delta3::Nuke_Bright(&primary, true));
	BulletClass & bare = *new BulletClass; // kept
	Library::Delta3::Pulse_Weapon(&bare, &secondary);
	Check("Delta2: no weapon", bare.WeaponType == nullptr);
	gunType.Weapon[0].WeaponType = nullptr;
	gunType.Weapon[1].WeaponType = nullptr;
	Library::Clear();
}

void TestTransports(World & world)
{
	world.Reset();
	HouseTypeClass & country = *new HouseTypeClass; // kept
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;

	// OpenTransportWeapon=: the passenger's weapon 1 (6 cells), not its
	// first (4 cells), under the transport's 10.
	static UnitTypeClass carrierType;
	static UnitTypeClass riderType;
	static WeaponTypeClass cannon;
	static WeaponTypeClass rifle;
	static WeaponTypeClass rocket;
	cannon.Range = 2560;
	rifle.Range = 1024;
	rocket.Range = 1536;
	carrierType.OpenTopped = true;
	carrierType.Weapon[0].WeaponType = &cannon;
	riderType.Weapon[0].WeaponType = &rifle;
	riderType.Weapon[1].WeaponType = &rocket;
	riderType.OpenTransportWeapon = 1;
	FakeUnit carrier;
	carrier.Type = &carrierType;
	carrier.Owner = house.get();
	Rider rider;
	rider.Type = &riderType;
	rider.Owner = house.get();
	carrier.Passengers.FirstPassenger = &rider;
	carrier.Passengers.NumPassengers = 1;
	Choose(Library::Id::Delta3);
	CheckIs("open-topped: the passenger's OpenTransportWeapon", carrier.GetWeaponRange(0), 1536);
	riderType.OpenTransportWeapon = -1;
	CheckIs("open-topped: none set, its first", carrier.GetWeaponRange(0), 1024);
	riderType.OpenTransportWeapon = 1;
	Choose(Library::Id::Delta2);
	CheckIs("Delta2: the passenger's first", carrier.GetWeaponRange(0), 1024);
	carrier.Passengers.FirstPassenger = nullptr;
	carrier.Passengers.NumPassengers = 0;

	// Nested passengers: the transport's killer at every level.
	FakeUnit killer;
	killer.Type = &carrierType;
	killer.Owner = house.get();
	auto nest = [&](Rider & middle, Rider & inner) {
		for (Rider * each : {&middle, &inner}) {
			each->Type = &riderType;
			each->Owner = house.get();
			each->IsAlive = true;
		}
		carrier.Passengers.FirstPassenger = &middle;
		carrier.Passengers.NumPassengers = 1;
		middle.Passengers.FirstPassenger = &inner;
		middle.Passengers.NumPassengers = 1;
		carrier.KillPassengers(&killer);
	};
	Choose(Library::Id::Delta3);
	{
		Rider middle;
		Rider inner;
		nest(middle, inner);
		Check("nested: the killer for both", middle.Killer == &killer && inner.Killer == &killer
			&& middle.Deaths == 1 && inner.Deaths == 1);
	}
	Choose(Library::Id::Delta2);
	{
		Rider middle;
		Rider inner;
		nest(middle, inner);
		Check("Delta2: the inner one killed by its transport", middle.Killer == &killer && inner.Killer == &middle);
	}
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestAim(world);
	TestFirers(world);
	TestTransports(world);
	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
