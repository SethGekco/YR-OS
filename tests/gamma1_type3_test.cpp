// Library Gamma 1 (Ares 0.1): restored Tiberian Sun logic, part (e)'s
// EMP, SellUnit in a Tank Bunker, PowerToggle on nothing, spotlights.

#include "w10a_world.h"
#include "fakes.h"

#include "buildinglight/buildinglightclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ini/cciniclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

void TestCounter()
{
	using Library::Gamma1::EMP_Counter;
	// The manual's examples, in its order.
	Check("cap 20: 0 + 10", EMP_Counter(0, 10, 20) == 10);
	Check("cap 20: 15 + 10 capped", EMP_Counter(15, 10, 20) == 20);
	Check("cap 20: 60 stays", EMP_Counter(60, 10, 20) == 60);
	Check("cap 0: 25 + 10", EMP_Counter(25, 10, 0) == 35);
	Check("cap -1: 5 to 10", EMP_Counter(5, 10, -1) == 10);
	Check("cap -1: 20 stays", EMP_Counter(20, 10, -1) == 20);
	Check("cap -1: 50 - 10", EMP_Counter(50, -10, -1) == 40);
	Check("cap -1: 7 - 10 to 0", EMP_Counter(7, -10, -1) == 0);
	Check("cap 70: 50 - 10", EMP_Counter(50, -10, 70) == 40);
	Check("cap 20: 50 - 10 to the cap", EMP_Counter(50, -10, 20) == 20);
	Check("cap 20: 7 - 10 to 0", EMP_Counter(7, -10, 20) == 0);
	Check("cap 0: negative clears", EMP_Counter(50, -10, 0) == 0);
	Check("no duration: unchanged", EMP_Counter(12, 0, 20) == 12);
}

void TestImmunity()
{
	Library::Clear();
	Library::Select(Library::Id::Gamma1);

	UnitTypeClass & tank = *new UnitTypeClass("G1ETANK"); // kept: types outlive the arrays
	FakeUnit unit;
	unit.Type = &tank;
	Check("a vehicle is not immune", !Library::Gamma1::Immune_To_EMP(&unit));
	tank.Organic = true;
	Check("an organic vehicle is", Library::Gamma1::Immune_To_EMP(&unit));
	tank.Organic = false;

	InfantryTypeClass & soldier = *new InfantryTypeClass("G1ESOLD");
	FakeInfantry man;
	man.Type = &soldier;
	Check("infantry are immune", Library::Gamma1::Immune_To_EMP(&man));
	soldier.Cyborg = true;
	Check("a cyborg is not", !Library::Gamma1::Immune_To_EMP(&man));

	BuildingTypeClass & hut = *new BuildingTypeClass("G1EHUT");
	FakeBuilding building;
	building.Type = &hut;
	Check("a plain building is immune", Library::Gamma1::Immune_To_EMP(&building));
	hut.Radar = true;
	Check("a radar is not", !Library::Gamma1::Immune_To_EMP(&building));
	hut.Radar = false;
	hut.Powered = true;
	hut.Drain = 10;
	Check("a powered drain is not", !Library::Gamma1::Immune_To_EMP(&building));

	CCINIClass ini;
	ini.WriteString("G1ETANK", "ImmuneToEMP", "yes");
	ini.WriteString("G1ESOLD", "EliteAbilities", "SELF_HEAL, EMPIMMUNE");
	Library::Gamma1::Read_Techno_Type(&tank, &ini);
	Library::Gamma1::Read_Techno_Type(&soldier, &ini);
	Check("ImmuneToEMP=yes", Library::Gamma1::Immune_To_EMP(&unit));
	Check("the rookie cyborg is not", !Library::Gamma1::Immune_To_EMP(&man));
	man.Veterancy.SetElite(true);
	Check("the elite cyborg is (EMPIMMUNE)", Library::Gamma1::Immune_To_EMP(&man));

	CCINIClass later;
	later.WriteString("G1ETANK", "Name", "x");
	Library::Gamma1::Read_Techno_Type(&tank, &later);
	Check("a later read keeps the key", Library::Gamma1::Immune_To_EMP(&unit));
	Library::Clear();
	Retire(building);
}

void TestApply()
{
	Library::Clear();
	WarheadTypeClass & pulse = *new WarheadTypeClass("G1EPULSE");
	pulse.CellSpread = 1.0f;
	pulse.AffectsAllies = true;
	UnitTypeClass & tank = *new UnitTypeClass("G1ETANK2");
	FakeUnit near;
	near.Type = &tank;
	near.Location = CoordStruct{3 * 256 + 128, 3 * 256 + 128, 0};
	FakeUnit far;
	far.Type = &tank;
	far.Location = CoordStruct{8 * 256 + 128, 8 * 256 + 128, 0};
	for (FakeUnit * unit : {&near, &far}) {
		unit->IsAlive = true;
		unit->InLimbo = false;
		unit->Health = 100;
	}
	CoordStruct const hit{3 * 256 + 128, 4 * 256 + 128, 0};

	CCINIClass ini;
	ini.WriteString("G1EPULSE", "EMP.Duration", "100");
	Library::Gamma1::Read_Warhead_Type(&pulse, &ini);
	Library::Gamma1::Apply_EMP(&pulse, hit, nullptr);
	Check("gamemd: no lock", near.EMPLockRemaining == 0);

	Library::Select(Library::Id::Gamma1);
	Library::Gamma1::Read_Warhead_Type(&pulse, &ini);
	Library::Gamma1::Apply_EMP(&pulse, hit, nullptr);
	Check("gamma1: the near vehicle is locked", near.EMPLockRemaining == 100);
	Check("gamma1: the far one is not", far.EMPLockRemaining == 0);
	Library::Gamma1::Apply_EMP(&pulse, hit, nullptr);
	Check("gamma1: cap -1 does not stack", near.EMPLockRemaining == 100);

	CCINIClass undo;
	undo.WriteString("G1EPULSE", "EMP.Duration", "-30");
	Library::Gamma1::Read_Warhead_Type(&pulse, &undo);
	Library::Gamma1::Apply_EMP(&pulse, hit, nullptr);
	Check("gamma1: a negative duration takes off", near.EMPLockRemaining == 70);
	Library::Clear();
	near.EMPLockRemaining = 0;
}

