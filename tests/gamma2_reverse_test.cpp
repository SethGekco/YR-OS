// Library Gamma 2 (Ares 0.2): reverse engineering
// (ReverseEngineersVictims=, SpyEffect.UndoReverseEngineer=,
// CanBeReversed=).

#include "w10a_world.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <initializer_list>

using namespace W10a;

namespace {

void TestReverse()
{
	BuildingTypeClass & grinderType = *new BuildingTypeClass("G2RGRIND"); // kept: types outlive the arrays
	grinderType.Grinding = true;
	BuildingTypeClass & plainType = *new BuildingTypeClass("G2RPLAIN");
	plainType.Grinding = true;
	InfantryTypeClass & soldier = *new InfantryTypeClass("G2RSOLD");
	InfantryTypeClass & locked = *new InfantryTypeClass("G2RLOCK");
	InfantryTypeClass & common = *new InfantryTypeClass("G2RCOMMON");
	UnitTypeClass & tank = *new UnitTypeClass("G2RTANK");
	for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&soldier, &locked, &tank}) {
		type->TechLevel = -1;
		type->BuildLimit = 10;
	}
	common.TechLevel = 1;
	common.BuildLimit = 10;
	CCINIClass ini;
	ini.WriteString("G2RGRIND", "ReverseEngineersVictims", "yes");
	ini.WriteString("G2RGRIND", "SpyEffect.UndoReverseEngineer", "yes");
	ini.WriteString("G2RLOCK", "CanBeReversed", "no");
	HouseClass & house = *new HouseClass; // kept
	house.Type = new HouseTypeClass("G2RHOME");
	house.TechLevel = 10;
	HouseClass & spy = *new HouseClass;
	spy.Type = new HouseTypeClass("G2RSPY");
	FakeBuilding grinder;
	grinder.Type = &grinderType;
	grinder.Owner = &house;
	grinder.UniqueID = 9101;
	FakeBuilding plain;
	plain.Type = &plainType;
	plain.Owner = &house;
	plain.UniqueID = 9102;
	FakeInfantry victim;
	FakeUnit vehicle;
	vehicle.Type = &tank;
	auto const grind = [&](FakeBuilding & building, InfantryTypeClass * type) {
		victim.Type = type;
		Library::Gamma2::Reverse_Engineer(&building, &victim);
	};
	auto const buildable = [&](TechnoTypeClass const * type) {
		return house.CanBuild(type, false, false) == CanBuildResult::Buildable;
	};
	auto const read = [&]() {
		for (TechnoTypeClass * type :
			std::initializer_list<TechnoTypeClass *>{&grinderType, &plainType, &soldier, &locked, &common, &tank}) {
			Library::Read_Techno_Type(type, &ini);
		}
	};

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	read();
	grind(grinder, &soldier);
	Check("gamma1: nothing learnt", !buildable(&soldier));

	Library::Select(Library::Id::Gamma2);
	read();
	Check("not yet buildable", !buildable(&soldier) && !buildable(&tank));
	grind(plain, &soldier);
	Check("a grinder without the key: nothing", !buildable(&soldier));
	grind(grinder, &soldier);
	Check("ground: buildable now, prerequisites and TechLevel ignored", buildable(&soldier)
		&& Library::Gamma2::Reverse_Engineered(&house, &soldier) && house.RecheckTechTree);
	Check("not for another house", !Library::Gamma2::Reverse_Engineered(&spy, &soldier));
	grind(grinder, &locked);
	Check("CanBeReversed=no: nothing", !buildable(&locked));
	grind(grinder, &common);
	Check("already buildable: nothing kept", !Library::Gamma2::Reverse_Engineered(&house, &common));
	Library::Gamma2::Reverse_Engineer(&grinder, &vehicle);
	Check("a vehicle too", buildable(&tank));
	tank.BuildLimit = 0;
	Check("its BuildLimit still asked", !buildable(&tank));
	tank.BuildLimit = 10;

	house.RecheckTechTree = false;
	Library::Gamma2::Undo_Reverse_Engineer(&plain, &spy, true);
	Check("a spy in another building: kept", buildable(&soldier) && !house.RecheckTechTree);
	Library::Gamma2::Undo_Reverse_Engineer(&grinder, &spy, true);
	Check("a spy in the reverser: all it learnt lost", !buildable(&soldier) && !buildable(&tank)
		&& house.RecheckTechTree);

	grind(grinder, &soldier);
	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Check("cleared: nothing learnt", !buildable(&soldier));
	Library::Clear();
	victim.Type = nullptr;
}

} // namespace

int main()
{
	static World world;
	TestReverse();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
