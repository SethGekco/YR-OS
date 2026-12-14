// Library Gamma 9 (Ares 0.D, 0.Dp1): BuildupTime= and SellTime= per
// building type (a frame each at least; a sale at its own pace),
// AIBuildCounts= and AIExtraCounts= (more of a type in the AI's plan,
// after its first) and RepairStopOnInsufficientFunds=no (a human's repair
// pauses). The hooks (the buildup loads, BuildingClass::BeginMode,
// HouseClass::GenerateBaseNodes, BuildingClass::Update's repair) are
// checked by the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "runtime/vectorclass.h"

#include <cstdio>

using namespace W10a;

namespace {

int Count_Of(DynamicVectorClass<BuildingTypeClass *> const & order, BuildingTypeClass const * type)
{
	int count = 0;
	for (int i = 0; i < order.Count; ++i) {
		count += order.Items[i] == type ? 1 : 0;
	}
	return count;
}

void TestTimes()
{
	BuildingTypeClass & slow = *new BuildingTypeClass("G9BSLOW"); // kept
	BuildingTypeClass & plain = *new BuildingTypeClass("G9BPLAIN"); // kept
	slow.BuildingAnimFrame[0].Count = 9;
	plain.BuildingAnimFrame[0].Count = 9;
	CCINIClass rules;
	rules.WriteString("G9BSLOW", "BuildupTime", "0.5");
	rules.WriteString("G9BSLOW", "SellTime", "0.1");
	FakeBuilding building;
	building.Type = &slow;
	building.CurrentMission = Mission::Selling;

	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	Library::Read_Techno_Type(&slow, &rules);
	Check("gamma8: [General]'s", Library::Gamma9::Buildup_Time(&slow, 0.06) == 0.06);
	Check("gamma8: frames may be skipped", Library::Gamma9::Buildup_Duration(0) == 0);
	Check("gamma8: the buildup's pace", Library::Gamma9::Buildup_Rate(&building, 6) == 6);
	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Library::Read_Techno_Type(&slow, &rules);
	Library::Read_Techno_Type(&plain, &rules);
	Check("gamma9: its own", Library::Gamma9::Buildup_Time(&slow, 0.06) == 0.5);
	Check("gamma9: not given", Library::Gamma9::Buildup_Time(&plain, 0.06) == 0.06);
	Check("gamma9: a frame each at least", Library::Gamma9::Buildup_Duration(0) == 1
		&& Library::Gamma9::Buildup_Duration(4) == 4);
	Check("gamma9: sold in 0.1 minutes over 9 frames", Library::Gamma9::Buildup_Rate(&building, 6) == 10);
	building.CurrentMission = Mission::Construction;
	Check("gamma9: built at the buildup's pace", Library::Gamma9::Buildup_Rate(&building, 6) == 6);
	building.Type = &plain;
	building.CurrentMission = Mission::Selling;
	Check("gamma9: no SellTime, the buildup's", Library::Gamma9::Buildup_Rate(&building, 6) == 6);
	building.CurrentMission = Mission::None;
	Library::Clear();
}

void TestCounts()
{
	BuildingTypeClass & yard = *new BuildingTypeClass("G9BYARD"); // kept
	BuildingTypeClass & barracks = *new BuildingTypeClass("G9BBARR"); // kept
	BuildingTypeClass & lab = *new BuildingTypeClass("G9BLAB"); // kept
	CCINIClass rules;
	rules.WriteString("G9BBARR", "AIBuildCounts", "3,2,1");
	rules.WriteString("G9BBARR", "AIExtraCounts", "0,0,2");
	rules.WriteString("G9BLAB", "AIBuildCounts", "0");
	static HouseTypeClass country;
	HouseClass & house = *new HouseClass; // kept
	house.Type = &country;

	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	Library::Read_Techno_Type(&barracks, &rules);
	DynamicVectorClass<BuildingTypeClass *> order;
	order.AddItem(&yard);
	order.AddItem(&barracks);
	order.AddItem(&lab);
	house.AIDifficulty = 0;
	Library::Gamma9::Add_Build_Counts(&house, order);
	Check("gamma8: one each", order.Count == 3);

	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Library::Read_Techno_Type(&barracks, &rules);
	Library::Read_Techno_Type(&lab, &rules);
	Library::Gamma9::Add_Build_Counts(&house, order);
	Check("gamma9 hard: three barracks", Count_Of(order, &barracks) == 3 && order.Count == 5);
	Check("gamma9: the yard stays first, the first barracks second", order.Items[0] == &yard
		&& order.Items[1] == &barracks);
	Check("gamma9: a count below 1 read as 1", Count_Of(order, &lab) == 1);

	DynamicVectorClass<BuildingTypeClass *> easy;
	easy.AddItem(&yard);
	easy.AddItem(&barracks);
	easy.AddItem(&lab);
	house.AIDifficulty = 2;
	Library::Gamma9::Add_Build_Counts(&house, easy);
	int const made = Count_Of(easy, &barracks);
	Check("gamma9 easy: one plus 0 to 2", made >= 1 && made <= 3 && easy.Items[1] == &barracks);
	Library::Clear();
}

void TestRepair()
{
	static HouseTypeClass country;
	HouseClass & player = *new HouseClass; // kept
	HouseClass & computer = *new HouseClass; // kept
	player.Type = &country;
	computer.Type = &country;
	player.IsHumanPlayer = true;
	computer.IsHumanPlayer = false;
	CCINIClass rules;
	rules.WriteString("General", "RepairStopOnInsufficientFunds", "no");

	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	Library::Read_General(&rules);
	Check("gamma8: the repair stops", !Library::Gamma9::Repair_Pauses(&player));
	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Check("gamma9 default: the repair stops", !Library::Gamma9::Repair_Pauses(&player));
	Library::Read_General(&rules);
	Check("gamma9 no: a human's pauses", Library::Gamma9::Repair_Pauses(&player));
	Check("gamma9 no: the computer's stops", !Library::Gamma9::Repair_Pauses(&computer));
	Library::Clear();
	Check("cleared: stops", !Library::Gamma9::Repair_Pauses(&player));
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestTimes();
	TestCounts();
	TestRepair();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
