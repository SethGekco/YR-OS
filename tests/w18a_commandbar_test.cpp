// The command bar's buttons from UIMD.INI (wave 18a, foundation pass):
// RulesClass::Read_AdvancedCommandBar on an INI built in memory, and the
// slot setter it calls (ShapeButtonClass::SetSlot). The bar's measures
// TabClass::SetCommandBarSlotCount reads are the test's rectangles: the
// bar's right end at X 600, a button 30 wide, the thumb ending at 50.
// Expected values by hand from the disassembly.
// VERIFIES 0x674650
// VERIFIES 0x6CFD20
#include "ini/cciniclass.h"
#include "rules/rulesclass.h"
#include "sidebar/sidebarclass.h"
#include "ui/shapebuttonclass.h"

#include <cstdio>
#include <initializer_list>
#include <utility>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void MarkSlots()
{
	for (int & slot : ShapeButtonClass::ButtonSlots) {
		slot = 7;
	}
}

// Slot `slot` for the indices listed, -1 for every other.
bool SlotsAre(std::initializer_list<std::pair<int, int>> given)
{
	for (int index = 0; index < ShapeButtonClass::SlotCount; ++index) {
		int expected = -1;
		for (auto const & pair : given) {
			if (pair.first == index) {
				expected = pair.second;
			}
		}
		if (ShapeButtonClass::ButtonSlots[index] != expected) {
			return false;
		}
	}
	return true;
}

} // namespace

int main()
{
	RulesClass rules;
	RectangleStruct thumb{10, 0, 40, 20};
	RectangleStruct button{0, 0, 30, 20};
	RectangleStruct end{600, 0, 0, 0};
	TabClass::unknown_B0FC60 = &thumb;
	TabClass::unknown_B0FC68 = &button;
	TabClass::unknown_B0FC6C = &end;

	// The setter: unchecked, the index's word.
	MarkSlots();
	ShapeButtonClass::SetSlot(3, 12);
	ShapeButtonClass::SetSlot(24, -5);
	Check("set slot", ShapeButtonClass::ButtonSlots[3] == 12 && ShapeButtonClass::ButtonSlots[24] == -5
		&& ShapeButtonClass::ButtonSlots[2] == 7);

	// No section: false, nothing changed.
	CCINIClass ini;
	MarkSlots();
	TabClass::CommandBarSlotCount = 99;
	Check("no section: false", !rules.Read_AdvancedCommandBar(&ini, false));
	Check("no section: the slots kept", ShapeButtonClass::ButtonSlots[0] == 7 && ShapeButtonClass::ButtonSlots[24] == 7);

	// The section without ButtonList: true, every slot emptied, the count
	// kept.
	ini.WriteString("AdvancedCommandBar", "Other", "x");
	Check("no list: true", rules.Read_AdvancedCommandBar(&ini, false));
	Check("no list: all 25 slots emptied, the count kept", SlotsAre({}) && TabClass::CommandBarSlotCount == 99);

	// A list: each command button takes the next slot; a name that is not
	// one leaves its slot empty; a repeated name takes its later slot.
	ini.WriteString("AdvancedCommandBar", "ButtonList", "Team01,Bogus,Stop,PlanningMode,Team01");
	MarkSlots();
	Check("list: true", rules.Read_AdvancedCommandBar(&ini, false));
	Check("list: Team01 in 4, Stop in 2, PlanningMode in 3, the rest empty", SlotsAre({{0, 4}, {8, 2}, {9, 3}}));
	Check("list: five slots, the bar placed", TabClass::CommandBarSlotCount == 5 && TabClass::CommandBarStartX == 450);

	// Empty pieces are passed over by strtok (no slot for them).
	ini.WriteString("AdvancedCommandBar", "ButtonList", ",Stop,,Cheer,");
	Check("empty pieces: true", rules.Read_AdvancedCommandBar(&ini, false));
	Check("empty pieces: Stop 0, Cheer 1, two slots", SlotsAre({{8, 0}, {10, 1}})
		&& TabClass::CommandBarSlotCount == 2 && TabClass::CommandBarStartX == 540);

	// The bar not left of the thumb's end (10 + 40).
	ini.WriteString("AdvancedCommandBar", "ButtonList",
		"Team01,Team02,Team03,TypeSelect,Deploy,AttackMove,Guard,Beacon,Stop,PlanningMode,Cheer,A,B,C,D,E,F,G,H,I,J");
	Check("many: true", rules.Read_AdvancedCommandBar(&ini, false));
	Check("many: 21 slots, the bar stopped at the thumb", TabClass::CommandBarSlotCount == 21
		&& TabClass::CommandBarStartX == 50 && ShapeButtonClass::ButtonSlots[10] == 10);

	// Multiplayer: its own section, false without it.
	MarkSlots();
	Check("multiplayer, no section: false", !rules.Read_AdvancedCommandBar(&ini, true));
	Check("multiplayer, no section: the slots kept", ShapeButtonClass::ButtonSlots[0] == 7);
	ini.WriteString("MultiplayerAdvancedCommandBar", "ButtonList", "Beacon");
	Check("multiplayer: true", rules.Read_AdvancedCommandBar(&ini, true));
	Check("multiplayer: its list", SlotsAre({{7, 0}}) && TabClass::CommandBarSlotCount == 1
		&& TabClass::CommandBarStartX == 570);

	TabClass::unknown_B0FC60 = nullptr;
	TabClass::unknown_B0FC68 = nullptr;
	TabClass::unknown_B0FC6C = nullptr;
	TabClass::CommandBarSlotCount = 0;
	TabClass::CommandBarStartX = 0;
	for (int & slot : ShapeButtonClass::ButtonSlots) {
		slot = 0;
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
