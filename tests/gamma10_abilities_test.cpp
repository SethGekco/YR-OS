// Library Gamma 10 (Ares 0.E): the new veteran and elite abilities
// (Has_Ability, Immune), KillDriver's Driver_Spared and Driver_Chance.
// The hooks (TechnoClass::ReceiveDamage's immunities, the psionic fire
// and capture tests, FootClass's radiation, TemporalClass::CanWarpTarget,
// Gamma 2's Kill_Driver) are checked by the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "ini/cciniclass.h"
#include "library/gamma10.h"
#include "library/library.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

void TestAbilities()
{
	UnitTypeClass & tankType = *new UnitTypeClass("G10ATANK"); // kept
	CCINIClass rules;
	rules.WriteString("G10ATANK", "VeteranAbilities", "FASTER, RADIMMUNE,unwarpable");
	rules.WriteString("G10ATANK", "EliteAbilities", "PSIONICSIMMUNE, PROTECTED_DRIVER");
	FakeUnit tank;
	tank.Type = &tankType;

	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Library::Read_Techno_Type(&tankType, &rules);
	tank.Veterancy.SetElite(true);
	Check("gamma9: no new ability", !Library::Gamma10::Has_Ability(&tank, Library::Gamma10::RadImmune));
	Check("gamma9: the type's flag", Library::Gamma10::Immune(&tank, Library::Gamma10::RadImmune, true)
		&& !Library::Gamma10::Immune(&tank, Library::Gamma10::RadImmune, false));

	Library::Clear();
	Library::Select(Library::Id::Gamma10);
	Library::Read_Techno_Type(&tankType, &rules);
	tank.Veterancy.Reset();
	Check("gamma10: a rookie, none", !Library::Gamma10::Has_Ability(&tank, Library::Gamma10::RadImmune));
	tank.Veterancy.SetVeteran(true);
	Check("gamma10: a veteran, its veteran abilities", Library::Gamma10::Has_Ability(&tank, Library::Gamma10::RadImmune)
		&& Library::Gamma10::Has_Ability(&tank, Library::Gamma10::Unwarpable));
	Check("gamma10: a veteran, not the elite ones", !Library::Gamma10::Has_Ability(&tank, Library::Gamma10::PsionicsImmune));
	Check("gamma10: unlisted, none", !Library::Gamma10::Has_Ability(&tank, Library::Gamma10::PoisonImmune));
	tank.Veterancy.SetElite(true);
	Check("gamma10: an elite, both lists", Library::Gamma10::Has_Ability(&tank, Library::Gamma10::RadImmune)
		&& Library::Gamma10::Has_Ability(&tank, Library::Gamma10::ProtectedDriver));
	Check("gamma10: immune by the ability", Library::Gamma10::Immune(&tank, Library::Gamma10::PsionicsImmune, false));

	// KillDriver: the protected driver and the immunities.
	WarheadTypeClass & sap = *new WarheadTypeClass("G10ASAP"); // kept
	WarheadTypeClass & rad = *new WarheadTypeClass("G10ARAD"); // kept
	rad.Radiation = true;
	Check("gamma10: an elite's protected driver", Library::Gamma10::Driver_Spared(&tank, &sap));
	tank.Veterancy.SetVeteran(true);
	Check("gamma10: a veteran's, not protected", !Library::Gamma10::Driver_Spared(&tank, &sap));
	Check("gamma10: radiation against a RADIMMUNE veteran", Library::Gamma10::Driver_Spared(&tank, &rad));
	tank.Veterancy.Reset();
	tankType.ImmuneToRadiation = true;
	Check("gamma10: radiation against ImmuneToRadiation", Library::Gamma10::Driver_Spared(&tank, &rad));
	tankType.ImmuneToRadiation = false;
	Check("gamma10: a plain driver", !Library::Gamma10::Driver_Spared(&tank, &rad));

	// KillDriver.Chance=: no draw at 100%, never at 0%.
	WarheadTypeClass & never = *new WarheadTypeClass("G10ANEVER"); // kept
	rules.WriteString("G10ANEVER", "KillDriver.Chance", "0%");
	Library::Read_Warhead_Type(&never, &rules);
	Check("gamma10: not given, always", Library::Gamma10::Driver_Chance(&sap));
	Check("gamma10: 0%, never", !Library::Gamma10::Driver_Chance(&never));
	Library::Clear();
	Check("cleared", !Library::Gamma10::Has_Ability(&tank, Library::Gamma10::RadImmune)
		&& Library::Gamma10::Driver_Chance(&never));
	tank.Type = nullptr;
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestAbilities();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
