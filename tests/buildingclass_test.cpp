// VERIFIES 0x451E40 (BuildingClass::DestroyNthAnim), VERIFIES 0x4521C0
// (DisableTemporal) and VERIFIES 0x452210 (EnableTemporal). Expected states
// worked out by hand from the pseudocode's stores.
#include "building/buildingclass.h"
#include "fakes.h"

#include "anim/animclass.h"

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

int destroyed = 0;

// AnimClass keeps ObjectClass's pure virtuals; the test needs instances.
class Anim : public FakeAnim
{
public:
	~Anim() override { ++destroyed; }
	HouseClass * GetOwningHouse() const override { return nullptr; }
	ObjectTypeClass * GetType() const override { return nullptr; }
};

// BuildingClass keeps TechnoClass's pure virtuals.
class Building : public FakeBuilding
{
public:
	TechnoTypeClass * GetTechnoType() const override { return nullptr; }
	WeaponStruct * GetWeapon(int) override { return nullptr; }
};

} // namespace

int main()
{
	// DestroyNthAnim
	{
		Building building;
		building.Anims[3] = new Anim;
		building.Anims[9] = new Anim;
		building.Anims[20] = new Anim;
		destroyed = 0;
		building.DestroyNthAnim(BuildingAnimSlot::Turret);
		Check("one slot destroyed and cleared", destroyed == 1 && building.Anims[9] == nullptr
			&& building.Anims[3] != nullptr && building.Anims[20] != nullptr);
		building.DestroyNthAnim(BuildingAnimSlot::Turret);
		Check("an empty slot is left alone", destroyed == 1);
		building.DestroyNthAnim(BuildingAnimSlot::All);
		Check("All destroys every slot", destroyed == 3 && building.Anims[3] == nullptr && building.Anims[20] == nullptr);
	}

	// DisableTemporal / EnableTemporal
	{
		Building building;
		Anim active;
		Anim idle;
		active.Animation.Value = 7;
		idle.Animation.Value = 12;
		active.PausedAnimFrame = 99;
		building.Anims[3] = &active;
		building.Anims[18] = &idle;
		building.HasPower = true;
		building.DisableTemporal();
		Check("disable: power off", !building.HasPower);
		Check("disable: anims paused at their frame", active.Paused && !active.Unpaused && active.PausedAnimFrame == 7
			&& active.UnderTemporal && idle.Paused && idle.PausedAnimFrame == 12 && idle.UnderTemporal);
		active.Animation.Value = 8;
		building.EnableTemporal();
		Check("enable: power on", building.HasPower);
		Check("enable: anims resume, frame kept", !active.Paused && active.Unpaused && !active.UnderTemporal
			&& active.PausedAnimFrame == 7 && !idle.Paused && idle.Unpaused && !idle.UnderTemporal);
		building.Anims[3] = nullptr;
		building.Anims[18] = nullptr;
		building.DisableTemporal();
		Check("no anims: only the power flag", !building.HasPower && !active.Paused);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
