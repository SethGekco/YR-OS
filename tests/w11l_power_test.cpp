// A building's power-dependent parts (wave 11b, lower range).
// VERIFIES 0x4545D0 (BuildingClass::PowerUpAnims (?))
// VERIFIES 0x4549B0 (BuildingClass::UpdatePowerState (?))
//
// Expected values by hand from the disassembly. The animations are real
// (the wave 10a world); the owner's PowersUnit registration goes through
// HouseClass::RegainedPoweredCenter / LostPoweredCenter (0x50E010,
// 0x50E0E0; converted by the middle range, verified there): the owner's
// count of powered centers shows the calls.
#include "w11y_common.h"
#include "w12a_typerules.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "object/pointerexpirednotification.h"
#include "trigger/destroyedobjects.h"
#include "unittype/unittypeclass.h"

#include <cstring>
#include <vector>

using namespace W11y;

namespace {

bool Alive(AbstractClass const * object)
{
	DynamicVectorClass<AbstractClass *> const & listeners = PointerExpiredNotification::NotifyInvalidObject.Array;
	for (int i = 0; i < listeners.Count; ++i) {
		if (listeners.Items[i] == object) {
			return true;
		}
	}
	return false;
}

struct Cleanup
{
	int Anims = AnimClass::Array.Count;
	int Destroyed = DestroyedObjects.Count;
	~Cleanup()
	{
		while (AnimClass::Array.Count > Anims) {
			AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
			--AnimClass::Array.Count;
			if (Alive(anim)) {
				delete anim;
			}
		}
		DestroyedObjects.Count = Destroyed;
	}
};

AnimTypeClass * typeItems[3];

AnimTypeClass & Named(int index, char const * id)
{
	static AnimTypeClass types[3];
	AnimTypeClass & type = types[index];
	std::strcpy(type.ID, id);
	type.End = 10;
	type.LoopEnd = 8;
	type.LoopCount = 2;
	type.Rate = 3;
	type.MiddleFrameIndex = 5;
	typeItems[index] = &type;
	return type;
}

struct Types
{
	Types()
		: Alpha(Named(0, "ALPHA")), Beta(Named(1, "BETA")), Gamma(Named(2, "GAMMA")),
		  OldItems(AnimTypeClass::ArrayItems), OldCount(AnimTypeClass::ArrayCount)
	{
		AnimTypeClass::ArrayItems = typeItems;
		AnimTypeClass::ArrayCount = 3;
	}
	~Types()
	{
		AnimTypeClass::ArrayItems = OldItems;
		AnimTypeClass::ArrayCount = OldCount;
	}
	AnimTypeClass & Alpha;
	AnimTypeClass & Beta;
	AnimTypeClass & Gamma;
	AnimTypeClass ** OldItems;
	int OldCount;
};

void Name(BuildingTypeClass & type, BuildingAnimSlot slot, char const * anim, char const * damaged)
{
	BuildingTypeClass::BuildingAnimData & data = type.BuildingAnim[static_cast<int>(slot)];
	std::strcpy(data.Anim, anim);
	std::strcpy(data.Damaged, damaged);
}

BuildingTypeClass & FreshType()
{
	static BuildingTypeClass types[8];
	static int used = 0;
	BuildingTypeClass & type = types[used++];
	type.Strength = 100;
	return type;
}

// A building whose power is what the test says (slot 212).
class Powered : public FakeBuilding
{
public:
	bool IsPowerOnline() const override { return Online; }
	bool Online = true;
};

void Stand(Powered & building, BuildingTypeClass & type, HouseClass & house)
{
	building.Type = &type;
	building.Owner = &house;
	building.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	building.Health = 100;
	building.HasPower = true;
	building.StuffEnabled = true;
}

AnimClass * Slot(BuildingClass & building, BuildingAnimSlot slot)
{
	return building.Anims[static_cast<int>(slot)];
}

void Test_PowerUpAnims(World & world)
{
	Types types;
	Cleanup cleanup;
	HouseClass house;
	BuildingTypeClass & type = FreshType();
	Powered building;
	Stand(building, type, house);
	world.Rules.ConditionYellow = 0.5;
	Name(type, BuildingAnimSlot::Upgrade1, "ALPHA", "BETA");
	Name(type, BuildingAnimSlot::Upgrade2, "ALPHA", "BETA");
	Name(type, BuildingAnimSlot::Upgrade3, "GAMMA", "BETA");
	Name(type, BuildingAnimSlot::Special, "ALPHA", "BETA");
	Name(type, BuildingAnimSlot::Idle, "ALPHA", "BETA");
	Name(type, BuildingAnimSlot::SuperLowPower, "ALPHA", "BETA");
	type.BuildingAnim[0].Powered = true;
	type.BuildingAnim[1].PoweredLight = true;
	type.BuildingAnim[2].PoweredEffect = true;
	type.BuildingAnim[static_cast<int>(BuildingAnimSlot::Special)].PoweredLight = true;
	type.IsAnimDelayedFire = true;

	building.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::Upgrade1, false, false, 0);
	building.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::SuperLowPower, false, false, 0);
	AnimClass * const powered = Slot(building, BuildingAnimSlot::Upgrade1);
	Check("up: the animations exist", powered != nullptr && Slot(building, BuildingAnimSlot::SuperLowPower) != nullptr);
	powered->PowerDown();
	building.AnimStates[2] = true;

	// Not yet on the map: no PoweredLight animation comes back.
	building.ActuallyPlacedOnMap = false;
	building.PowerUpAnims();
	Check("up: SuperLowPower went", Slot(building, BuildingAnimSlot::SuperLowPower) == nullptr);
	Check("up: the Powered one runs again", Slot(building, BuildingAnimSlot::Upgrade1) == powered && !powered->PowerOff);
	Check("up: off the map no PoweredLight one", Slot(building, BuildingAnimSlot::Upgrade2) == nullptr);
	Check("up: the remembered PoweredEffect one is played and forgotten",
		Slot(building, BuildingAnimSlot::Upgrade3) != nullptr && Slot(building, BuildingAnimSlot::Upgrade3)->Type == &types.Gamma
		&& !building.AnimStates[2]);
	Check("up: a plain one is not played", Slot(building, BuildingAnimSlot::Idle) == nullptr);

	// On the map: the PoweredLight one comes back, not the Special one of a
	// delayed-fire type; damaged, the Damaged name.
	building.ActuallyPlacedOnMap = true;
	building.Health = 50;
	building.PowerUpAnims();
	Check("up: on the map the PoweredLight one, damaged", Slot(building, BuildingAnimSlot::Upgrade2) != nullptr
		&& Slot(building, BuildingAnimSlot::Upgrade2)->Type == &types.Beta);
	Check("up: not the delayed-fire Special one", Slot(building, BuildingAnimSlot::Special) == nullptr);
	type.IsAnimDelayedFire = false;
	building.PowerUpAnims();
	Check("up: the Special one without delayed fire", Slot(building, BuildingAnimSlot::Special) != nullptr);
	for (AnimClass *& anim : building.Anims) {
		anim = nullptr;
	}
}

