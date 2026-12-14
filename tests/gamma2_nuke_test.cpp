// Library Gamma 2 (Ares 0.2): Type=MultiMissile's own keys (SW.Damage=,
// SW.Warhead=, Nuke.Payload=, Nuke.TakeOff=, Nuke.PsiWarning=,
// Nuke.SiloLaunch=), run as Alpha 2's nuke clones.

#include "w10a_world.h"

#include "animtype/animtypeclass.h"
#include "ini/cciniclass.h"
#include "library/alpha2.h"
#include "library/library.h"
#include "super/superweapontypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

void TestNuke()
{
	SuperWeaponTypeClass & nuke = *new SuperWeaponTypeClass("G2NUKE"); // kept, as the other tests' types
	SuperWeaponTypeClass & plain = *new SuperWeaponTypeClass("G2PLAINNUKE");
	SuperWeaponTypeClass & storm = *new SuperWeaponTypeClass("G2NSTORM");
	nuke.Type = 0;
	plain.Type = 0;
	storm.Type = 2;
	CCINIClass ini;
	ini.WriteString("G2NUKE", "SW.Damage", "999");
	ini.WriteString("G2NUKE", "SW.Warhead", "G2NUKEWH");
	ini.WriteString("G2NUKE", "Nuke.Payload", "G2PAYLOAD");
	ini.WriteString("G2NUKE", "Nuke.TakeOff", "G2TAKEOFF");
	ini.WriteString("G2NUKE", "Nuke.PsiWarning", "G2PSI");
	ini.WriteString("G2NUKE", "Nuke.SiloLaunch", "no");
	ini.WriteString("G2PLAINNUKE", "SW.Damage", "-5");
	ini.WriteString("G2PLAINNUKE", "SW.Warhead", "none");
	ini.WriteString("G2NSTORM", "Nuke.Payload", "G2PAYLOAD");
	auto const read = [&]() {
		for (SuperWeaponTypeClass * type : {&nuke, &plain, &storm}) {
			Library::Read_Super_Weapon_Type(type, &ini);
		}
	};
	int const self = nuke.ArrayIndex;
	int const other = plain.ArrayIndex;
	WarheadTypeClass * const payloadHead = WarheadTypeClass::FindOrAllocate("G2PAYLOADWH");
	using namespace Library::Alpha2;

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	read();
	Check("gamma1: no clones", !Is_Nuke_Clone(&nuke) && Nuke_Damage(self, 100) == 100 && Nuke_Silo_Launch(&nuke));

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	read();
	Check("gamma2: every MultiMissile a clone, no other kind", Is_Nuke_Clone(&nuke) && Is_Nuke_Clone(&plain)
		&& Is_Nuke_Clone_At(self) && !Is_Nuke_Clone(&storm));
	Check("SW.Damage=, SW.Warhead=", Nuke_Damage(self, 100) == 999
		&& Nuke_Warhead(self, payloadHead) == WarheadTypeClass::FindOrAllocate("G2NUKEWH"));
	Check("below 0 and none: the payload's", Nuke_Damage(other, 100) == 100
		&& Nuke_Warhead(other, payloadHead) == payloadHead);
	Check("Nuke.Payload=", Nuke_Payload(self) == WeaponTypeClass::FindOrAllocate("G2PAYLOAD"));
	AnimTypeClass * const rulesTakeOff = AnimTypeClass::FindOrAllocate("G2RULESTAKEOFF");
	Check("Nuke.TakeOff=, Nuke.PsiWarning=", Nuke_Take_Off(self, rulesTakeOff) == AnimTypeClass::FindOrAllocate("G2TAKEOFF")
		&& Nuke_Take_Off(other, rulesTakeOff) == rulesTakeOff
		&& std::strcmp(Nuke_Psi_Warning_Name(self, "PSIWARN"), "G2PSI") == 0
		&& std::strcmp(Nuke_Psi_Warning_Name(other, "PSIWARN"), "PSIWARN") == 0);
	Check("Nuke.SiloLaunch=no; any silo type", !Nuke_Silo_Launch(&nuke) && Nuke_Silo_Launch(&plain)
		&& Nuke_Any_Silo(&nuke));

	// The missile going up is the clone's; the payload comes down as
	// gamemd's (not tagged).
	static int upWord = 0;
	static int downWord = 0;
	BulletClass const * const up = reinterpret_cast<BulletClass const *>(&upWord);
	BulletClass const * const down = reinterpret_cast<BulletClass const *>(&downWord);
	Tag_Nuke(up, self, false);
	Tag_Nuke(down, self, true);
	Check("up tagged, payload not", Nuke_Up_Of(up) == self && Nuke_Payload_Of(down) == -1);
	Untag_Nuke(up);
	Untag_Nuke(down);

	// Another Type= drops the clone.
	plain.Type = 1;
	Library::Read_Super_Weapon_Type(&plain, &ini);
	Check("no longer a MultiMissile: no clone", !Is_Nuke_Clone(&plain));
	plain.Type = 0;

	Library::Clear();
	Check("cleared", !Is_Nuke_Clone(&nuke) && Nuke_Silo_Launch(&nuke));
}

} // namespace

int main()
{
	static World world;
	TestNuke();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
