// BuildingClass small functions, second batch (wave 11a, BuildingClass
// work).
// VERIFIES 0x452670 (BuildingClass::CanTakeUpgrade (?))
// VERIFIES 0x451F60 (BuildingClass::SetAnimsLight (?))
// VERIFIES 0x4566B0 (BuildingClass::GetRadialIndicatorRange)
// VERIFIES 0x456FB0 (BuildingClass::GetLightIntensity (?))
// VERIFIES 0x452820 (BuildingClass::ListOverpowerer (?))
// VERIFIES 0x44E3A0 (BuildingClass::HasOthersOnFoundation (?))
// VERIFIES 0x458A00 (BuildingClass::BlocksCell (?))
// VERIFIES 0x4526F0 (BuildingClass::GetWeapon, slot 254)
//
// Expected values by hand from the pseudocode and the disassembly.
#include "w11y_common.h"
#include "w12a_typerules.h"

#include "airstrike/airstrikeclass.h"
#include "anim/animclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "types/weapontypeclass.h"

using namespace W11y;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

BuildingTypeClass & FreshType()
{
	static BuildingTypeClass types[10];
	static int used = 0;
	return types[used++];
}

// Whether InfantryTypeClass declares its occupy weapons yet.
template<class T>
constexpr bool HasOccupyWeapon = requires(T type) { type.OccupyWeapon; };

HouseClass * const Ours = reinterpret_cast<HouseClass *>(0x1000);   // only compared
HouseClass * const Theirs = reinterpret_cast<HouseClass *>(0x2000);

void Test_CanTakeUpgrade()
{
	BuildingTypeClass & type = FreshType();
	std::strcpy(type.ID, "GAPOWR");
	type.Upgrades = 2;
	BuildingTypeClass & upgrade = FreshType();
	std::strcpy(upgrade.PowersUpBuilding, "gapowr");
	FakeBuilding building;
	building.Type = &type;
	building.Owner = Ours;
	upgrade.PowersUpToLevel = 1;
	Check("can upgrade: an untouched building of the owner", building.CanTakeUpgrade(&upgrade, Ours));
	Check("can upgrade: not another house's", !building.CanTakeUpgrade(&upgrade, Theirs));
	std::strcpy(upgrade.PowersUpBuilding, "OTHER");
	Check("can upgrade: not a building of another name", !building.CanTakeUpgrade(&upgrade, Ours));
	std::strcpy(upgrade.PowersUpBuilding, "gapowr");
	upgrade.PowersUpToLevel = 0;
	Check("can upgrade: level 0 fits nowhere", !building.CanTakeUpgrade(&upgrade, Ours));
	upgrade.PowersUpToLevel = 4;
	Check("can upgrade: level 4 fits nowhere", !building.CanTakeUpgrade(&upgrade, Ours));
	upgrade.PowersUpToLevel = 3;
	Check("can upgrade: level 3 into an untouched building", building.CanTakeUpgrade(&upgrade, Ours));
	building.UpgradeLevel = 1;
	Check("can upgrade: a numbered level needs an untouched building", !building.CanTakeUpgrade(&upgrade, Ours));
	upgrade.PowersUpToLevel = -1;
	Check("can upgrade: -1 takes the next free level", building.CanTakeUpgrade(&upgrade, Ours));
	building.UpgradeLevel = 2;
	Check("can upgrade: no level left", !building.CanTakeUpgrade(&upgrade, Ours));
	type.Upgrades = 0;
	building.UpgradeLevel = 0;
	Check("can upgrade: -1 into an untouched building of a type without levels (quirk)",
		building.CanTakeUpgrade(&upgrade, Ours));
}

