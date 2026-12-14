// Library Gamma 2 (Ares 0.2): chrono prisons (Abductor=,
// Abductor.ChangeOwner=, Abductor.AbductBelowPercent=, ImmuneToAbduction=).

#include "w10a_world.h"
#include "fakes.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <initializer_list>

using namespace W10a;

namespace {

void TestAbductor()
{
	WeaponTypeClass & beam = *new WeaponTypeClass("G2ABEAM"); // kept: types outlive the arrays
	WeaponTypeClass & plain = *new WeaponTypeClass("G2APLAIN");
	UnitTypeClass & prison = *new UnitTypeClass("G2APRISON");
	prison.Passengers = 2;
	static_cast<TechnoTypeClass &>(prison).SizeLimit = 2.0;
	UnitTypeClass & tank = *new UnitTypeClass("G2ATANK");
	UnitTypeClass & big = *new UnitTypeClass("G2ABIG");
	UnitTypeClass & guarded = *new UnitTypeClass("G2AGUARD");
	UnitTypeClass & psychic = *new UnitTypeClass("G2APSI");
	psychic.ImmuneToPsionics = true;
	for (UnitTypeClass * type : {&tank, &big, &guarded, &psychic}) {
		type->Strength = 100;
		static_cast<TechnoTypeClass &>(*type).Size = 1.0;
	}
	static_cast<TechnoTypeClass &>(big).Size = 3.0;
	CCINIClass ini;
	ini.WriteString("G2ABEAM", "Abductor", "yes");
	ini.WriteString("G2ABEAM", "Abductor.ChangeOwner", "yes");
	ini.WriteString("G2ABEAM", "Abductor.AbductBelowPercent", "50%");
	ini.WriteString("G2AGUARD", "ImmuneToAbduction", "yes");
	HouseClass & home = *new HouseClass; // kept
	home.Type = new HouseTypeClass("G2AHOME");
	HouseClass & foe = *new HouseClass;
	foe.Type = new HouseTypeClass("G2AFOE");

	FakeUnit firer;
	firer.Type = &prison;
	firer.Owner = &home;
	firer.IsAlive = true;
	firer.InLimbo = false;
	FakeUnit victims[5];
	UnitTypeClass * const types[5] = {&tank, &big, &guarded, &psychic, &tank};
	for (int i = 0; i < 5; ++i) {
		victims[i].Type = types[i];
		victims[i].Owner = &foe;
		victims[i].IsAlive = true;
		victims[i].InLimbo = false;
		victims[i].Health = 40;
	}
	TypedFakeBullet bullet;
	bullet.Owner = &firer;
	auto const shoot = [&](FakeUnit & victim, WeaponTypeClass * weapon) {
		bullet.Target = &victim;
		bullet.WeaponType = weapon;
		return Library::Gamma2::Abduct(&bullet);
	};
	auto const read = [&]() {
		Library::Read_Weapon_Type(&beam, &ini);
		Library::Read_Weapon_Type(&plain, &ini);
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&prison, &tank, &big, &guarded, &psychic}) {
			Library::Read_Techno_Type(type, &ini);
		}
	};

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	read();
	Check("gamma1: damage", !shoot(victims[0], &beam));

	Library::Select(Library::Id::Gamma2);
	read();
	victims[0].Health = 80;
	Check("above AbductBelowPercent=: damage", !shoot(victims[0], &beam));
	victims[0].Health = 40;
	Check("a plain weapon: damage", !shoot(victims[0], &plain));
	Check("below it: abducted", shoot(victims[0], &beam));
	// Limbo twice, as gamemd's absorbing building does (the hold limbos too).
	Check("taken off the map into the hold", victims[0].Limbos >= 1 && firer.Passengers.NumPassengers == 1
		&& firer.Passengers.FirstPassenger == &victims[0] && victims[0].Transporter == &firer);
	Check("its owner changed", victims[0].LastOwningHouseSet == &home);
	Check("too big for the hold: damage", !shoot(victims[1], &beam) && victims[1].Limbos == 0);
	Check("ImmuneToAbduction=: damage", !shoot(victims[2], &beam));
	Check("ImmuneToPsionics=: abducted, its owner kept", shoot(victims[3], &beam) && victims[3].OwningHousesSet == 0);
	Check("a full hold: damage", !shoot(victims[4], &beam));
	firer.Passengers.FirstPassenger = nullptr;
	firer.Passengers.NumPassengers = 0;
	victims[4].InLimbo = false;
	Check("an emptied hold takes it", shoot(victims[4], &beam));
	firer.Passengers.FirstPassenger = nullptr;
	firer.Passengers.NumPassengers = 0;

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Check("cleared: damage", !shoot(victims[2], &beam));
	Library::Clear();
	bullet.Owner = nullptr;
	bullet.Target = nullptr;
	bullet.WeaponType = nullptr;
}

} // namespace

int main()
{
	static World world;
	TestAbductor();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
