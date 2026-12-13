// Library Beta 1 (NPatch 1.00): Type=DropPod with DropInf=, DropInfNum=,
// DropUnits= and DropUnitsNum=, as read and as the objects it sends; and
// AITargetingType= for the new kinds (Alpha 8's clones and the DropPod).

#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/alpha3.h"
#include "library/alpha8.h"
#include "library/beta1.h"
#include "library/library.h"
#include "super/superweapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void Check(std::string const & what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what.c_str());
		++failures;
	}
}

SuperWeaponTypeClass & Super(char const * id)
{
	SuperWeaponTypeClass & type = *new SuperWeaponTypeClass; // kept: types outlive the arrays
	std::strcpy(type.ID, id);
	return type;
}

void TestRead()
{
	SuperWeaponTypeClass & pod = Super("B1POD");
	CCINIClass ini;
	ini.WriteString("B1POD", "Type", "droppod");
	ini.WriteString("B1POD", "DropInf", "B1INF,B1INF2");
	ini.WriteString("B1POD", "DropInfNum", "2,1");
	ini.WriteString("B1POD", "DropUnits", "B1TANK");
	ini.WriteString("B1POD", "DropUnitsNum", "1");

	Library::Clear();
	Library::Select(Library::Id::Alpha8);
	Library::Read_Super_Weapon_Type(&pod, &ini);
	DynamicVectorClass<TechnoTypeClass *> kinds;
	Check("alpha8: no DropPod", !Library::Beta1::Is_Drop_Pod_Clone(&pod)
		&& Library::Beta1::Drop_Pod_Kinds(&pod, kinds) == 0);

	Library::Clear();
	Library::Select(Library::Id::Beta1);
	Library::Read_Super_Weapon_Type(&pod, &ini);
	Check("beta1: a DropPod (any case)", Library::Beta1::Is_Drop_Pod_Clone(&pod));
	Check("its infantry, each by its number, then its vehicles", Library::Beta1::Drop_Pod_Kinds(&pod, kinds) == 4
		&& std::strcmp(kinds.Items[0]->ID, "B1INF") == 0 && std::strcmp(kinds.Items[1]->ID, "B1INF") == 0
		&& std::strcmp(kinds.Items[2]->ID, "B1INF2") == 0 && std::strcmp(kinds.Items[3]->ID, "B1TANK") == 0);
	Check("no house: none sent", Library::Beta1::Drop_Pods(&pod, nullptr, CellStruct{5, 5}) == 0);

	CCINIClass again;
	again.WriteString("B1POD", "Type", "DropPod");
	Library::Read_Super_Weapon_Type(&pod, &again);
	Check("a read without the lists keeps them", Library::Beta1::Drop_Pod_Kinds(&pod, kinds) == 4);

	CCINIClass mismatch;
	mismatch.WriteString("B1POD", "DropUnitsNum", "1,2");
	Library::Read_Super_Weapon_Type(&pod, &mismatch);
	Check("a list whose count is not its numbers': none of it", Library::Beta1::Drop_Pod_Kinds(&pod, kinds) == 3
		&& std::strcmp(kinds.Items[2]->ID, "B1INF2") == 0);

	CCINIClass other;
	other.WriteString("B1POD", "Type", "LightningStorm");
	Library::Read_Super_Weapon_Type(&pod, &other);
	Check("another Type= ends it", !Library::Beta1::Is_Drop_Pod_Clone(&pod));
	Library::Clear();
	Library::Select(Library::Id::Beta1);
	Check("cleared: none", !Library::Beta1::Is_Drop_Pod_Clone(&pod));
	Library::Clear();
}

void TestAI()
{
	SuperWeaponTypeClass & pod = Super("B1PODAI");
	SuperWeaponTypeClass & quiet = Super("B1PODQ");
	SuperWeaponTypeClass & emp = Super("B1EMPAI");
	SuperWeaponTypeClass & upgrade = Super("B1UPGAI");
	CCINIClass ini;
	ini.WriteString("B1PODAI", "Type", "DropPod");
	ini.WriteString("B1PODAI", "AITargetingType", "10");
	ini.WriteString("B1PODQ", "Type", "DropPod");
	ini.WriteString("B1EMPAI", "Type", "EMPulse");
	ini.WriteString("B1EMPAI", "AITargetingType", "1");
	ini.WriteString("B1UPGAI", "Type", "Upgrade");
	ini.WriteString("B1UPGAI", "AITargetingType", "8");

	Library::Clear();
	Library::Select(Library::Id::Alpha8);
	for (SuperWeaponTypeClass * type : {&pod, &quiet, &emp, &upgrade}) {
		Library::Read_Super_Weapon_Type(type, &ini);
	}
	Check("alpha8: the EMPulse clone fired as the nuclear missile", Library::Alpha3::AI_Kind(&emp) == 0);
	Check("alpha8: the Upgrade clone as the Dominator", Library::Alpha3::AI_Kind(&upgrade) == 7);
	Check("alpha8: no DropPod", Library::Alpha3::AI_Kind(&pod) == -1);

	Library::Clear();
	Library::Select(Library::Id::Beta1);
	for (SuperWeaponTypeClass * type : {&pod, &quiet, &emp, &upgrade}) {
		Library::Read_Super_Weapon_Type(type, &ini);
	}
	Check("beta1: the DropPod as the Genetic Mutator", Library::Alpha3::AI_Kind(&pod) == 9);
	Check("beta1: without AITargetingType, no action", Library::Alpha3::AI_Kind(&quiet) == -1);
	Check("beta1: Alpha 8's clones too", Library::Alpha3::AI_Kind(&emp) == 0);
	Library::Clear();
}

} // namespace

int main()
{
	TestRead();
	TestAI();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
