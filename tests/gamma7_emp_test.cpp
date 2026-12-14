// Library Gamma 7 (Ares 0.A): [TechnoType] and [Warhead] EMP.Sparkles=,
// as the library reads and answers them. The hooks (Gamma 1's Paralyse
// and Wake) are checked by the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "animtype/animtypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

int main()
{
	static World world;
	world.Reset();
	AnimTypeClass * const general = AnimTypeClass::FindOrAllocate("G7EMGENERAL");
	RulesClass::Instance->EMPulseSparkles = general;
	UnitTypeClass & tank = *new UnitTypeClass("G7EMTANK");   // kept
	UnitTypeClass & quiet = *new UnitTypeClass("G7EMQUIET"); // kept
	UnitTypeClass & plain = *new UnitTypeClass("G7EMPLAIN"); // kept
	WarheadTypeClass & pulse = *new WarheadTypeClass("G7EMPULSE"); // kept
	WarheadTypeClass & other = *new WarheadTypeClass("G7EMOTHER"); // kept
	CCINIClass rules;
	rules.WriteString("G7EMTANK", "EMP.Sparkles", "G7EMTANKFX");
	rules.WriteString("G7EMQUIET", "EMP.Sparkles", "none");
	rules.WriteString("G7EMPULSE", "EMP.Sparkles", "G7EMPULSEFX");
	auto const read = [&]() {
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&tank, &quiet, &plain}) {
			Library::Read_Techno_Type(type, &rules);
		}
		for (WarheadTypeClass * warhead : {&pulse, &other}) {
			Library::Read_Warhead_Type(warhead, &rules);
		}
	};
	FakeUnit a;
	a.Type = &tank;
	FakeUnit b;
	b.Type = &quiet;
	FakeUnit c;
	c.Type = &plain;

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	read();
	Check("gamma6: none from Gamma 7", Library::Gamma7::Emp_Sparkles_Type(&a, &pulse) == nullptr);

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	read();
	AnimTypeClass * const tankFx = AnimTypeClass::FindOrAllocate("G7EMTANKFX");
	AnimTypeClass * const pulseFx = AnimTypeClass::FindOrAllocate("G7EMPULSEFX");
	Check("gamma7: the type's EMP.Sparkles=", Library::Gamma7::Emp_Sparkles_Type(&a, &other) == tankFx);
	Check("gamma7: the warhead's first", Library::Gamma7::Emp_Sparkles_Type(&a, &pulse) == pulseFx);
	Check("gamma7: none for the type", Library::Gamma7::Emp_Sparkles_Type(&b, &other) == nullptr);
	Check("gamma7: the warhead's over none", Library::Gamma7::Emp_Sparkles_Type(&b, &pulse) == pulseFx);
	Check("gamma7: [General] EMPulseSparkles= by default", Library::Gamma7::Emp_Sparkles_Type(&c, &other) == general);

	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
