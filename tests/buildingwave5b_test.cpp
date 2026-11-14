// VERIFIES 0x449A40 (BuildingClass::Mission_AreaGuard), VERIFIES 0x4525F0
// (IsTraversable), VERIFIES 0x452540 (MakeTraversable), VERIFIES 0x43E900 (GetZAdjustment),
// VERIFIES 0x4527D0 (HasTurret), VERIFIES 0x456F80 (GetFlashingIntensity), VERIFIES 0x452250
// (AlwaysZero), VERIFIES 0x459870 (GetAntiAirValue), VERIFIES 0x459880 (GetAntiArmorValue),
// VERIFIES 0x459890 (GetAntiInfantryValue). Expected values worked out by hand:
// with half a pixel per lepton of height, 300 leptons rise 150 pixels and
// 800 leptons 401 (one more from 728 up).
#include "fakes.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "mission/missioncontrolclass.h"
#include "tactical/tacticalclass.h"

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

// A building that counts its guard missions and forced missions.
class Gatehouse : public FakeBuilding
{
public:
	int Mission_Guard() override
	{
		++Guards;
		return 123;
	}
	void ForceMission(Mission mission) override
	{
		++Forced;
		MissionClass::ForceMission(mission);
	}
	int Guards = 0;
	int Forced = 0;
};

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	// Mission_AreaGuard: the guard mission's body and answer.
	{
		Gatehouse building;
		Check("Mission_AreaGuard answers what Mission_Guard does", building.BuildingClass::Mission_AreaGuard() == 123);
		Check("Mission_AreaGuard runs Mission_Guard once", building.Guards == 1);
	}

	// IsTraversable / MakeTraversable
	{
		BuildingTypeClass wall;
		BuildingTypeClass gate;
		gate.Gate = true;
		Gatehouse building;

		building.Type = &wall;
		building.CurrentMission = Mission::Guard;
		Check("a building that is no gate is traversable", building.IsTraversable());
		Check("and need not be opened", building.MakeTraversable() && building.Forced == 0 && building.CurrentMission == Mission::Guard);

		building.Type = &gate;
		Check("a closed gate is not traversable", !building.IsTraversable());
		building.CurrentMission = Mission::Open;
		building.UnloadTimer.State1 = false;
		building.UnloadTimer.State2 = true;
		Check("an open gate (states 0, 1) is traversable", building.IsTraversable());
		Check("MakeTraversable leaves an open gate alone", building.MakeTraversable() && building.Forced == 0);
		building.UnloadTimer.State1 = true;
		building.UnloadTimer.State2 = true;
		Check("a gate still opening (states 1, 1) is not traversable", !building.IsTraversable());
		Check("MakeTraversable waits for it", !building.MakeTraversable() && building.Forced == 0 && building.CurrentMission == Mission::Open);
		building.UnloadTimer.State1 = false;
		building.UnloadTimer.State2 = false;
		Check("states 0, 0 are not traversable", !building.IsTraversable());

		// A gate doing something else is told to open: the mission is
		// cleared, Open queued and started at once.
		building.CurrentMission = Mission::Guard;
		building.UnloadTimer.State1 = false;
		building.UnloadTimer.State2 = true;
		Check("a guarding gate is not traversable whatever the states", !building.IsTraversable());
		Check("MakeTraversable answers false while it starts opening", !building.MakeTraversable());
		Check("the gate now opens", building.Forced == 1 && building.CurrentMission == Mission::Open && building.QueuedMission == Mission::None);

		// An opening gate that closes again (states 1, 0), or one at rest
		// (0, 0), is restarted.
		building.UnloadTimer.State1 = true;
		building.UnloadTimer.State2 = false;
		Check("a closing gate is restarted", !building.MakeTraversable() && building.Forced == 2 && building.CurrentMission == Mission::Open);
		building.UnloadTimer.State1 = false;
		building.UnloadTimer.State2 = false;
		Check("a gate at rest is restarted", !building.MakeTraversable() && building.Forced == 3 && building.CurrentMission == Mission::Open);
	}

	// GetZAdjustment
	{
		double const savedFactor = TacticalClass::HeightToPixelFactor;
		TacticalClass::HeightToPixelFactor = 0.5;
		BuildingTypeClass type;
		type.BuildingAnim[static_cast<int>(BuildingAnimSlot::Turret)].ZAdjust = 40;
		FakeBuilding building;
		building.Type = &type;
		building.Location = CoordStruct{0, 0, 300};
		Check("the rise of the building's height, negated", building.GetZAdjustment() == -150);
		building.Location.Z = 800;
		Check("one more from 728 leptons up", building.GetZAdjustment() == -401);
		building.Location.Z = 0;
		Check("nothing on the ground", building.GetZAdjustment() == 0);
		type.TurretAnimIsVoxel = true;
		Check("a voxel turret adds its animation's adjustment", building.GetZAdjustment() == 40);
		building.Location.Z = 300;
		Check("on top of the rise", building.GetZAdjustment() == -110);
		TacticalClass::HeightToPixelFactor = savedFactor;
	}

	// HasTurret
	{
		BuildingTypeClass type;
		BuildingTypeClass plainUpgrade;
		BuildingTypeClass turretUpgrade;
		turretUpgrade.Turret = true;
		FakeBuilding building;
		building.Type = &type;
		Check("no turret", !building.HasTurret());
		type.Turret = true;
		Check("the type's turret", building.HasTurret());
		type.Turret = false;
		building.Upgrades[0] = &plainUpgrade;
		building.Upgrades[1] = &turretUpgrade;
		building.UpgradeLevel = 1;
		Check("an upgrade past the level is not looked at", !building.HasTurret());
		building.UpgradeLevel = 2;
		Check("an upgrade with a turret", building.HasTurret());
		building.Upgrades[0] = nullptr;
		Check("an empty upgrade slot is passed over", building.HasTurret());
		building.Upgrades[1] = nullptr;
		building.Upgrades[2] = &turretUpgrade;
		Check("the third slot needs level 3", !building.HasTurret());
		building.UpgradeLevel = 3;
		Check("the third slot at level 3", building.HasTurret());
		building.Upgrades[2] = &plainUpgrade;
		building.UpgradeLevel = 100;
		Check("deliberate change: a level over 3 ends with the three slots", !building.HasTurret());
		building.UpgradeLevel = 0xFF;
		building.Upgrades[0] = &turretUpgrade;
		Check("the level is a signed byte: 0xFF looks at nothing", !building.HasTurret());
	}

	// GetFlashingIntensity
	{
		FakeBuilding building;
		building.Flashing.DurationRemaining = 0;
		Check("not flashing: unchanged", building.GetFlashingIntensity(1000) == 1000);
		building.Flashing.DurationRemaining = 5; // bit 1 clear
		Check("the dark half of a flash: unchanged", building.GetFlashingIntensity(1000) == 1000);
		building.Flashing.DurationRemaining = 6; // bit 1 set
		Check("the bright half: 500 more", building.GetFlashingIntensity(1000) == 1500);
		Check("at 1500 still 500 more", building.GetFlashingIntensity(1500) == 2000);
		Check("above 1500: 500 less", building.GetFlashingIntensity(1501) == 1001);
		Check("a negative intensity", building.GetFlashingIntensity(-200) == 300);
		building.Flashing.DurationRemaining = 3;
		Check("bit 1 with bit 0", building.GetFlashingIntensity(0) == 500);
	}

	// The small answers.
	{
		BuildingTypeClass type;
		type.AntiAirValue = 11;
		type.AntiArmorValue = 22;
		type.AntiInfantryValue = 33;
		FakeBuilding building;
		building.Type = &type;
		Check("GetAntiAirValue", building.GetAntiAirValue() == 11);
		Check("GetAntiArmorValue", building.GetAntiArmorValue() == 22);
		Check("GetAntiInfantryValue", building.GetAntiInfantryValue() == 33);
		Check("AlwaysZero", building.AlwaysZero() == 0);
	}

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
