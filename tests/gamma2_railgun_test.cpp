// Library Gamma 2 (Ares 0.2): "AircraftTypes and Railguns". A shot that
// destroys the aircraft's target at once (a railgun's damage is dealt as
// it fires, which clears the target) leaves Mission_Attack's scatter at
// the target's cell undone instead of reading the cleared target. On the
// wave 13f flight harness, as the Mission_Attack test.

#include "w13f_common.h"
#include "w12a_typerules.h"

#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "housetype/housetypeclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <vector>

using namespace W13f;

namespace {

World * world = nullptr;

struct Victim : FakeUnit
{
	CoordStruct * GetCoords(CoordStruct * result) const override
	{
		*result = Location;
		return result;
	}
};

struct Onlooker : Victim
{
	void Scatter(CoordStruct const &, bool, bool) override
	{
		++Scatters;
	}
	int Scatters = 0;
};

// Each shot destroys the target when Kills is set: the target is cleared,
// as the expiring target's announcement does.
struct Railgunner : Plane
{
	CoordStruct * GetCoords(CoordStruct * result) const override
	{
		*result = Location;
		return result;
	}
	void SetDestination(AbstractClass * destination, bool) override
	{
		Destination = destination;
	}
	int SelectWeapon(AbstractClass *) const override
	{
		return 0;
	}
	int GetFireError(AbstractClass *, int, bool) override
	{
		return 0; // FireOk
	}
	BulletClass * Fire(AbstractClass * target, int) override
	{
		Shots.push_back(target);
		if (Kills) {
			Target = nullptr;
		}
		return nullptr;
	}
	WeaponStruct * GetWeapon(int) override
	{
		return &Weapon;
	}
	bool IsCloseEnoughToAttack(AbstractClass *) const override
	{
		return false;
	}
	WeaponStruct Weapon{};
	bool Kills = false;
	std::vector<AbstractClass *> Shots;
};

void TestRailgun()
{
	HouseTypeClass country;
	HouseClass house;
	house.Type = &country;
	AircraftTypeClass type;
	type.Speed = 20;
	WeaponTypeClass gun;
	BulletTypeClass shell;
	gun.Burst = 1;
	gun.ROF = 40;
	gun.Range = 1280;
	gun.IsRailgun = true;
	gun.Projectile = &shell;
	shell.ROT = 0; // strafing
	Motor loco;
	Railgunner jet;
	jet.Weapon.WeaponType = &gun;
	jet.Type = &type;
	jet.Owner = &house;
	jet.CurrentMission = Mission::Attack;
	jet.Locomotor = &loco;
	jet.Ammo = 5;
	Place(jet, Centre(5, 5, 600));
	Victim target;
	Place(target, Centre(5, 8));
	target.Owner = &house;
	Onlooker bystander;
	Place(bystander, Centre(5, 8));
	bystander.Owner = &house;
	world->At(5, 8).FirstObject = &bystander;
	bystander.NextObject = nullptr;
	HouseClass * const oldPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &house;
	int const oldMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	bool const oldScatter = RulesClass::Instance->PlayerScatter;
	RulesClass::Instance->PlayerScatter = true;

	// A shot that leaves the target: the scatter, as gamemd.
	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	jet.Target = &target;
	jet.MissionStatus = 4;
	jet.AircraftClass::Mission_Attack();
	Check("a target left standing: the scatter", jet.Shots.size() == 1 && bystander.Scatters == 1
		&& jet.MissionStatus == 6);

	// Status 4 (the burst), 5 (one shot) and a strafing pass (6): the
	// target destroyed by the shot, nothing scattered and no fault.
	jet.Kills = true;
	int const steps[3] = {4, 5, 6};
	for (int step : steps) {
		jet.Target = &target;
		jet.MissionStatus = step;
		jet.AircraftClass::Mission_Attack();
	}
	Check("the target destroyed: shots fired, nothing scattered", jet.Shots.size() == 4
		&& bystander.Scatters == 1 && jet.Target == nullptr);

	// Without the series the target is read (a fault): only asked here.
	Library::Clear();
	jet.Target = nullptr;
	Check("gamemd: the target read", !Library::Gamma2::Target_Gone(&jet));
	Library::Select(Library::Id::Gamma2);
	Check("gamma2: gone", Library::Gamma2::Target_Gone(&jet));
	jet.Target = &target;
	Check("gamma2: a target, not gone", !Library::Gamma2::Target_Gone(&jet));
	Library::Clear();

	world->At(5, 8).FirstObject = nullptr;
	jet.Locomotor = nullptr;
	jet.Destination = nullptr;
	jet.Target = nullptr;
	jet.Type = nullptr;
	jet.Owner = nullptr;
	jet.Weapon.WeaponType = nullptr;
	gun.Projectile = nullptr;
	target.Owner = nullptr;
	bystander.Owner = nullptr;
	HouseClass::CurrentPlayer = oldPlayer;
	SessionClass::Instance.GameMode = oldMode;
	RulesClass::Instance->PlayerScatter = oldScatter;
}

} // namespace

int main()
{
	RulesToTheEnd();
	static World w;
	world = &w;
	TestRailgun();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
