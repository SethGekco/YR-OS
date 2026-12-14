// Library Gamma 6 (Ares 0.7): the Drop Pod super weapon. Type=DropPod
// (a new type: no gamemd kind, the AI aims it as a paradrop),
// DropPod.Types= (infantry only; [General] DropPodTypes=), DropPod.Minimum=
// and .Maximum= ([General] DropPodMinimum=, DropPodMaximum=),
// DropPod.Veterancy= (2.0, up to VeteranCap) and its EVA lines. The pods'
// placing (SuperClass::Launch, through Gamma 1's new types) is checked by
// the code review.

#include "w12n_common.h"

#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/randomizer.h"
#include "super/superweapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

int main()
{
	static World world;
	world.Reset();
	InfantryTypeClass & rifle = *new InfantryTypeClass("G6PODRIFLE"); // kept
	InfantryTypeClass & disk = *new InfantryTypeClass("G6PODDISK"); // kept
	new UnitTypeClass("G6PODTANK"); // kept: not infantry
	SuperWeaponTypeClass & pods = *new SuperWeaponTypeClass("G6PODSW"); // kept
	SuperWeaponTypeClass & plain = *new SuperWeaponTypeClass("G6PODPLAIN"); // kept
	CCINIClass rules;
	rules.WriteString("General", "DropPodTypes", "G6PODRIFLE, G6PODDISK");
	rules.WriteString("General", "DropPodMinimum", "5");
	rules.WriteString("General", "DropPodMaximum", "8");
	rules.WriteString("G6PODSW", "Type", "DropPod");
	rules.WriteString("G6PODPLAIN", "Type", "DropPod");
	rules.WriteString("G6PODSW", "DropPod.Types", "G6PODDISK,G6PODTANK");
	rules.WriteString("G6PODSW", "DropPod.Minimum", "2");
	rules.WriteString("G6PODSW", "DropPod.Maximum", "2");
	rules.WriteString("G6PODSW", "DropPod.Veterancy", "0.5");
	double const savedCap = RulesClass::Instance->VeteranCap;
	RulesClass::Instance->VeteranCap = 2.0;
	Randomizer random(77u);
	auto const read = [&]() {
		Library::Read_General(&rules);
		for (SuperWeaponTypeClass * type : {&pods, &plain}) {
			type->Type = 5;
			Library::Read_Super_Weapon_Type(type, &rules);
		}
	};

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	read();
	Check("gamma5: no such type", Library::Gamma1::New_Kind(&pods) == 0 && pods.Type == 5);
	Check("gamma5: gamemd's EVA line", std::strcmp(Library::Gamma6::Kind_Eva(&pods, 1, "X"), "X") == 0);

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	read();
	Check("gamma6: a new type, no kind of gamemd's", Library::Gamma1::New_Kind(&pods) == 4
		&& Library::Gamma1::Is_New_Type(&pods) && pods.Type == -1);
	Check("gamma6: the AI aims it as a paradrop", Library::Gamma2::AI_Targeting(&plain) == Library::Gamma2::Targeting_ParaDrop);
	auto const & own = Library::Gamma6::Drop_Pod_Types(&pods);
	Check("gamma6: its own types, infantry only", own.size() == 1 && own[0] == &disk);
	auto const & general = Library::Gamma6::Drop_Pod_Types(&plain);
	Check("gamma6: the general types", general.size() == 2 && general[0] == &rifle && general[1] == &disk);
	Check("gamma6: its own count", Library::Gamma6::Drop_Pod_Count(&pods, random) == 2);
	bool within = true;
	for (int i = 0; i < 20; ++i) {
		int const count = Library::Gamma6::Drop_Pod_Count(&plain, random);
		within = within && count >= 5 && count <= 8;
	}
	Check("gamma6: the general count, 5 to 8", within);
	Check("gamma6: its veterancy", Library::Gamma6::Drop_Pod_Veterancy(&pods) == 0.5);
	Check("gamma6: elite by default", Library::Gamma6::Drop_Pod_Veterancy(&plain) == 2.0);
	RulesClass::Instance->VeteranCap = 1.0;
	Check("gamma6: up to VeteranCap", Library::Gamma6::Drop_Pod_Veterancy(&plain) == 1.0);
	Check("gamma6: EVA_DropPodDetected", std::strcmp(Library::Gamma6::Kind_Eva(&pods, 0, "X"), "EVA_DropPodDetected") == 0);
	Check("gamma6: EVA_DropPodReady", std::strcmp(Library::Gamma1::Eva_Ready(&pods, ""), "EVA_DropPodReady") == 0);
	Check("gamma6: no launch without a weapon", Library::Gamma6::Launch_Drop_Pod(nullptr, CellStruct{5, 5}) == 0);

	Library::Clear();
	Check("cleared: none", Library::Gamma6::Drop_Pod_Types(&plain).empty());
	RulesClass::Instance->VeteranCap = savedCap;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
