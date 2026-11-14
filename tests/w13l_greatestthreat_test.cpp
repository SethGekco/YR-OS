// VERIFIES 0x4D9920
// VERIFIES 0x51E140
// VERIFIES 0x445F00
// The greatest-threat searches of FootClass, InfantryClass and
// BuildingClass (slot 241, wave 13b lower range), run by their qualified
// names. TechnoClass's search (0x6F8DF0, converted in wave 14b) is real:
// each search here is checked to do what TechnoClass's own search does
// with the threat bits expected (tests/w14u_threatwatch.h: the same guard
// range asked, the same candidates of its field weighed, asked the fire
// error and let past the class bits, the same answer), or to make none.
// Expected threat bits by hand from the disassembly; the distances are
// worked out by hand (3000 and 2390 apart in X and Z: 3835.6, under
// 0xF00; 3000 and 2400: 3841.9, not).
#include "w14u_threatwatch.h"
#include "w12a_typerules.h"

#include "bullettype/bullettypeclass.h"
#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "rules/rulesclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

CoordStruct Centre(int x, int y)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

// A computer player's house whose chosen enemy is the field's.
struct Computer
{
	Computer()
	{
		House.Type = &Country;
		House.ArrayIndex = 0;
		House.EnemyHouseIndex = W14u::Field::EnemyIndex;
	}
	HouseTypeClass Country;
	HouseClass House;
};

void Ready(TechnoClass & t, HouseClass & owner, CoordStruct const & where)
{
	t.Owner = &owner;
	t.Location = where;
	t.InLimbo = false;
	t.IsOnMap = true;
	t.IsAlive = true;
	t.Health = 100;
	t.CurrentMission = Mission::Guard;
}

void TestFoot()
{
	Computer c;
	UnitTypeClass type;
	W14u::Searcher<FakeUnit> foot;
	foot.Type = &type;
	Ready(foot, c.House, Centre(5, 5));
	CoordStruct where = Centre(5, 5);
	auto call = [&](unsigned threat, bool only) {
		return [&foot, &where, threat, only] { return foot.FootClass::GreatestThreat(threat, &where, only); };
	};

	// Not limited: passed on as it is.
	Check("foot: as it is", W14u::Same(foot, call(0x46, true), 0x46, &where, true));
	Check("foot: not limited", !foot.IsScanLimited);
	// Limited: ground instead of air (guard range 0, not 1); kept when
	// something was found (the prey, with 0x10).
	foot.IsScanLimited = true;
	Check("foot, limited: bit 1 off, bit 0 on", W14u::Same(foot, call(0x16, false), 0x15, &where, false));
	Check("foot, limited: guard range 0", W14u::Watch(call(0x16, false)).Ranges == std::vector<int>{0});
	Check("foot, limited, found: still limited", foot.IsScanLimited);
	// Nothing found: the limit goes. The high bits are kept.
	W14u::Seen const none = W14u::Watch(call(0x302, false));
	Check("foot, limited, none: null", none.Result == nullptr && none.Ranges == std::vector<int>{0});
	Check("foot, limited, none: no longer limited", !foot.IsScanLimited);
	foot.IsScanLimited = true;
	Check("foot, limited, none: high bits kept", W14u::Same(foot, call(0x302, false), 0x301, &where, false));
	Check("foot, then: as it is", W14u::Same(foot, call(0x302, false), 0x302, &where, false));

	foot.Type = nullptr;
	foot.Owner = nullptr;
}

void TestBuilding()
{
	Computer c;
	BulletTypeClass ground;
	ground.AG = true;
	BulletTypeClass air;
	air.AA = true;
	WeaponTypeClass cannon;
	cannon.Projectile = &ground;
	WeaponTypeClass flak;
	flak.Projectile = &air;
	BuildingTypeClass type;
	W14u::Searcher<FakeBuilding> building;
	building.Type = &type;
	Ready(building, c.House, Centre(5, 5));
	CoordStruct where = Centre(5, 5);
	auto call = [&](unsigned threat, bool only) {
		return [&building, &where, threat, only] {
			return building.BuildingClass::GreatestThreat(threat, &where, only);
		};
	};

	Check("building, unarmed: ground added", W14u::Same(building, call(0x40, true), 0x41, &where, true));
	type.Weapon[0].WeaponType = &cannon;
	Check("building, a cannon: AG threats", W14u::Same(building, call(0, false), 0xB9, &where, false));
	type.Weapon[1].WeaponType = &flak;
	Check("building, both: AG and AA threats", W14u::Same(building, call(0x100, false), 0x1BD, &where, false));
	type.Weapon[0].WeaponType = nullptr;
	Check("building, flak only: AA", W14u::Same(building, call(0, false), 0x05, &where, false));
	type.Weapon[1].WeaponType = nullptr;

	Retire(building);
}

