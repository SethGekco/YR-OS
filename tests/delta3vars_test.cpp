// Library Delta 3 (Phobos 0.3), batch d-9b: numeric, unlimited trigger
// variables (src/library/delta3vars.cpp) through gamemd's own doors
// (ScenarioClass's get, set and name readers, TActionClass::Execute,
// TEventClass::HasOccured and GetAttachType), the script actions 18000 to
// 18071 and trigger action 500's save. Clear_Scenario's, Load's, the
// script step's and the main loop's hooks are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"
#include "w15a_ownedfont.h"

#include "bitfont/bitfont.h"
#include "ini/cciniclass.h"
#include "library/delta3.h"
#include "library/library.h"
#include "messagelist/messagelistclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "team/scripttypeclass.h"
#include "team/teamclass.h"
#include "text/stringtable.h"
#include "trigger/tactionclass.h"
#include "trigger/teventclass.h"
#include "ui/textlabelclass.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace W12n;

namespace Library {
namespace Delta3 {
extern bool (*Quick_Save)(char const *, WideChar const *);
}
} // namespace Library

namespace {

void Choose(Library::Id id)
{
	Library::Clear();
	Library::Select(id);
}

int saves = 0;
std::u16string savedDescription;

bool Record(char const *, WideChar const * description)
{
	++saves;
	savedDescription = reinterpret_cast<char16_t const *>(description);
	return true;
}

bool Said(MessageListClass const & list, char16_t const * text)
{
	for (TextLabelClass const * line = list.MessageList; line != nullptr;
		 line = static_cast<TextLabelClass const *>(line->GetNext())) {
		if (line->Text != nullptr && std::u16string(reinterpret_cast<char16_t const *>(line->Text)) == text) {
			return true;
		}
	}
	return false;
}

int Value(int index, bool global)
{
	int value = -12345;
	Library::Delta3::Variable(index, global, &value);
	return value;
}

bool Run(TActionClass & action, int kind, int value, int p3, int p4, int p5, int p6 = 0)
{
	action.ActionKind = kind;
	action.Value = value;
	action.Param3 = p3;
	action.Param4 = p4;
	action.Param5 = p5;
	action.Param6 = p6;
	return action.Execute(nullptr, nullptr, nullptr, CellStruct{0, 0});
}

bool Occurs(int kind, int variable, char const * argument)
{
	TEventClass event;
	event.EventKind = kind;
	event.Value = variable;
	std::strncpy(event.String, argument, sizeof event.String - 1);
	bool persistent = false;
	return event.HasOccured(-1, nullptr, nullptr, nullptr, &persistent, nullptr);
}

bool Script(TeamClass & team, int action, int variable, int high)
{
	ScriptActionNode node{};
	node.Action = action;
	node.Argument = static_cast<int>((static_cast<unsigned>(high) << 16) | (static_cast<unsigned>(variable) & 0xFFFFu));
	team.StepCompleted = false;
	return Library::Delta3::Script_Step(&team, node, true) && team.StepCompleted;
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	ScenarioClass & scenario = *ScenarioClass::Instance;
	for (ScenarioVariable & variable : scenario.GlobalVariables) {
		variable = ScenarioVariable{};
	}
	for (ScenarioVariable & variable : scenario.LocalVariables) {
		variable = ScenarioVariable{};
	}

	CCINIClass rules;
	rules.WriteString("VariableNames", "0", "First");
	rules.WriteString("VariableNames", "70", "Far global");
	CCINIClass map;
	map.WriteString("VariableNames", "1", "Local one,5");
	map.WriteString("VariableNames", "150", "Far local,-3");
	map.WriteString("VariableNames", "2", "Plain");

	// Delta 2: gamemd's variables.
	Choose(Library::Id::Delta2);
	scenario.ReadGlobalVariableNames(rules);
	scenario.ReadVariableNames(map);
	bool flag = false;
	Check("Delta2: no global 70", !scenario.GetGlobalVariable(70, &flag));
	Check("Delta2: local 1 set", scenario.GetLocalVariable(1, &flag) && flag);
	Check("Delta2: 501 not taken", Run(*new TActionClass, 501, 1, 0, 9, 0) && Value(1, false) == -12345);
	Check("Delta2: no attach", (TEventClass::GetAttachType(500) & 0x10) == 0);

	// Delta 3: the names, every key.
	Choose(Library::Id::Delta3);
	scenario.ReadGlobalVariableNames(rules);
	scenario.ReadVariableNames(map);
	Check("global 70 named: there, clear", scenario.GetGlobalVariable(70, &flag) && !flag && Value(70, true) == 0);
	Check("global 80: none", !scenario.GetGlobalVariable(80, &flag) && !scenario.SetGlobalVariable(80, true)
		&& Value(80, true) == -12345);
	Check("global 49: gamemd's", scenario.GetGlobalVariable(49, &flag) && !flag);
	Check("local 1: five", Value(1, false) == 5 && scenario.LocalVariables[1].Value);
	Check("local 150: minus three, set", Value(150, false) == -3 && scenario.GetLocalVariable(150, &flag) && flag);
	Check("local 2: no value given, 0", Value(2, false) == 0);

	// gamemd's set and clear: 1 and 0, answering the truth before.
	scenario.VariablesChanged = false;
	Check("set 70: was clear", !scenario.SetGlobalVariable(70, true) && Value(70, true) == 1);
	Check("changed", scenario.VariablesChanged);
	Check("clear local 1: was set", scenario.SetLocalVariable(1, false) && Value(1, false) == 0
		&& !scenario.LocalVariables[1].Value);
	Check("set global 3 (gamemd's)", !scenario.SetGlobalVariable(3, true) && scenario.GlobalVariables[3].Value
		&& Value(3, true) == 1);

	// 501: the operations on a global.
	TActionClass & action = *new TActionClass; // kept
	struct Case {
		int Operation;
		int Number;
		int Expected;
	};
	Case const cases[] = {
		{0, 12, 12}, {1, 5, 17}, {2, 20, -3}, {3, -4, 12}, {4, 5, 2}, {4, 0, 2}, {0, 7, 7}, {5, 4, 3},
		{5, 0, 3}, {6, 33, 6}, {7, 1, 3}, {8, 0, -4}, {9, 6, -6}, {10, 1, -5}, {11, 0xFF, 0xFB}, {12, 9, 0xFB},
	};
	for (Case const & test : cases) {
		Run(action, 501, 70, test.Operation, test.Number, 1);
		char what[64];
		std::snprintf(what, sizeof what, "501 operation %d with %d", test.Operation, test.Number);
		CheckIs(what, Value(70, true), test.Expected);
	}
	Run(action, 501, 70, 0, 0x7FFFFFFF, 1);
	Run(action, 501, 70, 1, 1, 1);
	CheckIs("a sum wraps", Value(70, true), static_cast<long long>(-0x7FFFFFFF - 1));
	Run(action, 501, 70, 4, -1, 1);
	CheckIs("the lowest over -1 wraps", Value(70, true), static_cast<long long>(-0x7FFFFFFF - 1));
	Check("501 on no variable: taken, nothing", Run(action, 501, 80, 0, 4, 1) && Value(80, true) == -12345);
	Run(action, 501, 150, 1, 10, 0);
	CheckIs("501 on a local", Value(150, false), 7);

	// 502: a number from min to max.
	Run(action, 502, 2, 3, 3, 0);
	CheckIs("502 from 3 to 3", Value(2, false), 3);
	bool within = true;
	for (int i = 0; i < 50; ++i) {
		Run(action, 502, 2, 1, 6, 0);
		within = within && Value(2, false) >= 1 && Value(2, false) <= 6;
	}
	Check("502 from 1 to 6", within);

	// 504: with another variable's value.
	Run(action, 501, 0, 0, 4, 1);  // global 0 = 4
	Run(action, 504, 150, 3, 0, 0, 1); // local 150 *= global 0
	CheckIs("504 local by a global", Value(150, false), 28);
	Run(action, 504, 0, 1, 150, 1, 0); // global 0 += local 150
	CheckIs("504 global by a local", Value(0, true), 32);
	Run(action, 504, 0, 0, 999, 1, 0);
	CheckIs("504 by no variable: kept", Value(0, true), 32);
	// Phobos 0.5-alpha3's fix of operation 8: ~ of the variable itself,
	// not the other's value.
	Run(action, 501, 3, 0, 5, 0); // local 3 = 5
	Run(action, 504, 3, 8, 150, 0, 0); // local 3 = ~local 3
	CheckIs("504 operation 8: ~ of its own value", Value(3, false), -6);

	// 503: the value in the message list.
	static std::vector<unsigned short> symbols(0x10000, 1);
	static unsigned char bitmaps[32] = {4};
	static BitFont::InternalData data{};
	data.SymbolDataSize = 1;
	data.SymbolTable = symbols.data();
	data.Bitmaps = bitmaps;
	static BitFont font;
	W15aFont::Own(font, data, sizeof bitmaps);
	font.DefaultGlyph = nullptr;
	font.LineHeight = 10;
	font.TabWidth = 8;
	font.CharSpacing = 1;
	BitFont * const savedFont = BitFont::Instance;
	BitFont::Instance = &font;
	static CSFLabel noLabel{};
	CSFLabel * const savedLabels = StringTable::Labels;
	int const savedCount = StringTable::LabelCount;
	StringTable::Labels = &noLabel;
	StringTable::LabelCount = 0;
	MessageListClass & list = MessageListClass::Instance;
	list.Init(10, 20, 6, 100, 0, 5, 5, 0, 0, 0, 400);
	Run(action, 503, 150, 0, 0, 0);
	Check("503 printed the local", Said(list, u"28"));
	Run(action, 503, 0, 1, 0, 0);
	Check("503 printed the global", Said(list, u"32"));

	// The events, through HasOccured.
	Check("attach: the logic's", (TEventClass::GetAttachType(500) & 0x10) != 0
		&& (TEventClass::GetAttachType(535) & 0x10) != 0 && (TEventClass::GetAttachType(536) & 0x10) == 0);
	Check("500 local 150 > 27", Occurs(500, 150, "27") && !Occurs(500, 150, "28"));
	Check("501 local 150 < 29", Occurs(501, 150, "29") && !Occurs(501, 150, "28"));
	Check("502 local 150 = 28", Occurs(502, 150, "28") && !Occurs(502, 150, "27"));
	Check("503 and 504", Occurs(503, 150, "28") && Occurs(504, 150, "28") && !Occurs(503, 150, "29"));
	Check("505 local 150 & 4", Occurs(505, 150, "4") && !Occurs(505, 150, "3"));
	Check("508 global 0 = 32", Occurs(508, 0, "32") && !Occurs(502, 0, "32"));
	Check("no such variable: false", !Occurs(502, 999, "0") && !Occurs(508, 80, "0"));
	Run(action, 501, 2, 0, 28, 0); // local 2 = 28
	Check("514 local 150 = local 2", Occurs(514, 150, "2"));
	Check("520 global 0 = local 2: no", !Occurs(520, 0, "2"));
	Check("530 global 0 >= global 0", Occurs(533, 0, "0"));
	Check("526 local 150 = global 0: no", !Occurs(526, 150, "0") && Occurs(525, 150, "0"));
	Check("512 with no other: false", !Occurs(514, 150, "999"));
	// Phobos 0.5-alpha3's fix of events 512 to 535 not following the
	// second variable: here they are asked every frame (the logic's), of
	// both values as they are.
	Run(action, 501, 2, 0, 29, 0); // local 2 = 29
	Check("514 follows the second variable's change", !Occurs(514, 150, "2") && Occurs(513, 150, "2"));
	Run(action, 501, 2, 0, 28, 0); // local 2 = 28 again

	// Script actions.
	TeamClass & team = *new TeamClass; // kept
	Check("18000: local 4 = 9 (0.5-alpha3's fix: it sets)", Script(team, 18000, 4, 9) && Value(4, false) == 9);
	Check("18001: local 1 += 3", Script(team, 18001, 1, 3) && Value(1, false) == 3);
	Check("18012: global 70 = -2 (signed)", Script(team, 18012, 70, -2) && Value(70, true) == -2);
	Check("18024: local 1 = local 150", Script(team, 18024, 1, 150) && Value(1, false) == 28);
	Check("18037: global 70 += local 2", Script(team, 18037, 70, 2) && Value(70, true) == 26);
	Check("18048: local 2 = global 0", Script(team, 18048, 2, 0) && Value(2, false) == 32);
	Check("18071: global 0 &= global 70", Script(team, 18071, 0, 70) && Value(0, true) == 0);
	Check("18000 on no variable: the step ends", Script(team, 18000, 999, 1) && Value(999, false) == -12345);
	Check("18072: not a variable action", !Script(team, 18072, 1, 1));

	// 500: the save, after the frame's logic, once.
	auto const savedSeam = Library::Delta3::Quick_Save;
	Library::Delta3::Quick_Save = &Record;
	int const savedMode = SessionClass::Instance.GameMode;
	WideChar savedTitle[0x2D];
	std::memcpy(savedTitle, scenario.Name, sizeof savedTitle);
	std::u16string const title(u"Esther's Money");
	std::memset(scenario.Name, 0, sizeof savedTitle);
	std::memcpy(scenario.Name, title.c_str(), title.size() * 2);
	SessionClass::Instance.GameMode = 0;
	TActionClass & save = *new TActionClass; // kept
	save.ActionKind = 500;
	std::strcpy(save.Text, "D3VSTOLEN");
	Check("500 taken", save.Execute(nullptr, nullptr, nullptr, CellStruct{0, 0}) && saves == 0);
	save.Execute(nullptr, nullptr, nullptr, CellStruct{0, 0});
	Library::Delta3::Pending_Save();
	Check("saved once, after", saves == 1 && savedDescription == u"Esther's Money - D3VSTOLEN");
	Library::Delta3::Pending_Save();
	Check("not again", saves == 1);
	SessionClass::Instance.GameMode = 3;
	save.Execute(nullptr, nullptr, nullptr, CellStruct{0, 0});
	Library::Delta3::Pending_Save();
	Check("multiplayer: none", saves == 1);
	std::memcpy(scenario.Name, savedTitle, sizeof savedTitle);
	SessionClass::Instance.GameMode = savedMode;
	Library::Delta3::Quick_Save = savedSeam;
	list.Init(10, 20, 6, 100, 0, 5, 5, 0, 0, 0, 400);
	StringTable::Labels = savedLabels;
	StringTable::LabelCount = savedCount;
	BitFont::Instance = savedFont;

	// A load: the flags are the values; the listed ones past gamemd's go.
	Library::Delta3::Clear_Variables(true);
	Check("after a load: global 70 none", Value(70, true) == -12345);
	Check("after a load: local 1 its flag", Value(1, false) == 1);
	Check("after a load: global 3 its flag", Value(3, true) == 1);

	Library::Clear();
	Check("cleared: gamemd's again", !scenario.GetGlobalVariable(70, &flag) && Value(1, false) == -12345);

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
