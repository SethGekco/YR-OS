// Library Gamma 5 (Ares 0.5), part C: the cloak changes and keys. Units
// switched off or of a type with Cloakable.Allowed=no, the generator's
// cloak by height, the per-type sounds and stages, and a parasite kept in
// a cloaking victim. CloakStop= (a moving locomotor), Cloakable.Deployed=
// and Cloakable.Powered= are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma5.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

void TestCloak(World & world)
{
	LentRules lent;
	lent.Rules.HoverHeight = 120;
	lent.Rules.CloakingStages = 5;
	CCINIClass * const savedIni = CCINIClass::INI_Rules;
	CCINIClass rulesmd;
	CCINIClass::INI_Rules = &rulesmd;

	static UnitTypeClass stealth;
	std::strcpy(stealth.ID, "G5STEALTH");
	static UnitTypeClass tower;
	std::strcpy(tower.ID, "G5NOCLOAK");
	static UnitTypeClass plain;
	std::strcpy(plain.ID, "G5PLAINTANK");
	rulesmd.WriteString("G5STEALTH", "CloakSound", "G5NOSUCHSOUND");
	rulesmd.WriteString("G5STEALTH", "Cloakable.Stages", "10");
	rulesmd.WriteString("G5NOCLOAK", "Cloakable.Allowed", "no");
	rulesmd.WriteString("AudioVisual", "DecloakSound", "G5NOSUCHSOUND");
	rulesmd.WriteString("General", "CloakHeight", "40");

	HouseClass & house = *new HouseClass; // kept
	house.ArrayIndex = 2;
	FakeUnit cloaker;
	cloaker.Type = &stealth;
	cloaker.Cloakable = true;
	cloaker.Owner = &house;
	Place(cloaker, Centre(5, 5));
	FakeUnit forbidden;
	forbidden.Type = &tower;
	forbidden.Cloakable = true;
	forbidden.Owner = &house;
	Place(forbidden, Centre(6, 5));
	FakeUnit covered;
	covered.Type = &plain;
	covered.Owner = &house;
	Place(covered, Centre(7, 5));
	world.At(7, 5).CloakGen_AddHouse(2);
	world.At(6, 5).CloakGen_AddHouse(2);

	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	Library::Read_Techno_Type(&stealth, &rulesmd);
	Library::Read_Techno_Type(&tower, &rulesmd);
	Check("gamma4: gamemd's verdicts", Library::Gamma5::Ready_Verdict(&forbidden) == -1
		&& Library::Gamma5::Uncloak_Verdict(&forbidden) == -1);
	Check("gamma4: the global sound and stages", Library::Gamma5::Cloak_Sound(&cloaker, true, 7) == 7
		&& Library::Gamma5::Cloak_Stages(&cloaker, 5) == 5);
	Library::Gamma5::Cloak_Disappearing(&cloaker);
	Check("gamma4: the parasite lets go", !Library::Gamma5::Parasite_Stays(&cloaker, false));
	Library::Gamma5::Cloak_Disappearing(nullptr);

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	Library::Read_Techno_Type(&stealth, &rulesmd);
	Library::Read_Techno_Type(&tower, &rulesmd);
	Library::Read_Techno_Type(&plain, &rulesmd);
	Library::Gamma5::Read_General(&rulesmd);
	Check("gamma5: a cloakable unit cloaks itself", Library::Gamma5::Self_Cloak(&cloaker)
		&& Library::Gamma5::Ready_Verdict(&cloaker) == 1 && Library::Gamma5::Uncloak_Verdict(&cloaker) == 0);
	Check("gamma5: Cloakable.Allowed=no never, a generator neither", Library::Gamma5::Ready_Verdict(&forbidden) == 0
		&& Library::Gamma5::Uncloak_Verdict(&forbidden) == 1 && !Library::Gamma5::Cloak_Allowed(&forbidden));
	Check("gamma5: a generator's cloak", Library::Gamma5::Ready_Verdict(&covered) == 1
		&& Library::Gamma5::Uncloak_Verdict(&covered) == 0);
	cloaker.Deactivated = true;
	Check("gamma5: switched off, no cloak of its own", !Library::Gamma5::Self_Cloak(&cloaker)
		&& Library::Gamma5::Ready_Verdict(&cloaker) == 0 && Library::Gamma5::Uncloak_Verdict(&cloaker) == 1);
	world.At(5, 5).CloakGen_AddHouse(2);
	Check("gamma5: switched off, a generator still", Library::Gamma5::Ready_Verdict(&cloaker) == 1
		&& Library::Gamma5::Uncloak_Verdict(&cloaker) == 0);
	world.At(5, 5).CloakGen_RemHouse(2);
	cloaker.Deactivated = false;
	Check("gamma5: CloakHeight read", Library::Gamma5::Cloak_Height() == 40);
	Check("gamma5: the type's cloak sound, the global decloak sound",
		Library::Gamma5::Cloak_Sound(&cloaker, true, 7) == -1 && Library::Gamma5::Cloak_Sound(&covered, false, 7) == -1
		&& Library::Gamma5::Cloak_Sound(&covered, true, 7) == 7);
	Check("gamma5: the type's stages", Library::Gamma5::Cloak_Stages(&cloaker, 5) == 10
		&& Library::Gamma5::Cloak_Stages(&covered, 5) == 5);
	Check("gamma5: the share in the type's stages", Library::Gamma5::Stage_Share(&cloaker, 5, 999) == 128
		&& Library::Gamma5::Stage_Share(&covered, 5, 999) == 999);
	Library::Gamma5::Cloak_Disappearing(&cloaker);
	Check("gamma5: the parasite stays", Library::Gamma5::Parasite_Stays(&cloaker, false)
		&& !Library::Gamma5::Parasite_Stays(&cloaker, true) && !Library::Gamma5::Parasite_Stays(&covered, false));
	Library::Gamma5::Cloak_Disappearing(nullptr);

	// A later INI without the keys keeps them; the rules INI reads afresh.
	CCINIClass map;
	Library::Read_Techno_Type(&tower, &map);
	Library::Gamma5::Read_General(&map);
	Check("gamma5: kept by a later INI", !Library::Gamma5::Cloak_Allowed(&forbidden) && Library::Gamma5::Cloak_Height() == 40);
	CCINIClass fresh;
	CCINIClass::INI_Rules = &fresh;
	Library::Read_Techno_Type(&tower, &fresh);
	Library::Gamma5::Read_General(&fresh);
	Check("gamma5: the rules INI afresh: HoverHeight", Library::Gamma5::Cloak_Allowed(&forbidden)
		&& Library::Gamma5::Cloak_Height() == 120);

	Library::Clear();
	world.At(7, 5).CloakGen_RemHouse(2);
	world.At(6, 5).CloakGen_RemHouse(2);
	CCINIClass::INI_Rules = savedIni;
}

} // namespace

int main()
{
	World & world = *new World; // kept
	TestCloak(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