void Test_UpdatePowerState(World & world)
{
	Types types;
	Cleanup cleanup;
	HouseClass house;
	UnitTypeClass powersType;
	BuildingTypeClass & type = FreshType();
	Powered building;
	Stand(building, type, house);
	world.Rules.ConditionYellow = 0.5;
	building.ActuallyPlacedOnMap = true;
	house.PoweredUnitCenters = 0; // +0x2D8

	// Online: the PowersUnit registration and the cloak.
	type.PowersUnit = &powersType;
	type.CloakGenerator = true;
	type.CloakRadiusInCells = 3;
	building.UpdatePowerState();
	Check("on: the owner gains a powered center", house.PoweredUnitCenters == 1 && building.RegisteredAsPoweredUnitSource);
	Check("on: the cloak is to be given (the radius stays)", building.HasCloakingData == 1 && building.NeedsRedraw
		&& building.CloakRadius == 0);
	building.NeedsRedraw = false;
	building.UpdatePowerState();
	Check("on again: registered once, the cloak already pending", house.PoweredUnitCenters == 1 && !building.NeedsRedraw);

	// Online with PoweredSpecial: LowPower goes, the PoweredSpecial
	// animations play.
	Name(type, BuildingAnimSlot::LowPower, "ALPHA", "BETA");
	Name(type, BuildingAnimSlot::Active, "GAMMA", "BETA");
	Name(type, BuildingAnimSlot::Idle, "ALPHA", "BETA");
	type.BuildingAnim[static_cast<int>(BuildingAnimSlot::Active)].PoweredSpecial = true;
	type.PoweredSpecial = true;
	building.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::LowPower, false, false, 0);
	building.UpdatePowerState();
	Check("on, special: LowPower went", Slot(building, BuildingAnimSlot::LowPower) == nullptr);
	Check("on, special: the PoweredSpecial one plays", Slot(building, BuildingAnimSlot::Active) != nullptr
		&& Slot(building, BuildingAnimSlot::Active)->Type == &types.Gamma);
	Check("on, special: a plain one does not", Slot(building, BuildingAnimSlot::Idle) == nullptr);

	// Offline: the registration and the cloak are taken back; with no
	// blackout or drain the PoweredSpecial animations stay.
	building.Online = false;
	building.CloakRadius = 2;
	building.HasCloakingData = 1;
	house.PowerBlackoutTimer.StartTime = -1;
	house.PowerBlackoutTimer.TimeLeft = 0;
	house.IsBeingDrained = false;
	building.UpdatePowerState();
	Check("off: the owner loses the powered center", house.PoweredUnitCenters == 0 && !building.RegisteredAsPoweredUnitSource);
	Check("off: the cloak is to be taken back", building.HasCloakingData == -1 && building.NeedsRedraw);
	Check("off, no blackout: the PoweredSpecial one stays", Slot(building, BuildingAnimSlot::Active) != nullptr
		&& Slot(building, BuildingAnimSlot::LowPower) == nullptr);

	// Offline while drained: LowPower plays, the PoweredSpecial ones go.
	house.IsBeingDrained = true;
	building.UpdatePowerState();
	Check("off, drained: LowPower plays", Slot(building, BuildingAnimSlot::LowPower) != nullptr
		&& Slot(building, BuildingAnimSlot::LowPower)->Type == &types.Alpha);
	Check("off, drained: the PoweredSpecial one went", Slot(building, BuildingAnimSlot::Active) == nullptr);
	Check("off again: lost once", house.PoweredUnitCenters == 0);

	// A blackout counts like a drain.
	house.IsBeingDrained = false;
	building.BuildingClass::PlayAnim("GAMMA", BuildingAnimSlot::Active, false, false, 0);
	house.PowerBlackoutTimer.StartTime = Unsorted::CurrentFrame - 5;
	house.PowerBlackoutTimer.TimeLeft = 20;
	building.UpdatePowerState();
	Check("off, blackout: the PoweredSpecial one went", Slot(building, BuildingAnimSlot::Active) == nullptr);
	house.PowerBlackoutTimer.TimeLeft = 0;
	house.PowerBlackoutTimer.StartTime = -1;
	for (AnimClass *& anim : building.Anims) {
		anim = nullptr;
	}
	type.PowersUnit = nullptr;
	type.CloakGenerator = false;
	type.PoweredSpecial = false;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World world;
	Test_PowerUpAnims(world);
	Test_UpdatePowerState(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
