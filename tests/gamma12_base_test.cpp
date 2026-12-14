// Library Gamma 12 (Ares 3.0), the fourth batch: AIBaseNormal= and
// AIInnerBase= (AI_Base_Normal, AI_Inner_Base) and the art's
// DockUnloadCell= and DockUnloadFacing= (Dock_Cell, Dock_Of,
// Dock_Facing). The hooks (BuildingClass::ReceiveCommand's dock cell,
// the base spacing marks, the base planner's rim weights, UnitClass's AI
// and unloading) are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma12.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>

using namespace W12n;

namespace {

World * world = nullptr;

struct Things
{
	BuildingTypeClass Refinery{"G12BREF"};
	BuildingTypeClass Stock{"G12BSTOCK"};
	BuildingTypeClass Slave{"G12BSLAVE"};
	BuildingTypeClass Kept{"G12BKEPT"};
	BuildingTypeClass Plain{"G12BPLAIN"};
	BuildingTypeClass Shy{"G12BSHY"};
	BuildingTypeClass Cloak{"G12BCLOAK"};
	BuildingTypeClass Open{"G12BOPEN"};
	BuildingTypeClass Odd{"G12BODD"};
	UnitTypeClass Miner{"G12BMINER"};
	HouseClass House;
	Vehicle Unit;
	FakeBuilding Dock;
	TechnoClass * Links[1] = {nullptr};
};

void Read_All(Things & t, CCINIClass & ini)
{
	for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&t.Refinery, &t.Stock, &t.Slave, &t.Kept,
			 &t.Plain, &t.Shy, &t.Cloak, &t.Open, &t.Odd, &t.Miner}) {
		Library::Read_Techno_Type(type, &ini);
	}
}

CCINIClass & Keys(Things & t)
{
	static CCINIClass ini;
	std::strcpy(t.Refinery.ImageFile, "G12BREFART");
	std::strcpy(t.Odd.ImageFile, "G12BODDART");
	CCINIClass::INI_Art.WriteString("G12BREFART", "DockUnloadCell", "1,2");
	CCINIClass::INI_Art.WriteString("G12BREFART", "DockUnloadFacing", "16");
	CCINIClass::INI_Art.WriteString("G12BODDART", "DockUnloadFacing", "40");
	ini.WriteString("G12BKEPT", "AIBaseNormal", "yes");
	ini.WriteString("G12BPLAIN", "AIBaseNormal", "no");
	ini.WriteString("G12BSHY", "AIInnerBase", "yes");
	ini.WriteString("G12BOPEN", "AIInnerBase", "no");
	// Keys on a vehicle are not a building's.
	ini.WriteString("G12BMINER", "AIBaseNormal", "no");
	t.Slave.UndeploysInto = &t.Miner;
	t.Slave.ResourceGatherer = true;
	t.Kept.UndeploysInto = &t.Miner;
	t.Kept.ResourceGatherer = true;
	t.Cloak.CloakGenerator = true;
	t.Open.CloakGenerator = true;
	return ini;
}

void TestBase(Things & t)
{
	CCINIClass & ini = Keys(t);
	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	Read_All(t, ini);
	Check("gamma11: gamemd's base space", Library::Gamma12::AI_Base_Normal(&t.Stock)
		&& !Library::Gamma12::AI_Base_Normal(&t.Slave) && !Library::Gamma12::AI_Base_Normal(&t.Kept)
		&& Library::Gamma12::AI_Base_Normal(&t.Plain));
	Check("gamma11: CloakGenerator= inner", Library::Gamma12::AI_Inner_Base(&t.Cloak)
		&& Library::Gamma12::AI_Inner_Base(&t.Open) && !Library::Gamma12::AI_Inner_Base(&t.Shy));

	Library::Select(Library::Id::Gamma12);
	Read_All(t, ini);
	Check("no key: gamemd's", Library::Gamma12::AI_Base_Normal(&t.Stock) && !Library::Gamma12::AI_Base_Normal(&t.Slave));
	Check("AIBaseNormal=yes on a deployed miner", Library::Gamma12::AI_Base_Normal(&t.Kept));
	Check("AIBaseNormal=no", !Library::Gamma12::AI_Base_Normal(&t.Plain));
	Check("AIInnerBase: CloakGenerator= without the key", Library::Gamma12::AI_Inner_Base(&t.Cloak)
		&& !Library::Gamma12::AI_Inner_Base(&t.Stock));
	Check("AIInnerBase=yes and =no", Library::Gamma12::AI_Inner_Base(&t.Shy) && !Library::Gamma12::AI_Inner_Base(&t.Open));
	Library::Clear();
}

void TestDock(Things & t)
{
	CCINIClass & ini = Keys(t);
	world->Reset();
	t.Dock.Owner = &t.House;
	t.Unit.Owner = &t.House;
	t.Unit.RadioLinks.Items = t.Links;
	t.Unit.RadioLinks.Capacity = 1;
	t.Unit.RadioLinks.IsAllocated = false;
	t.Links[0] = &t.Dock;
	CellStruct const stock{13, 11}; // gamemd's: the building's cell (10, 10) plus 3, 1

	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	Read_All(t, ini);
	t.Dock.Type = &t.Refinery;
	CellStruct cell = Library::Gamma12::Dock_Cell(&t.Dock, stock);
	Check("gamma11: gamemd's cell", cell.X == 13 && cell.Y == 11);
	Check("gamma11: gamemd's east", Library::Gamma12::Dock_Facing(&t.Dock, 0x4000) == 0x4000);
	Check("gamma11: the neighbour", Library::Gamma12::Dock_Of(&t.Unit) == nullptr);

	Library::Select(Library::Id::Gamma12);
	Read_All(t, ini);
	cell = Library::Gamma12::Dock_Cell(&t.Dock, stock);
	Check("DockUnloadCell=1,2", cell.X == 11 && cell.Y == 12);
	Check("DockUnloadFacing=16: south", Library::Gamma12::Dock_Facing(&t.Dock, 0x4000) == 0x8000);
	Check("a moved dock: the link", Library::Gamma12::Dock_Of(&t.Unit) == &t.Dock);
	t.Dock.Type = &t.Odd;
	cell = Library::Gamma12::Dock_Cell(&t.Dock, stock);
	Check("a facing alone: gamemd's cell", cell.X == 13 && cell.Y == 11);
	Check("facing32 kept in range (40: 8, east)", Library::Gamma12::Dock_Facing(&t.Dock, 0x1234) == 0x4000);
	Check("an unmoved dock: the neighbour", Library::Gamma12::Dock_Of(&t.Unit) == nullptr);
	t.Dock.Type = &t.Stock;
	cell = Library::Gamma12::Dock_Cell(&t.Dock, stock);
	Check("no keys: gamemd's", cell.X == 13 && cell.Y == 11 && Library::Gamma12::Dock_Facing(&t.Dock, 0x4000) == 0x4000);
	t.Links[0] = nullptr;
	Check("no link: the neighbour", Library::Gamma12::Dock_Of(&t.Unit) == nullptr);
	Check("no dock: the facing given", Library::Gamma12::Dock_Facing(nullptr, 0x4000) == 0x4000);
	Library::Clear();
}

} // namespace

int main()
{
	world = new World;
	Things * const things = new Things; // kept: the types stay registered
	TestBase(*things);
	TestDock(*things);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
