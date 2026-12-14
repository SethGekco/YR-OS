// Library Gamma 7 (Ares 0.B): [Weapon] Ammo=, [TechnoType] ReloadAmount=,
// EmptyReloadAmount=, as the library reads and answers them. The hooks
// (TechnoClass::GetFireError's ammunition test, TechnoClass::Fire's
// DecreaseAmmo and Gamma 1's reload, UnitClass::Fire's reload timer,
// TechnoClass::Reload's step) are checked by the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "ini/cciniclass.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

int main()
{
	static World world;
	world.Reset();
	UnitTypeClass & tank = *new UnitTypeClass("G7AMTANK");   // kept
	UnitTypeClass & mlrs = *new UnitTypeClass("G7AMMLRS");   // kept
	UnitTypeClass & leech = *new UnitTypeClass("G7AMLEECH"); // kept
	WeaponTypeClass & big = *new WeaponTypeClass("G7AMBIG");   // kept
	WeaponTypeClass & free = *new WeaponTypeClass("G7AMFREE"); // kept
	WeaponTypeClass & one = *new WeaponTypeClass("G7AMONE");   // kept
	tank.Ammo = 6;
	mlrs.Ammo = 6;
	leech.Ammo = 6;
	CCINIClass rules;
	rules.WriteString("G7AMBIG", "Ammo", "3");
	rules.WriteString("G7AMFREE", "Ammo", "0");
	rules.WriteString("G7AMMLRS", "ReloadAmount", "2");
	rules.WriteString("G7AMMLRS", "EmptyReloadAmount", "6");
	rules.WriteString("G7AMLEECH", "ReloadAmount", "-1");
	rules.WriteString("G7AMLEECH", "EmptyReloadAmount", "0");
	auto const read = [&]() {
		for (WeaponTypeClass * weapon : {&big, &free, &one}) {
			Library::Read_Weapon_Type(weapon, &rules);
		}
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&tank, &mlrs, &leech}) {
			Library::Read_Techno_Type(type, &rules);
		}
	};
	FakeUnit unit;
	unit.Type = &tank;
	FakeUnit launcher;
	launcher.Type = &mlrs;
	FakeUnit drain;
	drain.Type = &leech;

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	read();
	unit.Ammo = 2;
	Check("gamma6: one round fires", !Library::Gamma7::Out_Of_Ammo(&unit, &big));
	Library::Gamma7::Use_Ammo(&unit, &big);
	CheckIs("gamma6: one round used", unit.Ammo, 1);
	launcher.Ammo = 2;
	CheckIs("gamma6: one round back", Library::Gamma7::Reloaded(&launcher, 3), 3);

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	read();
	unit.Ammo = 2;
	Check("gamma7: Ammo=3 waits with 2", Library::Gamma7::Out_Of_Ammo(&unit, &big));
	Check("gamma7: a plain weapon fires", !Library::Gamma7::Out_Of_Ammo(&unit, &one));
	unit.Ammo = 0;
	Check("gamma7: Ammo=0 fires empty", !Library::Gamma7::Out_Of_Ammo(&unit, &free));
	Check("gamma7: a plain weapon does not", Library::Gamma7::Out_Of_Ammo(&unit, &one));
	unit.Ammo = 5;
	Library::Gamma7::Use_Ammo(&unit, &big);
	CheckIs("gamma7: three rounds used", unit.Ammo, 2);
	Library::Gamma7::Use_Ammo(&unit, &free);
	CheckIs("gamma7: none used", unit.Ammo, 2);
	Check("gamma7: no reload timer for it", Library::Gamma7::No_Ammo_Used(&free) && !Library::Gamma7::No_Ammo_Used(&big));
	Library::Gamma7::Use_Ammo(&unit, &one);
	CheckIs("gamma7: one round used", unit.Ammo, 1);
	unit.Ammo = -1;
	Check("gamma7: no ammunition kept: fires", !Library::Gamma7::Out_Of_Ammo(&unit, &big));

	launcher.Ammo = 2;
	CheckIs("gamma7: ReloadAmount=2", Library::Gamma7::Reloaded(&launcher, 3), 4);
	launcher.Ammo = 5;
	CheckIs("gamma7: no more than the type's Ammo", Library::Gamma7::Reloaded(&launcher, 6), 6);
	launcher.Ammo = 0;
	CheckIs("gamma7: EmptyReloadAmount=6", Library::Gamma7::Reloaded(&launcher, 1), 6);
	drain.Ammo = 3;
	CheckIs("gamma7: a negative amount", Library::Gamma7::Reloaded(&drain, 4), 2);
	drain.Ammo = 0;
	CheckIs("gamma7: EmptyReloadAmount=0: no reload", Library::Gamma7::Reloaded(&drain, 1), 0);
	unit.Ammo = 3;
	CheckIs("gamma7: no keys: the fallback", Library::Gamma7::Reloaded(&unit, 4), 4);

	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
