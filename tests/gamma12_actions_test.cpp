// Library Gamma 12 (Ares 3.0), the thirteenth batch: trigger actions 147
// to 149, team scripts 66 to 70 and [TechnoType] Convert.Script=, as the
// library reads and answers them (the EVA voice Gamma 4 then answers, the
// group set, the holds the scripts set and end, the script types of the
// member's kind), and the fourteenth's mission after hijacking and
// single-team skirmish. The driver's taking (Gamma 2's Remove_Driver), the
// vehicles sent for (FootClass::Mission_Capture) and the conversion are
// checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "game/globals.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma10.h"
#include "library/gamma12.h"
#include "library/gamma4.h"
#include "library/library.h"
#include "team/scripttypeclass.h"
#include "team/teamclass.h"
#include "trigger/tactionclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

void TestActions()
{
	UnitTypeClass & truck = *new UnitTypeClass("G12ATRUCK");     // kept
	UnitTypeClass & loaded = *new UnitTypeClass("G12ALOADED");   // kept
	InfantryTypeClass & man = *new InfantryTypeClass("G12AMAN"); // kept
	HouseClass house;
	FakeUnit a;
	FakeUnit b;
	a.Type = &truck;
	b.Type = &loaded;
	a.Owner = &house;
	b.Owner = &house;
	a.UniqueID = 0x1A1;
	b.UniqueID = 0x1A2;
	TeamClass team;
	team.Owner = &house;
	team.FirstUnit = &a;
	a.NextTeamMember = &b;
	b.NextTeamMember = nullptr;

	CCINIClass ini;
	ini.WriteString("G12ATRUCK", "Convert.Script", "G12ALOADED");
	ini.WriteString("G12ALOADED", "Convert.Script", "G12AMAN"); // another kind
	ini.WriteString("G12AMAN", "Convert.Script", "none");

	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	Library::Read_Techno_Type(&truck, &ini);
	Check("gamma11: no script type", Library::Gamma12::Script_Type(&truck) == nullptr);
	CheckIs("gamma11: no voice", Library::Gamma12::Eva_Voice(), -3);
	ScriptActionNode node{};
	node.Action = 69;
	node.Argument = 50;
	Check("gamma11: script 69 not ours", !Library::Gamma12::Script_Step(&team, node));

	Library::Clear();
	Library::Select(Library::Id::Gamma12);
	Library::Read_Techno_Type(&truck, &ini);
	Library::Read_Techno_Type(&loaded, &ini);
	Library::Read_Techno_Type(&man, &ini);
	Check("the script type", Library::Gamma12::Script_Type(&truck) == &loaded);
	Check("another kind: none", Library::Gamma12::Script_Type(&loaded) == nullptr);
	Check("none: none", Library::Gamma12::Script_Type(&man) == nullptr);

	// 148: the voice from then on.
	TActionClass action;
	action.ActionKind = 148;
	action.Value = 4;
	CheckIs("148 taken", Library::Gamma12::Trigger_Action(&action, nullptr, nullptr), 1);
	CheckIs("the voice", Library::Gamma12::Eva_Voice(), 4);
	CheckIs("Gamma 4 answers it", Library::Gamma4::Eva_Type(0), 4);
	action.Value = -1;
	Library::Gamma12::Trigger_Action(&action, nullptr, nullptr);
	CheckIs("-1: none", Library::Gamma4::Eva_Type(0), -2);
	action.Value = -5;
	CheckIs("below -1: nothing", Library::Gamma12::Trigger_Action(&action, nullptr, nullptr), 0);
	CheckIs("kept", Library::Gamma12::Eva_Voice(), -2);

	// 149: the object's group.
	action.ActionKind = 149;
	action.Value = 7;
	a.Group = -1;
	CheckIs("149 without an object", Library::Gamma12::Trigger_Action(&action, nullptr, nullptr), 0);
	CheckIs("149 taken", Library::Gamma12::Trigger_Action(&action, nullptr, &a), 1);
	CheckIs("the group", a.Group, 7);

	// 147: no trigger, no house; -1 with no Special house: nothing.
	action.ActionKind = 147;
	action.Value = 0x2325;
	CheckIs("147 without a trigger", Library::Gamma12::Trigger_Action(&action, nullptr, nullptr), 0);
	action.Value = -1;
	CheckIs("147 to no Special house", Library::Gamma12::Trigger_Action(&action, nullptr, nullptr), 0);
	action.ActionKind = 150;
	CheckIs("150 not ours", Library::Gamma12::Trigger_Action(&action, nullptr, nullptr), -1);

	// 69 and 70: the holds, and 0 ends them.
	Unsorted::CurrentFrame = 1000;
	node.Action = 69;
	node.Argument = 50;
	team.StepCompleted = false;
	Check("69 taken", Library::Gamma12::Script_Step(&team, node) && team.StepCompleted);
	Check("both held from cloaking", Library::Gamma10::Sonar_Holds(&a) && Library::Gamma10::Sonar_Holds(&b));
	Check("their weapons not", !Library::Gamma10::Weapons_Disabled(&a));
	node.Action = 70;
	node.Argument = 20;
	Library::Gamma12::Script_Step(&team, node);
	Check("weapons disabled", Library::Gamma10::Weapons_Disabled(&b));
	Unsorted::CurrentFrame = 1030;
	Check("20 frames over", !Library::Gamma10::Weapons_Disabled(&b) && Library::Gamma10::Sonar_Holds(&b));
	node.Action = 69;
	node.Argument = 0;
	Library::Gamma12::Script_Step(&team, node);
	Check("0 ends it", !Library::Gamma10::Sonar_Holds(&a) && !Library::Gamma10::Sonar_Holds(&b));
	node.Argument = 10;
	Library::Gamma12::Script_Step(&team, node);
	Check("set anew, not the longer", Library::Gamma10::Sonar_Holds(&a));
	Unsorted::CurrentFrame = 1041;
	Check("10 frames over", !Library::Gamma10::Sonar_Holds(&a));

	// 66 with no Special house and 67 with no soldier: done, nothing taken.
	node.Action = 66;
	team.StepCompleted = false;
	Check("66 taken", Library::Gamma12::Script_Step(&team, node) && team.StepCompleted);
	Check("still the house's", a.Owner == &house && b.Owner == &house);
	node.Action = 67;
	team.StepCompleted = false;
	Check("67 taken", Library::Gamma12::Script_Step(&team, node) && team.StepCompleted);
	Check("nobody left", team.FirstUnit == &a && a.NextTeamMember == &b);
	Check("not a taker", !Library::Gamma12::Taking_Vehicle(&a));
	node.Action = 71;
	Check("71 not ours", !Library::Gamma12::Script_Step(&team, node));

	// After hijacking: a computer's vehicle hunts; a single team allowed.
	Check("one team for all", Library::Gamma12::Single_Team());
	a.IsAlive = true;
	a.QueuedMission = Mission::None;
	Library::Gamma12::After_Taking(&a);
	Check("a computer's hunts", a.QueuedMission == Mission::Hunt);
	a.QueuedMission = Mission::None;

	Library::Clear();
	CheckIs("cleared", Library::Gamma12::Eva_Voice(), -3);
	Check("cleared: no single team", !Library::Gamma12::Single_Team());
	team.FirstUnit = nullptr;
	team.Owner = nullptr;
	a.NextTeamMember = nullptr;
	Unsorted::CurrentFrame = 0;
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestActions();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
