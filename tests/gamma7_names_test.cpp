// Library Gamma 7 (Ares 0.B): Fake= and EnemyUIName=, as the library
// reads and answers them. The hooks (DisplayClass's tooltip,
// TechnoClass::DrawExtraInfo, BuildingClass::Infiltrate) are checked by
// the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "text/stringtable.h"

#include <cstdio>

using namespace W10a;

int main()
{
	static World world;
	world.Reset();
	StringTable::IsLoaded = true;
	StringTable::Labels = new CSFLabel[1]{};
	StringTable::LabelCount = 0;
	static HouseTypeClass mineType;
	static HouseTypeClass theirType;
	HouseClass & mine = *new HouseClass;   // kept
	HouseClass & theirs = *new HouseClass; // kept
	mine.Type = &mineType;
	mine.ArrayIndex = 0;
	mine.Allies = 0;
	theirs.Type = &theirType;
	theirs.ArrayIndex = 1;
	theirs.Allies = 0;
	BuildingTypeClass & decoy = *new BuildingTypeClass("G7NMDECOY"); // kept
	BuildingTypeClass & plain = *new BuildingTypeClass("G7NMPLAIN"); // kept
	CCINIClass rules;
	rules.WriteString("G7NMDECOY", "Fake", "yes");
	rules.WriteString("G7NMDECOY", "EnemyUIName", "NAME:G7Hidden");
	auto const read = [&]() {
		Library::Read_Techno_Type(&decoy, &rules);
		Library::Read_Techno_Type(&plain, &rules);
	};
	FakeBuilding theirDecoy;
	theirDecoy.Type = &decoy;
	theirDecoy.Owner = &theirs;
	theirDecoy.UniqueID = 801;
	FakeBuilding theirPlain;
	theirPlain.Type = &plain;
	theirPlain.Owner = &theirs;
	WideChar const real[] = u"Real";
	HouseClass::CurrentPlayer = &mine;

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	read();
	Check("gamma6: the real name", Library::Gamma7::Shown_Name(&theirDecoy, real) == real);
	Check("gamma6: no fake label", Library::Gamma7::Extra_Label(&theirDecoy) == nullptr);

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	read();
	Check("gamma7: an enemy's EnemyUIName", Library::Gamma7::Shown_Name(&theirDecoy, real) != real);
	Check("gamma7: no EnemyUIName", Library::Gamma7::Shown_Name(&theirPlain, real) == real);
	HouseClass::CurrentPlayer = &theirs;
	Check("gamma7: the owner sees it", Library::Gamma7::Shown_Name(&theirDecoy, real) == real);
	HouseClass::CurrentPlayer = &mine;
	Library::Gamma7::Note_Infiltrated(&theirDecoy, &mine);
	Check("gamma7: an infiltrator sees it", Library::Gamma7::Shown_Name(&theirDecoy, real) == real);
	Check("gamma7: Fake=yes labelled", Library::Gamma7::Extra_Label(&theirDecoy) != nullptr);
	Check("gamma7: not a real one", Library::Gamma7::Extra_Label(&theirPlain) == nullptr);

	HouseClass::CurrentPlayer = nullptr;
	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
