// Library Gamma 6 (Ares 0.7): DamageSparks= for every type (Cyborg's for
// infantry, not cleared by a read without the section),
// DamageSmokeParticleSystems= and DamageSparksParticleSystems= over the
// filtered DamageParticleSystems, and an aircraft's Smoke.Anim=,
// Smoke.ChanceRed= and Smoke.ChanceDead=. The hooks (TechnoClass::Update's
// sparks, ReceiveDamage's smoke, AircraftClass::Update's smoke) are checked
// by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "animtype/animtypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "particle/particlesystemtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

void TestParticles()
{
	InfantryTypeClass & cyborg = *new InfantryTypeClass; // kept
	std::snprintf(cyborg.ID, sizeof(cyborg.ID), "G6CYBORG");
	cyborg.Cyborg = true;
	cyborg.DamageSparks = false; // gamemd's read without the section cleared it
	UnitTypeClass & tank = *new UnitTypeClass("G6SPARKTANK"); // kept
	UnitTypeClass & plain = *new UnitTypeClass("G6PLAINTANK"); // kept
	plain.DamageSparks = true;
	CCINIClass ini;
	ini.WriteString("G6SPARKTANK", "DamageSparks", "yes");
	ini.WriteString("G6SPARKTANK", "DamageSmokeParticleSystems", "G6FIRE, G6STEAM");
	ini.WriteString("G6SPARKTANK", "DamageSparksParticleSystems", "G6ZAP");

	Library::Clear();
	Library::Read_Techno_Type(&tank, &ini);
	Check("gamemd: the field", !Library::Gamma6::Damage_Sparks(&tank) && Library::Gamma6::Damage_Sparks(&plain)
		&& !Library::Gamma6::Damage_Sparks(&cyborg));
	Check("gamemd: no lists", Library::Gamma6::Damage_System_Count(&tank, false) == -1);

	Library::Select(Library::Id::Gamma6);
	for (TechnoTypeClass * type : {static_cast<TechnoTypeClass *>(&cyborg), static_cast<TechnoTypeClass *>(&tank),
			 static_cast<TechnoTypeClass *>(&plain)}) {
		Library::Read_Techno_Type(type, &ini);
	}
	Check("gamma6: Cyborg's for infantry", Library::Gamma6::Damage_Sparks(&cyborg));
	Check("gamma6: no otherwise", !Library::Gamma6::Damage_Sparks(&plain));
	Check("gamma6: DamageSparks=yes", Library::Gamma6::Damage_Sparks(&tank));
	Check("gamma6: the smoke list", Library::Gamma6::Damage_System_Count(&tank, false) == 2
		&& Library::Gamma6::Damage_System(&tank, false, 1) == ParticleSystemTypeClass::FindOrAllocate("G6STEAM"));
	Check("gamma6: the sparks list", Library::Gamma6::Damage_System_Count(&tank, true) == 1
		&& Library::Gamma6::Damage_System(&tank, true, 0) == ParticleSystemTypeClass::FindOrAllocate("G6ZAP"));
	Check("gamma6: not given, gamemd's filter", Library::Gamma6::Damage_System_Count(&plain, true) == -1
		&& Library::Gamma6::Damage_System(&tank, false, 2) == nullptr);
	Library::Clear();
}

void TestSmoke()
{
	AnimTypeClass & standard = *new AnimTypeClass("SGRYSMK1"); // kept: registered
	AnimTypeClass & own = *new AnimTypeClass("G6PUFF"); // kept
	AircraftTypeClass & jet = *new AircraftTypeClass("G6JET"); // kept
	AircraftTypeClass & prop = *new AircraftTypeClass("G6PROP"); // kept
	FakeAircraft plane;
	plane.Type = &jet;
	plane.Health = 50;
	CCINIClass ini;
	ini.WriteString("G6JET", "Smoke.Anim", "G6PUFF");
	ini.WriteString("G6JET", "Smoke.ChanceRed", "25");
	ini.WriteString("G6JET", "Smoke.ChanceDead", "0");
	AnimTypeClass * anim = nullptr;

	Library::Clear();
	Library::Read_Techno_Type(&jet, &ini);
	Check("gamemd: the live chance", Library::Gamma6::Smoke_Chance(&plane, 10) == 10
		&& !Library::Gamma6::Smoke_Anim(&plane, &anim));

	Library::Select(Library::Id::Gamma6);
	Library::Read_Techno_Type(&jet, &ini);
	Library::Read_Techno_Type(&prop, &ini);
	Check("gamma6: Smoke.ChanceRed=", Library::Gamma6::Smoke_Chance(&plane, 10) == 25);
	plane.Health = 0;
	Check("gamma6: Smoke.ChanceDead=", Library::Gamma6::Smoke_Chance(&plane, 80) == 0);
	Check("gamma6: Smoke.Anim=", Library::Gamma6::Smoke_Anim(&plane, &anim) && anim == &own);
	plane.Type = &prop;
	plane.Health = 50;
	Check("gamma6: the defaults", Library::Gamma6::Smoke_Chance(&plane, 7) == 10
		&& Library::Gamma6::Smoke_Anim(&plane, &anim) && anim == &standard);
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestParticles();
	TestSmoke();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