void Test_Light()
{
	BuildingTypeClass & type = FreshType();
	FakeBuilding building;
	building.Type = &type;
	// SetAnimsLight: the translucency goes to every animation.
	FakeAnim one;
	FakeAnim two;
	building.Anims[2] = &one;
	building.Anims[17] = &two;
	building.Translucency = 4;
	int marker = 0;
	LightConvertClass * const palette = reinterpret_cast<LightConvertClass *>(&marker);
	building.SetAnimsLight(palette, 900);
	Check("anims light: the translucency", one.TranslucencyLevel == 4 && two.TranslucencyLevel == 4);
	// (An animation without a type takes neither palette nor light.)
	Check("anims light: no type, no palette", one.LightConvert == nullptr && one.TintColor != 900);
	building.Anims[2] = nullptr;
	building.Anims[17] = nullptr;

	// GetLightIntensity: the flashing light, tinted under the curtain or
	// as the air strike's target.
	CheckIs("light: as given", building.GetLightIntensity(700), 700);
	building.Flashing.DurationRemaining = 2;
	CheckIs("light: flashing adds 500", building.GetLightIntensity(700), 1200);
	CheckIs("light: flashing takes 500 off above 1500", building.GetLightIntensity(1600), 1100);
	building.Flashing.DurationRemaining = 0;
	building.IronCurtainTimer.StartTime = Unsorted::CurrentFrame;
	building.IronCurtainTimer.TimeLeft = 50;
	CheckIs("light: tinted under the curtain", building.GetLightIntensity(700), building.GetEffectTintIntensity(700));
	building.IronCurtainTimer.TimeLeft = 0;
	Check("light: the curtain is gone", !building.IsIronCurtained());
	// The air strike on record: tinted only when the building is its
	// target. (An AirstrikeClass's Target is at +0x50; raw storage stands
	// in for one.)
	alignas(AirstrikeClass) static unsigned char raw[sizeof(AirstrikeClass)] = {};
	AirstrikeClass * const strike = reinterpret_cast<AirstrikeClass *>(raw);
	building.Airstrike = strike;
	strike->Target = nullptr;
	CheckIs("light: an air strike aimed elsewhere", building.GetLightIntensity(700), 700);
	strike->Target = &building;
	CheckIs("light: the air strike's target is tinted", building.GetLightIntensity(700), building.GetEffectTintIntensity(700));
	strike->Target = nullptr;
	building.Airstrike = nullptr;
}

void Test_RadialRange()
{
	BuildingTypeClass & type = FreshType();
	FakeBuilding building;
	building.Type = &type;
	static WeaponTypeClass gun;
	type.Weapon[0].WeaponType = nullptr;
	CheckIs("radial: nothing", building.GetRadialIndicatorRange(), 0);
	type.Weapon[0].WeaponType = &gun;
	gun.Range = 5 * 256 + 100;
	CheckIs("radial: the turret weapon's range in cells", building.GetRadialIndicatorRange(), 5);
	gun.Range = -512;
	CheckIs("radial: a range that is not positive", building.GetRadialIndicatorRange(), 0);
	gun.Range = 5 * 256;
	type.CloakGenerator = true;
	type.CloakRadiusInCells = 9;
	CheckIs("radial: a cloak generator's radius", building.GetRadialIndicatorRange(), 9);
	type.CloakGenerator = false;
	type.SensorArray = true;
	type.CloakRadiusInCells = 0xFE; // read as a signed byte
	CheckIs("radial: a sensor array's radius, a signed byte", building.GetRadialIndicatorRange(), -2);
	type.GapGenerator = true;
	type.GapRadiusInCells = 6;
	type.SuperGapRadiusInCells = 11;
	CheckIs("radial: a gap generator's radius", building.GetRadialIndicatorRange(), 6);
	building.GapSuperCharged = true;
	CheckIs("radial: supercharged", building.GetRadialIndicatorRange(), 11);
	type.PsychicDetectionRadius = 14;
	CheckIs("radial: the psychic detection radius comes first", building.GetRadialIndicatorRange(), 14);
	type.PsychicDetectionRadius = -3;
	CheckIs("radial: a radius under 1 does not count", building.GetRadialIndicatorRange(), 11);
	type.Weapon[0].WeaponType = nullptr;
}

void Test_Overpowerers()
{
	FakeBuilding building;
	InfantryClass * const a = reinterpret_cast<InfantryClass *>(0x100); // only listed
	InfantryClass * const b = reinterpret_cast<InfantryClass *>(0x200);
	InfantryClass * const c = reinterpret_cast<InfantryClass *>(0x300);
	building.ListOverpowerer(a);
	building.ListOverpowerer(b);
	building.ListOverpowerer(c);
	Check("overpower: listed in order", building.Overpowerers.Count == 3 && building.Overpowerers.Items[0] == a
		&& building.Overpowerers.Items[2] == c);
	building.ListOverpowerer(a);
	Check("overpower: one listed again moves to the end, once", building.Overpowerers.Count == 3
		&& building.Overpowerers.Items[0] == b && building.Overpowerers.Items[1] == c
		&& building.Overpowerers.Items[2] == a);
}

