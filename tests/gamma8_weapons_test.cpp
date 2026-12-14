// Library Gamma 8 (Ares 0.C): NoAmmoWeapon=/NoAmmoAmount= (the weapon
// chosen once the ammo is at or below the amount, through UnitClass::
// SelectWeapon; a type without ammo keeps gamemd's), AttachEffect.
// InitialDelay= (the type's own effect first after that many frames), and
// SubjectToFirestorm= no longer read. The firestorm hook (Gamma 1's
// Firestorm_Stops) is checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "ini/cciniclass.h"
#include "library/gamma4.h"
#include "library/gamma8.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

void TestNoAmmo()
{
	UnitTypeClass & jet = *new UnitTypeClass("G8WJET");     // kept
	UnitTypeClass & tank = *new UnitTypeClass("G8WTANK");   // kept
	jet.Ammo = 4;
	tank.Ammo = -1;
	CCINIClass rules;
	rules.WriteString("G8WJET", "NoAmmoWeapon", "1");
	rules.WriteString("G8WTANK", "NoAmmoWeapon", "1");
	FakeUnit plane;
	plane.Type = &jet;
	plane.Ammo = 0;
	FakeUnit gun;
	gun.Type = &tank;
	gun.Ammo = -1;
	FakeUnit target;
	Place(target, Centre(8, 8));

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Library::Read_Techno_Type(&jet, &rules);
	Check("gamma7: gamemd's choice", Library::Gamma8::No_Ammo_Weapon(&plane) == -1 && plane.UnitClass::SelectWeapon(&target) == 0);
	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	Library::Read_Techno_Type(&jet, &rules);
	Library::Read_Techno_Type(&tank, &rules);
	Check("gamma8: empty, the secondary", Library::Gamma8::No_Ammo_Weapon(&plane) == 1 && plane.UnitClass::SelectWeapon(&target) == 1);
	plane.Ammo = 1;
	Check("gamma8: ammo left, gamemd's", plane.UnitClass::SelectWeapon(&target) == 0);
	CCINIClass map;
	map.WriteString("G8WJET", "NoAmmoAmount", "2");
	Library::Read_Techno_Type(&jet, &map);
	Check("gamma8: at the amount", plane.UnitClass::SelectWeapon(&target) == 1);
	plane.Ammo = 3;
	Check("gamma8: above it", plane.UnitClass::SelectWeapon(&target) == 0);
	Check("gamma8: a type without ammo keeps gamemd's", gun.UnitClass::SelectWeapon(&target) == 0);
	Library::Clear();
}

void TestInitialDelay()
{
	static UnitTypeClass tank;
	std::strcpy(tank.ID, "G8WFX");
	CCINIClass ini;
	ini.WriteString("G8WFX", "AttachEffect.Duration", "10");
	ini.WriteString("G8WFX", "AttachEffect.InitialDelay", "3");
	FakeUnit unit;
	unit.Type = &tank;
	Place(unit, Centre(4, 4));
	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Library::Read_Techno_Type(&tank, &ini);
	Library::Gamma4::Update_Effects(&unit);
	CheckIs("gamma7: at once", Library::Gamma4::Effect_Count(&unit), 1);
	Library::Gamma4::Forget_Effects(&unit);
	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	Library::Read_Techno_Type(&tank, &ini);
	for (int frame = 0; frame < 3; ++frame) {
		Library::Gamma4::Update_Effects(&unit);
	}
	CheckIs("gamma8: not in the first 3 frames", Library::Gamma4::Effect_Count(&unit), 0);
	Library::Gamma4::Update_Effects(&unit);
	CheckIs("gamma8: on the 4th", Library::Gamma4::Effect_Count(&unit), 1);
	Library::Gamma4::Forget_Effects(&unit);
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestNoAmmo();
	world.Reset();
	TestInitialDelay();
	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Check("gamma7: SubjectToFirestorm=no honoured", Library::Gamma8::Projectile_Unshielded(true));
	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	Check("gamma8: no longer", !Library::Gamma8::Projectile_Unshielded(true)
		&& !Library::Gamma8::Projectile_Unshielded(false));
	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
