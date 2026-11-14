// VERIFIES 0x4D9920
// VERIFIES 0x51E140
// VERIFIES 0x445F00
// The greatest-threat searches of FootClass, InfantryClass and
// BuildingClass (slot 241, wave 13b lower range), run by their qualified
// names. TechnoClass's search (0x6F8DF0) is a pending call the test
// answers and records. Expected threat bits by hand from the disassembly;
// the distances are worked out by hand (3000 and 2390 apart in X and Z:
// 3835.6, under 0xF00; 3000 and 2400: 3841.9, not).
#include "fakes.h"

#include "bullettype/bullettypeclass.h"
#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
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

// What TechnoClass's search was asked, and its answer.
struct Search
{
	int Asked = 0;
	TechnoClass * Self = nullptr;
	unsigned Threat = 0;
	CoordStruct * Coords = nullptr;
	bool Only = false;
	AbstractClass * Answer = nullptr;
	void Clear()
	{
		Asked = 0;
		Self = nullptr;
		Threat = 0xDEAD;
		Coords = nullptr;
		Only = false;
	}
};

void TestFoot(Search & s)
{
	FakeUnit foot;
	FakeObject found;
	CoordStruct where{1, 2, 3};

	// Not limited: passed on as it is.
	s.Clear();
	s.Answer = &found;
	Check("foot: the answer", foot.FootClass::GreatestThreat(0x46, &where, true) == &found);
	Check("foot: asked as it is", s.Asked == 1 && s.Self == &foot && s.Threat == 0x46 && s.Coords == &where && s.Only);
	Check("foot: not limited", !foot.IsScanLimited);
	// Limited: ground instead of air; kept when something was found.
	s.Clear();
	foot.IsScanLimited = true;
	foot.FootClass::GreatestThreat(0x06, &where, false);
	Check("foot, limited: bit 1 off, bit 0 on", s.Threat == 0x05 && !s.Only);
	Check("foot, limited, found: still limited", foot.IsScanLimited);
	// Nothing found: the limit goes. The high bits are kept.
	s.Clear();
	s.Answer = nullptr;
	Check("foot, limited, none: null", foot.FootClass::GreatestThreat(0x302, &where, false) == nullptr);
	Check("foot, limited, none: high bits kept", s.Threat == 0x301);
	Check("foot, limited, none: no longer limited", !foot.IsScanLimited);
	foot.FootClass::GreatestThreat(0x302, &where, false);
	Check("foot, then: as it is", s.Threat == 0x302);
}

void TestBuilding(Search & s)
{
	BulletTypeClass ground;
	ground.AG = true;
	BulletTypeClass air;
	air.AA = true;
	WeaponTypeClass cannon;
	cannon.Projectile = &ground;
	WeaponTypeClass flak;
	flak.Projectile = &air;
	BuildingTypeClass type;
	FakeBuilding building;
	building.Type = &type;
	CoordStruct where{4, 5, 6};
	FakeObject found;

	s.Clear();
	s.Answer = &found;
	Check("building, unarmed: the answer", building.BuildingClass::GreatestThreat(0x40, &where, true) == &found);
	Check("building, unarmed: ground added", s.Asked == 1 && s.Self == &building && s.Threat == 0x41
		&& s.Coords == &where && s.Only);
	type.Weapon[0].WeaponType = &cannon;
	s.Clear();
	building.BuildingClass::GreatestThreat(0, &where, false);
	Check("building, a cannon: AG threats", s.Threat == 0xB9);
	type.Weapon[1].WeaponType = &flak;
	s.Clear();
	building.BuildingClass::GreatestThreat(0x100, &where, false);
	Check("building, both: AG and AA threats", s.Threat == 0x1BD);
	type.Weapon[0].WeaponType = nullptr;
	s.Clear();
	building.BuildingClass::GreatestThreat(0, &where, false);
	Check("building, flak only: AA", s.Threat == 0x05);
	type.Weapon[1].WeaponType = nullptr;

	Retire(building);
}