void TestInfantry()
{
	Computer c;
	HouseClass & computer = c.House;
	BulletTypeClass ground;
	ground.AG = true;
	WarheadTypeClass blast;
	WeaponTypeClass rifle;
	rifle.Projectile = &ground;
	rifle.Warhead = &blast;
	InfantryTypeClass type;
	W14u::Searcher<FakeInfantry> soldier;
	soldier.Type = &type;
	Ready(soldier, computer, CoordStruct{1000, 1000, 0});
	CoordStruct where = Centre(5, 5);
	auto call = [&](unsigned threat, bool only) {
		return [&soldier, &where, threat, only] {
			return soldier.InfantryClass::GreatestThreat(threat, &where, only);
		};
	};
	auto same = [&](unsigned threat, unsigned expected, bool only = false) {
		return W14u::Same(soldier, call(threat, only), expected, &where, only);
	};
	// No search made, and this answer.
	auto unsearched = [&](unsigned threat, AbstractClass * answer) {
		W14u::Seen const seen = W14u::Watch(call(threat, false));
		return seen.Searches == 0 && seen.Result == answer;
	};
	auto searched = [&](unsigned threat) { return W14u::Watch(call(threat, false)).Searches == 1; };
	auto armed = [&](bool yes) { type.Weapon[0].WeaponType = yes ? &rifle : nullptr; };

	// Armed: the weapons' threats when none of 0x1B978 is asked.
	armed(true);
	Check("soldier: AG threats added", same(0, 0xB8, true));
	Check("soldier: bit 3 asked, none added", same(0x8, 0x8));
	Check("soldier: bit 2 is not one of them", same(0x4, 0xBC));
	// A warhead with the flag at +0x149 drops 2, 4, 5 and 7.
	blast.unknown_bool_149 = true;
	Check("soldier, the warhead's flag: bits dropped", same(0xFF, 0x4B));
	blast.unknown_bool_149 = false;

	// Unarmed: nothing at all, unless an infiltrator (as asked) or a
	// vehicle thief (2, 5 and 7 off, 4 on; no weapons added then). The
	// aircraft flies for the last (bit 2 asks AircraftTrackerClass).
	armed(false);
	Check("soldier, unarmed: null", unsearched(0xFF, nullptr));
	type.Infiltrate = true;
	Check("infiltrator, unarmed: as asked", same(0xA5, 0xA5));
	type.Infiltrate = false;
	type.VehicleThief = true;
	Check("thief, unarmed: bit 4 only", same(0xA4, 0x10));
	W14u::TheField().Fly(true);
	Check("thief, unarmed: the others kept", same(0x1FF, 0x15B));
	W14u::TheField().Fly(false);

	// A vehicle thief goes for a vehicle it is sent to, nearer than 0xF00.
	UnitTypeClass carType;
	FakeUnit car;
	car.Type = &carType;
	car.Location = CoordStruct{1500, 1200, 0};
	soldier.Destination = &car;
	Check("thief: the vehicle sent to", unsearched(0, &car));
	carType.IsTrain = true;
	Check("thief: not a train", searched(0));
	carType.IsTrain = false;
	carType.NonVehicle = true;
	Check("thief: not a non-vehicle (slot 32)", searched(0));
	carType.NonVehicle = false;
	car.Location = CoordStruct{1000 + 3000, 1000, 2390};
	Check("thief: 3835 away", unsearched(0, &car));
	car.Location = CoordStruct{1000 + 3000, 1000, 2400};
	Check("thief: 3841 away, searched", searched(0));
	FakeObject crate;
	crate.Location = CoordStruct{1100, 1000, 0};
	soldier.Destination = &crate;
	Check("thief: no techno, searched", searched(0));
	soldier.Destination = nullptr;
	type.VehicleThief = false;

	// A computer player's engineer goes for its house's ToCapture nearer
	// than 0xF00, counting Z; else it adds 0x200.
	armed(true);
	type.Engineer = true;
	FakeObject works;
	works.Location = CoordStruct{1000 - 3000, 1000, -2390};
	computer.ToCapture = &works;
	Check("engineer: ToCapture near", unsearched(0, &works));
	works.Location = CoordStruct{1000 - 3000, 1000, -2400};
	Check("engineer: ToCapture far, 0x200", same(0, 0x2B8));
	computer.ToCapture = nullptr;
	Check("engineer: none to capture, 0x200", same(0, 0x2B8));
	computer.IsHumanPlayer = true;
	computer.ToCapture = &works;
	works.Location = CoordStruct{1100, 1000, 0};
	Check("engineer, human: plain", same(0, 0xB8));
	computer.IsHumanPlayer = false;
	computer.ToCapture = nullptr;
	type.Engineer = false;

	// A computer player's C4 planter adds 0x20; a Thief 0x240.
	type.C4 = true;
	Check("C4, computer: 0x20", same(0x8, 0x28));
	computer.IsHumanPlayer = true;
	Check("C4, human: nothing", same(0x8, 0x8));
	computer.IsHumanPlayer = false;
	type.C4 = false;
	type.Thief = true;
	Check("Thief: 0x240", same(0x8, 0x248));
	type.Thief = false;

	// Then FootClass's: a limited scan asks for the ground.
	soldier.IsScanLimited = true;
	Check("soldier, limited: FootClass's", same(0x8, 0x9));
	soldier.IsScanLimited = false;

	armed(false);
	soldier.Type = nullptr;
	soldier.Owner = nullptr;
	car.Type = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static W10a::World world;
	W14u::TheField().In();
	TestFoot();
	TestBuilding();
	TestInfantry();
	W14u::TheField().Out();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
