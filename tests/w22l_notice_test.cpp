// AircraftClass's notice slot (wave 22b, lower range): the interface at
// +0x08 of an aircraft (vtable 0x7E2280), modelled as
// ObjectClass::Receive_Notice. A plane not held by a magnetron ignores it;
// one that is held asks for two death-weapon bullets, credits its
// manipulator (RegisterDestruction) or else the house that chrono-warped it
// (RegisterKill), and goes (UnInit). The bullet class is registered with a
// creator that counts the requests and fails them, so no bullet is made
// and none detonates (BulletClass::Detonate is not exercised here).
// Expected values by hand from the disassembly.
// VERIFIES 0x41BC30
#include "w12a_typerules.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "house/houseclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "types/weapontypeclass.h"
#include "types/warheadtypeclass.h"

#include "fakes.h"

#include <cstdio>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::string Log;

struct Plane : FakeAircraft
{
	void RegisterDestruction(TechnoClass * destroyer) override
	{
		Log += destroyer == nullptr ? "destroyed-;" : "destroyed+;";
		Destroyer = destroyer;
	}
	void RegisterKill(HouseClass * destroyer) override
	{
		Log += "kill;";
		Killer = destroyer;
	}
	void UnInit() override { Log += "uninit;"; }
	// No map here: the height above the ground is the test's (the
	// detonation point is not seen without bullets).
	int GetHeight() const override { return 0; }
	TechnoClass * Destroyer = nullptr;
	HouseClass * Killer = nullptr;
};

ClassID const BulletClassId{0x0E272DC9, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
int bulletsAsked = 0;

long RefuseBullet(ClassID const &, void ** out)
{
	++bulletsAsked;
	*out = nullptr;
	return static_cast<long>(0x80004005u); // E_FAIL
}

} // namespace

int main()
{
	RulesToTheEnd();
	RulesClass & rules = *RulesClass::Instance;
	BulletTypeClass * const shell = new BulletTypeClass; // never deleted
	WeaponTypeClass * const weapon = new WeaponTypeClass; // never deleted
	weapon->Projectile = shell;
	rules.DeathWeapon = weapon;
	rules.C4Warhead = new WarheadTypeClass; // never deleted
	Platform_RegisterComClass(BulletClassId, RefuseBullet);

	AircraftTypeClass * const type = new AircraftTypeClass; // never deleted
	type->Strength = 200;
	Plane * const plane = new Plane; // never deleted
	plane->Type = type;
	plane->Health = 80;

	// Not held by a magnetron: nothing.
	plane->IsAttackedByLocomotor = false;
	Check("free: ignored", !plane->Receive_Notice(1, 2) && Log.empty() && bulletsAsked == 0);

	// Held, nobody to credit: two bullets asked for, then UnInit.
	plane->IsAttackedByLocomotor = true;
	Check("held: handled", plane->Receive_Notice(0, 0));
	Check("held: two bullets asked for, nobody credited, gone", bulletsAsked == 2 && Log == "uninit;");

	// The manipulator is credited before the warping house.
	Plane * const magnetron = new Plane; // never deleted
	magnetron->Type = type;
	HouseClass * const warper = new HouseClass; // never deleted
	plane->BeingManipulatedBy = magnetron;
	plane->ChronoWarpedByHouse = warper;
	Log.clear();
	bulletsAsked = 0;
	Check("manipulated: handled", plane->Receive_Notice(5, -1));
	Check("manipulated: the manipulator credited", Log == "destroyed+;uninit;" && plane->Destroyer == magnetron
		&& bulletsAsked == 2);

	// Without a manipulator, the house that warped it.
	plane->BeingManipulatedBy = nullptr;
	Log.clear();
	Check("warped: handled", plane->Receive_Notice(0, 0));
	Check("warped: the house credited", Log == "kill;uninit;" && plane->Killer == warper);

	// The rules' strength choice and multiplier do not change what is seen
	// without bullets.
	rules.CurrentStrengthDamage = false;
	rules.FallingDamageMultiplier = 2.5f;
	plane->ChronoWarpedByHouse = nullptr;
	Log.clear();
	Check("type strength: handled", plane->Receive_Notice(0, 0) && Log == "uninit;");

	Platform_ClearComClasses();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