void TestInfantry(Search & s)
{
	HouseTypeClass country;
	HouseClass computer;
	computer.Type = &country;
	computer.ArrayIndex = 0;
	BulletTypeClass ground;
	ground.AG = true;
	WarheadTypeClass blast;
	WeaponTypeClass rifle;
	rifle.Projectile = &ground;
	rifle.Warhead = &blast;
	InfantryTypeClass type;
	FakeInfantry soldier;
	soldier.Type = &type;
	soldier.Owner = &computer;
	soldier.Location = CoordStruct{1000, 1000, 0};
	CoordStruct where{7, 8, 9};
	FakeObject found;
	s.Answer = &found;
	auto armed = [&](bool yes) { type.Weapon[0].WeaponType = yes ? &rifle : nullptr; };

	// Armed: the weapons' threats when none of 0x1B978 is asked.
	armed(true);
	s.Clear();
	Check("soldier: the answer", soldier.InfantryClass::GreatestThreat(0, &where, true) == &found);
	Check("soldier: AG threats added", s.Asked == 1 && s.Self == &soldier && s.Threat == 0xB8 && s.Coords == &where
		&& s.Only);
	s.Clear();
	soldier.InfantryClass::GreatestThreat(0x8, &where, false);
	Check("soldier: bit 3 asked, none added", s.Threat == 0x8);
	s.Clear();
	soldier.InfantryClass::GreatestThreat(0x4, &where, false);
	Check("soldier: bit 2 is not one of them", s.Threat == 0xBC);
	// A warhead with the flag at +0x149 drops 2, 4, 5 and 7.
	blast.unknown_bool_149 = true;
	s.Clear();
	soldier.InfantryClass::GreatestThreat(0xFF, &where, false);
	Check("soldier, the warhead's flag: bits dropped", s.Threat == 0x4B);
	blast.unknown_bool_149 = false;

	// Unarmed: nothing at all, unless an infiltrator (as asked) or a
	// vehicle thief (2, 5 and 7 off, 4 on; no weapons added then).
	armed(false);
	s.Clear();
	Check("soldier, unarmed: null", soldier.InfantryClass::GreatestThreat(0xFF, &where, false) == nullptr && s.Asked == 0);
	type.Infiltrate = true;
	s.Clear();
	soldier.InfantryClass::GreatestThreat(0xA5, &where, false);
	Check("infiltrator, unarmed: as asked", s.Asked == 1 && s.Threat == 0xA5);
	type.Infiltrate = false;
	type.VehicleThief = true;
	s.Clear();
	soldier.InfantryClass::GreatestThreat(0xA4, &where, false);
	Check("thief, unarmed: bit 4 only", s.Threat == 0x10);
	s.Clear();
	soldier.InfantryClass::GreatestThreat(0x1FF, &where, false);
	Check("thief, unarmed: the others kept", s.Threat == 0x15B);

	// A vehicle thief goes for a vehicle it is sent to, nearer than 0xF00.
	UnitTypeClass carType;
	FakeUnit car;
	car.Type = &carType;
	car.Location = CoordStruct{1500, 1200, 0};
	soldier.Destination = &car;
	s.Clear();
	Check("thief: the vehicle sent to", soldier.InfantryClass::GreatestThreat(0, &where, false) == &car && s.Asked == 0);
	carType.IsTrain = true;
	s.Clear();
	soldier.InfantryClass::GreatestThreat(0, &where, false);
	Check("thief: not a train", s.Asked == 1);
	carType.IsTrain = false;
	carType.NonVehicle = true;
	s.Clear();
	soldier.InfantryClass::GreatestThreat(0, &where, false);
	Check("thief: not a non-vehicle (slot 32)", s.Asked == 1);
	carType.NonVehicle = false;
	car.Location = CoordStruct{1000 + 3000, 1000, 2390};
	s.Clear();
	Check("thief: 3835 away", soldier.InfantryClass::GreatestThreat(0, &where, false) == &car);
	car.Location = CoordStruct{1000 + 3000, 1000, 2400};
	s.Clear();
	soldier.InfantryClass::GreatestThreat(0, &where, false);
	Check("thief: 3841 away, searched", s.Asked == 1);
	FakeObject crate;
	crate.Location = CoordStruct{1100, 1000, 0};
	soldier.Destination = &crate;
	s.Clear();
	soldier.InfantryClass::GreatestThreat(0, &where, false);
	Check("thief: no techno, searched", s.Asked == 1);
	soldier.Destination = nullptr;
	type.VehicleThief = false;

	// A computer player's engineer goes for its house's ToCapture nearer
	// than 0xF00, counting Z; else it adds 0x200.
	armed(true);
	type.Engineer = true;
	FakeObject works;
	works.Location = CoordStruct{1000 - 3000, 1000, -2390};
	computer.ToCapture = &works;
	s.Clear();
	Check("engineer: ToCapture near", soldier.InfantryClass::GreatestThreat(0, &where, false) == &works && s.Asked == 0);
	works.Location = CoordStruct{1000 - 3000, 1000, -2400};
	s.Clear();
	soldier.InfantryClass::GreatestThreat(0, &where, false);
	Check("engineer: ToCapture far, 0x200", s.Asked == 1 && s.Threat == 0x2B8);
	computer.ToCapture = nullptr;
	s.Clear();
	soldier.InfantryClass::GreatestThreat(0, &where, false);
	Check("engineer: none to capture, 0x200", s.Threat == 0x2B8);
	computer.IsHumanPlayer = true;
	computer.ToCapture = &works;
	works.Location = CoordStruct{1100, 1000, 0};
	s.Clear();
	soldier.InfantryClass::GreatestThreat(0, &where, false);
	Check("engineer, human: plain", s.Asked == 1 && s.Threat == 0xB8);
	computer.IsHumanPlayer = false;
	computer.ToCapture = nullptr;
	type.Engineer = false;

	// A computer player's C4 planter adds 0x20; a Thief 0x240.
	type.C4 = true;
	s.Clear();
	soldier.InfantryClass::GreatestThreat(0x8, &where, false);
	Check("C4, computer: 0x20", s.Threat == 0x28);
	computer.IsHumanPlayer = true;
	s.Clear();
	soldier.InfantryClass::GreatestThreat(0x8, &where, false);
	Check("C4, human: nothing", s.Threat == 0x8);
	computer.IsHumanPlayer = false;
	type.C4 = false;
	type.Thief = true;
	s.Clear();
	soldier.InfantryClass::GreatestThreat(0x8, &where, false);
	Check("Thief: 0x240", s.Threat == 0x248);
	type.Thief = false;

	// Then FootClass's: a limited scan asks for the ground.
	soldier.IsScanLimited = true;
	s.Clear();
	soldier.InfantryClass::GreatestThreat(0x8, &where, false);
	Check("soldier, limited: FootClass's", s.Threat == 0x9);
	soldier.IsScanLimited = false;

	armed(false);
	soldier.Type = nullptr;
	soldier.Owner = nullptr;
	car.Type = nullptr;
}

} // namespace

int main()
{
	static RulesClass rules;
	RulesClass::Instance = &rules;
	Search s;
	Pending::Handler search(0x6F8DF0, [&](TechnoClass * self, unsigned threat, CoordStruct * coords, bool only) {
		++s.Asked;
		s.Self = self;
		s.Threat = threat;
		s.Coords = coords;
		s.Only = only;
		return s.Answer;
	});
	TestFoot(s);
	TestBuilding(s);
	TestInfantry(s);
	RulesClass::Instance = nullptr;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
