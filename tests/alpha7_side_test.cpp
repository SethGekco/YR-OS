// Library Alpha 7's fourth-side and Soviet AI keys: [General]
// SovietAdvancedPower, FourthDisguise, FthParaDropInf, FthParaDropNum
// (RockPatch_Docs_Misc.htm, RockPatch_Docs_Adding_a_new_Side.htm) and
// evamd.ini Fourth=.

#include "w10a_world.h"

#include "audio/voxclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/alpha7.h"
#include "library/library.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

void TestKeys()
{
	// Kept: types outlive the arrays they are lent to.
	InfantryTypeClass & spy = *new InfantryTypeClass;
	InfantryTypeClass & e1 = *new InfantryTypeClass;
	InfantryTypeClass & e2 = *new InfantryTypeClass;
	BuildingTypeClass & reactor = *new BuildingTypeClass;
	BuildingTypeClass & plant = *new BuildingTypeClass;
	std::strcpy(spy.ID, "A7SPY");
	std::strcpy(e1.ID, "A7E1");
	std::strcpy(e2.ID, "A7E2");
	std::strcpy(reactor.ID, "A7REACT");
	std::strcpy(plant.ID, "A7PLANT");
	InfantryTypeClass * infantry[3] = {&spy, &e1, &e2};
	BuildingTypeClass * buildings[2] = {&reactor, &plant};
	LentArray<InfantryTypeClass *> lentInfantry(InfantryTypeClass::Array, infantry, 3);
	LentArray<BuildingTypeClass *> lentBuildings(BuildingTypeClass::Array, buildings, 2);

	CCINIClass ini;
	ini.WriteString("General", "SovietAdvancedPower", "A7REACT");
	ini.WriteString("General", "FourthDisguise", "A7SPY");
	ini.WriteString("General", "FthParaDropInf", "A7E1, A7E2");
	ini.WriteString("General", "FthParaDropNum", "3,2");
	DynamicVectorClass<InfantryTypeClass *> kinds;
	DynamicVectorClass<int> numbers;

	Library::Clear();
	Library::Select(Library::Id::Alpha6);
	Library::Read_General(&ini);
	Check("alpha6: none read", Library::Alpha7::Advanced_Power(&plant) == &plant
		&& Library::Alpha7::Fourth_Disguise(3) == nullptr
		&& !Library::Alpha7::Fourth_Para_Drop(3, kinds, numbers));

	Library::Clear();
	Library::Select(Library::Id::Alpha7);
	Library::Read_General(&ini);
	Check("SovietAdvancedPower: over the rules' NodAdvancedPower", Library::Alpha7::Advanced_Power(&plant) == &reactor
		&& Library::Alpha7::Advanced_Power(nullptr) == &reactor);
	Check("FourthDisguise: side 3's only", Library::Alpha7::Fourth_Disguise(3) == &spy
		&& Library::Alpha7::Fourth_Disguise(2) == nullptr && Library::Alpha7::Fourth_Disguise(1) == nullptr);
	Check("FthParaDrop: side 3's lists", Library::Alpha7::Fourth_Para_Drop(3, kinds, numbers) && kinds.Count == 2
		&& kinds.Items[0] == &e1 && kinds.Items[1] == &e2 && numbers.Count == 2 && numbers.Items[0] == 3
		&& numbers.Items[1] == 2);
	kinds.Clear();
	numbers.Clear();
	Check("FthParaDrop: another side the game's", !Library::Alpha7::Fourth_Para_Drop(1, kinds, numbers)
		&& kinds.Count == 0);

	CCINIClass later;
	later.WriteString("General", "Name", "a map");
	Library::Read_General(&later);
	Check("a later read without the keys keeps them", Library::Alpha7::Fourth_Disguise(3) == &spy
		&& Library::Alpha7::Advanced_Power(&plant) == &reactor);

	CCINIClass uneven;
	uneven.WriteString("General", "FthParaDropNum", "3");
	Library::Read_General(&uneven);
	Check("lists of two lengths: nothing dropped (as the Allies' and Yuri's)",
		Library::Alpha7::Fourth_Para_Drop(3, kinds, numbers) && kinds.Count == 0 && numbers.Count == 0);

	CCINIClass unknown;
	unknown.WriteString("General", "SovietAdvancedPower", "NOSUCH");
	unknown.WriteString("General", "FourthDisguise", "NOSUCH");
	Library::Read_General(&unknown);
	Check("names of no type: the game's", Library::Alpha7::Advanced_Power(&plant) == &plant
		&& Library::Alpha7::Fourth_Disguise(3) == nullptr);

	Library::Clear();
	Library::Select(Library::Id::Alpha7);
	Check("cleared: none", Library::Alpha7::Advanced_Power(&plant) == &plant
		&& Library::Alpha7::Fourth_Disguise(3) == nullptr && !Library::Alpha7::Fourth_Para_Drop(3, kinds, numbers));
	Library::Clear();
}

// evamd.ini Fourth=: side 3's EVA; without it side 3 hears none.
void TestEva()
{
	VoxClass * const line = new VoxClass("A7EVA_LINE");
	VoxClass * const bare = new VoxClass("A7EVA_BARE");
	CCINIClass eva;
	eva.WriteString("A7EVA_LINE", "Yuri", "cyur001");
	eva.WriteString("A7EVA_LINE", "Russian", "csof001");
	eva.WriteString("A7EVA_LINE", "Allied", "ceva001");
	eva.WriteString("A7EVA_LINE", "Fourth", "cfth001");
	eva.WriteString("A7EVA_BARE", "Yuri", "cyur002");
	Library::Clear();
	line->LoadFromINI(&eva);
	bare->LoadFromINI(&eva);
	int const saved = VoxClass::EVAIndex;
	VoxClass::EVAIndex = 3;
	Library::Select(Library::Id::Alpha6);
	Check("alpha6: side 3 hears Yuri's", std::strcmp(line->GetFilename(), "cyur001") == 0);
	Library::Clear();
	line->LoadFromINI(&eva);
	bare->LoadFromINI(&eva);
	Library::Select(Library::Id::Alpha7);
	Check("alpha7: side 3 hears Fourth=", std::strcmp(line->GetFilename(), "cfth001") == 0);
	Check("alpha7: a line without it: none", line != bare && bare->GetFilename()[0] == '\0');
	VoxClass::EVAIndex = 2;
	Check("alpha7: Yuri's side its own", std::strcmp(line->GetFilename(), "cyur001") == 0);
	VoxClass::EVAIndex = 0;
	Check("alpha7: the Allies' their own", std::strcmp(line->GetFilename(), "ceva001") == 0);
	VoxClass::EVAIndex = saved;
	Library::Clear();
	delete line;
	delete bare;
}

} // namespace

int main()
{
	static World world;
	TestKeys();
	TestEva();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