void Test_Foundation()
{
	world.Reset();
	bool const oldActive = Game::IsActive;
	Game::IsActive = true;
	BuildingTypeClass & type = FreshType();
	type.Shape = Foundation::_2x2;
	CellStruct cells[5] = {CellStruct{0, 0}, CellStruct{1, 0}, CellStruct{0, 1}, CellStruct{1, 1}, CellStruct{0x7FFF, 0x7FFF}};
	type.FoundationData = cells;
	FakeBuilding building;
	building.Type = &type;
	building.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	// Alone on its cells.
	world.At(5, 5).FirstObject = &building;
	Check("others: only the building itself", !building.HasOthersOnFoundation());
	FakeObject crate;
	world.At(6, 6).FirstObject = &crate;
	Check("others: something on a far cell of the footprint", building.HasOthersOnFoundation());
	world.At(6, 6).FirstObject = nullptr;
	world.At(7, 5).FirstObject = &crate;
	Check("others: something beside the footprint does not count", !building.HasOthersOnFoundation());
	world.At(7, 5).FirstObject = nullptr;
	building.NextObject = &crate;
	Check("others: something behind the building in its cell's list", building.HasOthersOnFoundation());
	building.NextObject = nullptr;

	// BlocksCell: only a cell the building stands on; the first
	// NumberImpassableRows columns block.
	world.At(6, 5).FirstObject = &building;
	type.NumberImpassableRows = 1;
	Check("blocks: a cell of another building", !building.BlocksCell(&world.At(8, 8)));
	Check("blocks: the first column", building.BlocksCell(&world.At(5, 5)));
	Check("blocks: not the second column", !building.BlocksCell(&world.At(6, 5)));
	type.NumberImpassableRows = 2;
	Check("blocks: two columns", building.BlocksCell(&world.At(6, 5)));
	type.NumberImpassableRows = -1;
	Check("blocks: -1 blocks everywhere", building.BlocksCell(&world.At(6, 5)));
	type.NumberImpassableRows = 0;
	Check("blocks: no impassable column", !building.BlocksCell(&world.At(5, 5)));
	type.Bunker = true;
	FakeTechno tank(AbstractType::Unit);
	building.BunkerLinkedItem = &tank;
	Check("blocks: a bunker holding a unit", building.BlocksCell(&world.At(5, 5)));
	building.BunkerLinkedItem = nullptr;
	Check("blocks: an empty bunker", !building.BlocksCell(&world.At(5, 5)));
	type.FoundationData = nullptr;
	world.At(5, 5).FirstObject = nullptr;
	world.At(6, 5).FirstObject = nullptr;
	Game::IsActive = oldActive;
	world.Reset();
}

void Test_GetWeapon()
{
	BuildingTypeClass & type = FreshType();
	BuildingTypeClass & upgrade = FreshType();
	static WeaponTypeClass own;
	static WeaponTypeClass added;
	static WeaponTypeClass rifle;
	type.Weapon[0].WeaponType = &own;
	FakeBuilding building;
	building.Type = &type;
	BuildingClass & slot = building;
	// (The fake's slot 254 forwards to TechnoClass's body; BuildingClass's
	// is called by name.)
	Check("weapon: the type's own", slot.BuildingClass::GetWeapon(0) == building.TechnoClass::GetWeapon(0)
		&& slot.BuildingClass::GetWeapon(0)->WeaponType == &own);
	// An upgrade with the weapon comes first; one without is passed over.
	building.Upgrades[0] = &upgrade;
	building.UpgradeLevel = 1;
	Check("weapon: an upgrade without one is passed over", slot.BuildingClass::GetWeapon(0)->WeaponType == &own);
	upgrade.Weapon[0].WeaponType = &added;
	Check("weapon: an upgrade's weapon comes first", slot.BuildingClass::GetWeapon(0) == &upgrade.Weapon[0]);
	building.UpgradeLevel = 0;
	Check("weapon: only the levels placed count", slot.BuildingClass::GetWeapon(0)->WeaponType == &own);
	building.Upgrades[0] = nullptr;
	// A garrison that fires answers for its firing occupant.
	type.CanBeOccupied = true;
	type.CanOccupyFire = true;
	static InfantryTypeClass soldierType;
	soldierType.Weapon[0].WeaponType = &rifle;
	FakeInfantry soldier;
	soldier.Type = &soldierType;
	InfantryClass * occupants[1] = {&soldier};
	{
		LentArray<InfantryClass *> lent(building.Occupants, occupants, 1);
		building.FiringOccupantIndex = 0;
		WeaponStruct * const got = slot.BuildingClass::GetWeapon(0);
		if (HasOccupyWeapon<InfantryTypeClass>) {
			Check("weapon: no occupy weapon, the occupant's own weapon 0", got == soldier.GetWeapon(0));
		} else {
			std::printf("note: InfantryTypeClass::OccupyWeapon is not declared; the occupant's own weapon answers\n");
			Check("weapon: the firing occupant's own weapon 0", got == soldier.GetWeapon(0) && got->WeaponType == &rifle);
		}
		building.FiringOccupantIndex = 1;
		Check("weapon: no such occupant, TechnoClass's answer", slot.BuildingClass::GetWeapon(0)->WeaponType == &own);
		building.FiringOccupantIndex = 0;
	}
	type.Weapon[0].WeaponType = nullptr;
	upgrade.Weapon[0].WeaponType = nullptr;
	soldierType.Weapon[0].WeaponType = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World theWorld;
	worldPointer = &theWorld;
	Test_CanTakeUpgrade();
	Test_Light();
	Test_RadialRange();
	Test_Overpowerers();
	Test_Foundation();
	Test_GetWeapon();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
