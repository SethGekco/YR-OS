// Library Gamma 10 (Ares 0.E): the gunner keys. Weapons past the 18
// (Read_Gunner_Keys, TechnoTypeClass::GetWeapon and GetEliteWeapon through
// Extra_Weapon), WeaponTurretIndexX= (TechnoTypeClass::GetTurretWeapon
// through Turret_Of), the IFV mapping reparsed (Map_Turret),
// TechnoClass::SetCurrentWeaponNumber past 17, the turret voxels past the
// 18 (Charger_Turret, Charger_Barrel, Load_Chargers) and WeaponUINameX=
// (Weapon_UI_Name). The readers' and the draw's hooks are checked by the
// code review.

#include "w10a_world.h"
#include "fakes.h"

#include "game/globals.h"
#include "graphics/voxlib.h"
#include "ini/cciniclass.h"
#include "library/gamma10.h"
#include "library/library.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

void TestWeapons(UnitTypeClass & type)
{
	WeaponTypeClass & nineteen = *new WeaponTypeClass("G10GW19"); // kept
	WeaponTypeClass & twenty = *new WeaponTypeClass("G10GE20");   // kept
	CCINIClass rules;
	rules.WriteString("G10GIFV", "Weapon19", "G10GW19");
	rules.WriteString("G10GIFV", "EliteWeapon20", "G10GE20");
	rules.WriteString("G10GIFV", "WeaponTurretIndex2", "3");
	rules.WriteString("G10GIFV", "WeaponTurretIndex3", "200");
	rules.WriteString("G10GIFV", "WeaponUIName19", "TXT_G10GUNNER");
	type.TurretWeapon[1] = 1;
	type.TurretWeapon[2] = 2;

	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Check("gamma9: gamemd's count", Library::Gamma10::Weapon_Cap(20) == 20 && Library::Gamma10::Turret_Cap(20) == 20);
	Check("gamma9: 18 weapon numbers", Library::Gamma10::Weapon_Limit(&type) == 18);
	Library::Read_Techno_Type(&type, &rules);
	Check("gamma9: the mapping as gamemd's", type.GetTurretWeapon(1) == 1);

	Library::Clear();
	Library::Select(Library::Id::Gamma10);
	Check("gamma10: the readers stop at 18", Library::Gamma10::Weapon_Cap(20) == 18
		&& Library::Gamma10::Turret_Cap(20) == 18 && Library::Gamma10::Weapon_Cap(4) == 4);
	Check("gamma10: weapon numbers up to WeaponCount", Library::Gamma10::Weapon_Limit(&type) == 20);
	Library::Read_Techno_Type(&type, &rules);
	Check("gamma10: Weapon19", type.GetWeapon(18)->WeaponType == &nineteen);
	Check("gamma10: EliteWeapon20", type.GetEliteWeapon(19)->WeaponType == &twenty);
	Check("gamma10: Weapon20 unset", type.GetWeapon(19)->WeaponType == nullptr);
	Check("gamma10: past WeaponCount, an empty weapon", type.GetWeapon(40) != nullptr
		&& type.GetWeapon(40)->WeaponType == nullptr);
	Check("gamma10: the first 18 still the type's own", type.GetWeapon(0) == &type.Weapon[0]);
	Check("gamma10: WeaponTurretIndex2 ahead of the mapping", type.GetTurretWeapon(1) == 3);
	Check("gamma10: a turret it lacks ignored", type.GetTurretWeapon(2) == 2);

	// The IFV mapping reparsed.
	bool const charge = type.IsChargeTurret;
	Check("gamma10: weapon -1 handled, nothing stored", Library::Gamma10::Map_Turret(&type, "X", 1, -1)
		&& type.IsChargeTurret == charge);
	Check("gamma10: weapon 19's turret", Library::Gamma10::Map_Turret(&type, "X", 5, 19)
		&& type.GetTurretWeapon(19) == 5);
	Check("gamma10: weapon 4's turret in the type", Library::Gamma10::Map_Turret(&type, "X", 2, 4)
		&& type.TurretWeapon[4] == 2);
	type.TurretWeapon[5] = 0;
	Check("gamma10: a weapon past WeaponCount skipped", Library::Gamma10::Map_Turret(&type, "X", 3, 30)
		&& type.GetTurretWeapon(30) == 0);
	Check("gamma10: a turret past 127 skipped", Library::Gamma10::Map_Turret(&type, "X", 300, 5)
		&& type.TurretWeapon[5] == 0);

	// The unit's weapon number.
	FakeUnit unit;
	unit.Type = &type;
	unit.SetCurrentWeaponNumber(19);
	Check("gamma10: weapon 19 chosen", unit.CurrentWeaponNumber == 19 && unit.CurrentTurretNumber == 5);
	unit.CurrentWeaponNumber = 18;
	Check("gamma10: the unit's weapon 18 is Weapon19", unit.GetWeapon(18)->WeaponType == &nineteen);

	// WeaponUINameX.
	type.Gunner = false;
	Check("gamma10: not a gunner, no name", Library::Gamma10::Weapon_UI_Name(&unit) == nullptr);
	type.Gunner = true;
	Check("gamma10: WeaponUIName19 while weapon 18 is active", Library::Gamma10::Weapon_UI_Name(&unit) != nullptr);
	unit.CurrentWeaponNumber = 0;
	Check("gamma10: unset for weapon 0", Library::Gamma10::Weapon_UI_Name(&unit) == nullptr);

	// The voxels.
	Check("gamma10: turret 3 the type's own", Library::Gamma10::Charger_Turret(&type, 3) == &type.ChargerTurrets[3]
		&& Library::Gamma10::Charger_Barrel(&type, 3) == &type.ChargerBarrels[3]);
	Check("gamma10: turret 19 not loaded", Library::Gamma10::Charger_Turret(&type, 19)->VXL == nullptr
		&& Library::Gamma10::Charger_Barrel(&type, 19)->VXL == nullptr);
	Check("gamma10: a missing turret file fails", !Library::Gamma10::Load_Chargers(&type, "G10GNONE", false));
	Check("gamma10: a missing barrel file does not", Library::Gamma10::Load_Chargers(&type, "G10GNONE", true));

	Library::Clear();
	unit.SetCurrentWeaponNumber(19);
	Check("cleared: 18 weapon numbers", unit.CurrentWeaponNumber == 0);
	Check("cleared: no name", Library::Gamma10::Weapon_UI_Name(&unit) == nullptr);
	unit.Type = nullptr;
	type.Gunner = false;
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	UnitTypeClass & type = *new UnitTypeClass("G10GIFV"); // kept
	type.TurretCount = 20;
	type.WeaponCount = 20;
	TestWeapons(type);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