void TestSellAndToggle()
{
	Library::Clear();
	FakeUnit unit;
	FakeInfantry other;
	unit.BunkerLinkedItem = &other;
	Check("gamemd: not out of a bunker", !Library::Gamma1::Leave_Bunker(&unit));
	Check("gamemd: the toggle reads the object", !Library::Gamma1::Toggles_Nothing(nullptr));
	Library::Select(Library::Id::Gamma1);
	Check("gamma1: not a building, nothing", !Library::Gamma1::Leave_Bunker(&unit));
	Check("gamma1: no object, no toggle", Library::Gamma1::Toggles_Nothing(nullptr));
	Check("gamma1: an object, the toggle", !Library::Gamma1::Toggles_Nothing(&unit));
	unit.BunkerLinkedItem = nullptr;
	Library::Clear();
}

void TestSpotlights()
{
	Library::Clear();
	UnitTypeClass & jeep = *new UnitTypeClass("G1ELIGHT");
	jeep.Turret = true;
	CCINIClass ini;
	ini.WriteString("G1ELIGHT", "HasSpotlight", "yes");
	ini.WriteString("G1ELIGHT", "Spotlight.Distance", "512");
	ini.WriteString("G1ELIGHT", "Spotlight.StartHeight", "300");
	ini.WriteString("G1ELIGHT", "Spotlight.AttachedTo", "turret");
	ini.WriteString("G1ELIGHT", "Spotlight.DisableRed", "yes");
	ini.WriteString("G1ELIGHT", "Spotlight.DisableBlue", "yes");
	Library::Select(Library::Id::Gamma1);
	Library::Gamma1::Read_Techno_Type(&jeep, &ini);

	FakeUnit unit;
	unit.Type = &jeep;
	unit.Location = CoordStruct{4 * 256 + 128, 4 * 256 + 128, 0};
	Check("gamma1: red and blue off", Library::Gamma1::Spotlight_Flags(&unit) == (2u | 8u));
	Check("gamma1: the beam from 300", Library::Gamma1::Spotlight_Height(&unit, 0x1AE) == 300);

	DirStruct east;
	east.Raw = 0x4000;
	east.Padding = 0;
	unit.SecondaryFacing.SetCurrent(east);
	BuildingLightClass light;
	light.OwnerObject = &unit;
	Check("gamma1: a unit's light is aimed", Library::Gamma1::Aim_Spotlight(&light));
	int const dx = light.Location.X - unit.Location.X;
	int const dy = light.Location.Y - unit.Location.Y;
	Check("gamma1: 512 ahead along the turret", dx >= 508 && dx <= 512 && dy >= -2 && dy <= 2);

	unit.IsAlive = true;
	unit.InLimbo = false;
	Check("gamma1: drawn on the map", Library::Gamma1::Draws_Spotlight(&unit));
	unit.InLimbo = true;
	Check("gamma1: not in limbo", !Library::Gamma1::Draws_Spotlight(&unit));
	unit.InLimbo = false;

	int const before = BuildingLightClass::Array.Count;
	Library::Gamma1::Light_Up(&unit);
	Check("gamma1: Unlimbo makes a light", BuildingLightClass::Array.Count == before + 1
		&& BuildingLightClass::Array.Items[before]->OwnerObject == &unit);
	Library::Gamma1::Light_Up(&unit);
	Check("gamma1: only one", BuildingLightClass::Array.Count == before + 1);
	BuildingLightClass * const made = BuildingLightClass::Array.Items[before];
	Library::Gamma1::Light_Out(&unit);
	Check("gamma1: Limbo ends it", !made->IsAlive);

	BuildingTypeClass & tower = *new BuildingTypeClass("G1ETOWER");
	FakeBuilding building;
	building.Type = &tower;
	Check("gamma1: a building's beam keeps 430", Library::Gamma1::Spotlight_Height(&building, 0x1AE) == 0x1AE);
	Check("gamma1: a building's light is not aimed here", !Library::Gamma1::Aim_Spotlight(nullptr));

	Library::Clear();
	Check("gamemd: no flags", Library::Gamma1::Spotlight_Flags(&unit) == 0);
	Check("gamemd: the unit's light is not drawn", !Library::Gamma1::Draws_Spotlight(&unit));
	light.OwnerObject = nullptr;
	Retire(building);
}

} // namespace

int main()
{
	static World world;
	TestCounter();
	TestImmunity();
	TestApply();
	TestSellAndToggle();
	TestSpotlights();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
