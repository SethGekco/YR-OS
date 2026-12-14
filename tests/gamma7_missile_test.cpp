// Library Gamma 7 (Ares 0.A): Missile.Weapon= and Missile.EliteWeapon=,
// as the library reads and answers them. The hook
// (RocketLocomotionClass::Explode) is checked by the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "types/weapontypeclass.h"

#include <cstdio>

using namespace W10a;

int main()
{
	static World world;
	world.Reset();
	AircraftTypeClass & scud = *new AircraftTypeClass("G7MSSCUD");   // kept
	AircraftTypeClass & plain = *new AircraftTypeClass("G7MSPLAIN"); // kept
	CCINIClass rules;
	rules.WriteString("G7MSSCUD", "Missile.Weapon", "G7MSBOOM");
	auto const read = [&]() {
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&scud, &plain}) {
			Library::Read_Techno_Type(type, &rules);
		}
	};

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	read();
	Check("gamma6: no weapon", Library::Gamma7::Missile_Weapon(&scud, false) == nullptr);

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	read();
	WeaponTypeClass * const boom = Library::Gamma7::Missile_Weapon(&scud, false);
	Check("gamma7: Missile.Weapon=", boom != nullptr && boom == WeaponTypeClass::FindOrAllocate("G7MSBOOM"));
	Check("gamma7: no fall back for an elite one", Library::Gamma7::Missile_Weapon(&scud, true) == nullptr);
	rules.WriteString("G7MSSCUD", "Missile.EliteWeapon", "G7MSBIGBOOM");
	read();
	WeaponTypeClass * const big = Library::Gamma7::Missile_Weapon(&scud, true);
	Check("gamma7: Missile.EliteWeapon=", big != nullptr && big != boom);
	Check("gamma7: the plain one kept", Library::Gamma7::Missile_Weapon(&scud, false) == boom);
	Check("gamma7: another missile: none", Library::Gamma7::Missile_Weapon(&plain, false) == nullptr);
	Check("gamma7: no missile: no explosion", !Library::Gamma7::Missile_Weapon_Explode(nullptr, CoordStruct{0, 0, 0}, false));

	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
