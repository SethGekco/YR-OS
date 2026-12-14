// Library Gamma 7 (Ares 0.A): CrushDamage=, its rank keys,
// CrushDamage.Warhead= and OmniCrusher.Aggressive=, as the library reads
// and answers them. The hooks (UnitClass::TryCrushCell, UnitClass::
// ApproachTarget) are checked by the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

int main()
{
	static World world;
	world.Reset();
	InfantryTypeClass & trooper = *new InfantryTypeClass("G7CRTROOP"); // kept
	InfantryTypeClass & conscript = *new InfantryTypeClass("G7CRCON"); // kept
	UnitTypeClass & fortress = *new UnitTypeClass("G7CRFORT");         // kept
	UnitTypeClass & tank = *new UnitTypeClass("G7CRTANK");             // kept
	fortress.OmniCrusher = true;
	tank.OmniCrusher = true;
	CCINIClass rules;
	rules.WriteString("G7CRTROOP", "CrushDamage.Elite", "40");
	rules.WriteString("G7CRTROOP", "CrushDamage", "10");
	rules.WriteString("G7CRTROOP", "CrushDamage.Veteran", "20");
	rules.WriteString("G7CRFORT", "OmniCrusher.Aggressive", "no");
	auto const read = [&]() {
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&trooper, &conscript, &fortress, &tank}) {
			Library::Read_Techno_Type(type, &rules);
		}
	};
	FakeInfantry man;
	man.Type = &trooper;
	FakeInfantry other;
	other.Type = &conscript;
	FakeUnit fort;
	fort.Type = &fortress;
	FakeUnit rhino;
	rhino.Type = &tank;

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	read();
	CheckIs("gamma6: no crush damage", Library::Gamma7::Crush_Damage(&man), 0);
	Check("gamma6: an omni-crusher closes in", Library::Gamma7::Omni_Aggressive(&fort));

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	read();
	CheckIs("gamma7: CrushDamage= for a rookie", Library::Gamma7::Crush_Damage(&man), 10);
	man.Veterancy.SetVeteran(true);
	CheckIs("gamma7: CrushDamage.Veteran=", Library::Gamma7::Crush_Damage(&man), 20);
	man.Veterancy.SetElite(true);
	CheckIs("gamma7: CrushDamage.Elite= read after the base", Library::Gamma7::Crush_Damage(&man), 40);
	CheckIs("gamma7: another type: none", Library::Gamma7::Crush_Damage(&other), 0);
	Check("gamma7: OmniCrusher.Aggressive=no", !Library::Gamma7::Omni_Aggressive(&fort));
	Check("gamma7: the default", Library::Gamma7::Omni_Aggressive(&rhino));
	tank.OmniCrusher = false;
	Check("gamma7: needs OmniCrusher=", !Library::Gamma7::Omni_Aggressive(&rhino));

	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
