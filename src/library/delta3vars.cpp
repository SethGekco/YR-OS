// Library Delta 3 (Phobos 0.3), batch d-9b: numeric, unlimited trigger
// variables (AI-Scripting-and-Mapping: "Both Global Variables and Local
// Variables are now unlimited"; script actions 18000 to 18071, trigger
// actions 501 to 504, events 500 to 535) and trigger action 500, Save
// Game; actions 505 and 506 and event 600 are delta3triggers.cpp's.
// delta3.h tells the hooks.
//
// A variable's value is a whole number (int). gamemd's 50 global and 100
// local set-or-clear flags stay where they are and keep a value's truth
// (not zero), so gamemd's own readers (the saved game, the campaign's
// carried globals, the next-scenario choice) see what they always saw; the
// numbers live in a side table. A variable exists when it is one of
// gamemd's (globals 0 to 49, locals 0 to 99) or [VariableNames] lists it
// (any index from 0; all the keys are read, not only the first 50 / 100).
// The names of those past gamemd's flags are kept too (Visit_Variables,
// for Delta 4's Save Variables).

#include "library/delta3.h"
#include "library/library.h"

#include "game/globals.h"
#include "ini/iniclass.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "team/scripttypeclass.h"
#include "team/teamclass.h"
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"
#include "trigger/teventclass.h"

#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>

namespace Library {
namespace Delta3 {

namespace {

// [0] the locals, [1] the globals: the numbers of the variables that have
// one (an in-range variable without an entry is gamemd's flag, 0 or 1).
std::map<int, int> values[2];
// [0] the locals, [1] the globals: the [VariableNames] names of variables
// past gamemd's flags (gamemd's own keep theirs in ScenarioVariable).
std::map<int, std::string> names[2];

// Action 500's save, made after the frame's logic (Pending_Save).
bool savePending = false;
std::string saveLabel;

int Stock_Count(bool global)
{
	return global ? ScenarioClass::GlobalVariableCount : ScenarioClass::LocalVariableCount;
}

ScenarioVariable * Stock(int index, bool global)
{
	ScenarioClass * const scenario = ScenarioClass::Instance;
	if (scenario == nullptr || index < 0 || index >= Stock_Count(global)) {
		return nullptr;
	}
	return global ? &scenario->GlobalVariables[index] : &scenario->LocalVariables[index];
}

bool Value_Of(int index, bool global, int * value)
{
	auto const found = values[global].find(index);
	if (found != values[global].end()) {
		*value = found->second;
		return true;
	}
	if (ScenarioVariable const * const stock = Stock(index, global)) {
		*value = stock->Value ? 1 : 0;
		return true;
	}
	return false;
}

// The variable takes `value`: its flag too, and a change is told to the
// tags as gamemd tells a flag's. False when there is no such variable.
bool Assign(int index, bool global, int value)
{
	int before = 0;
	if (!Value_Of(index, global, &before)) {
		return false;
	}
	values[global][index] = value;
	if (ScenarioVariable * const stock = Stock(index, global)) {
		stock->Value = value != 0;
	}
	if (before != value) {
		if (ScenarioClass::Instance != nullptr) {
			ScenarioClass::Instance->VariablesChanged = true;
		}
		if (global) {
			TagClass::NotifyGlobalChanged(index);
		} else {
			TagClass::NotifyLocalChanged(index);
		}
	}
	return true;
}

// The operations of action 501 and the script actions (0 to 11). Modelled:
// sums and products wrap; a division or remainder by 0 leaves the value; a
// shift takes its count's low five bits (as the processor does).
int Operate(int value, int operation, int number)
{
	unsigned const a = static_cast<unsigned>(value);
	unsigned const b = static_cast<unsigned>(number);
	switch (operation) {
	case 0:
		return number;
	case 1:
		return static_cast<int>(a + b);
	case 2:
		return static_cast<int>(a - b);
	case 3:
		return static_cast<int>(a * b);
	case 4:
		if (number == 0) {
			return value;
		}
		return number == -1 ? static_cast<int>(0u - a) : value / number;
	case 5:
		if (number == 0) {
			return value;
		}
		return number == -1 ? 0 : value % number;
	case 6:
		return static_cast<int>(a << (b & 31u));
	case 7:
		return value >> (b & 31u);
	case 8:
		return static_cast<int>(~a);
	case 9:
		return static_cast<int>(a ^ b);
	case 10:
		return static_cast<int>(a | b);
	case 11:
		return static_cast<int>(a & b);
	default:
		return value;
	}
}

void Apply(int index, bool global, int operation, int number)
{
	int value = 0;
	if (Value_Of(index, global, &value)) {
		Assign(index, global, Operate(value, operation, number));
	}
}

bool Compare(int value, int operation, int number)
{
	switch (operation) {
	case 0:
		return value > number;
	case 1:
		return value < number;
	case 2:
		return value == number;
	case 3:
		return value >= number;
	case 4:
		return value <= number;
	default:
		return (value & number) != 0;
	}
}

void Print(int value)
{
	char line[16];
	std::snprintf(line, sizeof line, "%d", value);
	WideChar text[16] = {};
	for (int i = 0; line[i] != '\0'; ++i) {
		text[i] = static_cast<WideChar>(line[i]);
	}
	Show_Message(text);
}

} // namespace

void Read_Variable_Names(INIClass * ini, bool global)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	std::map<int, int> & table = values[global];
	if (!global) {
		// A map's locals start again (gamemd keeps an unlisted in-range
		// flag from before; so does its entry here, absent).
		table.clear();
		names[0].clear();
	}
	char const * const section = "VariableNames";
	int const count = ini->GetKeyCount(section);
	for (int i = 0; i < count; ++i) {
		char const * const key = ini->GetKeyName(section, i);
		if (key == nullptr) {
			continue;
		}
		int const index = std::atoi(key);
		if (index < 0) {
			continue;
		}
		if (index >= Stock_Count(global)) {
			// The name, up to a comma.
			char named[0x80] = {};
			ini->ReadString(section, key, "", named, sizeof named);
			char * const cut = std::strchr(named, ',');
			if (cut != nullptr) {
				*cut = '\0';
			}
			names[global][index] = named;
		}
		if (global) {
			// The rules give a name only; the value is kept (the campaign's
			// carried globals may be in already).
			int value = 0;
			Value_Of(index, true, &value);
			table.emplace(index, value);
			continue;
		}
		// "<name>,<first value>": the number after the comma (0 without).
		char text[0x80] = {};
		ini->ReadString(section, key, "", text, sizeof text);
		char const * const comma = std::strchr(text, ',');
		int const value = comma != nullptr ? std::atoi(comma + 1) : 0;
		table[index] = value;
		if (ScenarioVariable * const stock = Stock(index, false)) {
			stock->Value = value != 0;
		}
	}
}

void Clear_Variables(bool locals)
{
	values[1].clear();
	if (locals) {
		values[0].clear();
	}
}

int Variable_Get(int index, bool global, bool * value)
{
	if (!In_Series()) {
		return -1;
	}
	int number = 0;
	if (!Value_Of(index, global, &number)) {
		return 0;
	}
	*value = number != 0;
	return 1;
}

int Variable_Set(int index, bool global, bool value)
{
	if (!In_Series()) {
		return -1;
	}
	int before = 0;
	if (!Value_Of(index, global, &before)) {
		return 0;
	}
	Assign(index, global, value ? 1 : 0);
	return before != 0 ? 1 : 0;
}

bool Variable(int index, bool global, int * value)
{
	return In_Series() && Value_Of(index, global, value);
}

bool Set_Variable(int index, bool global, int value)
{
	return In_Series() && Assign(index, global, value);
}

unsigned Event_Attach(int kind)
{
	if (!In_Series()) {
		return 0u;
	}
	if (kind == 600) {
		return 2u; // the attached object's
	}
	return kind >= 500 && kind <= 535 ? 0x10u : 0u;
}

int Event_Occured(TEventClass const * event, int raised)
{
	if (!In_Series() || event == nullptr) {
		return -1;
	}
	if (event->EventKind == 600) {
		// Only its own raise (Raise_Shield_Broken, delta3triggers.cpp).
		return raised == 600 ? 1 : 0;
	}
	if (event->EventKind < 500 || event->EventKind > 535) {
		return -1;
	}
	int const step = event->EventKind - 500;
	int const group = step / 6; // number, local, global; each for a local then a global
	bool const global = (group & 1) != 0;
	int value = 0;
	if (!Value_Of(event->Value, global, &value)) {
		return 0;
	}
	int number = std::atoi(event->String);
	if (group >= 2 && !Value_Of(number, group >= 4, &number)) {
		return 0;
	}
	return Compare(value, step % 6, number) ? 1 : 0;
}

int Trigger_Action(TActionClass const * action)
{
	if (!In_Series() || action == nullptr) {
		return -1;
	}
	switch (action->ActionKind) {
	case 500:
		// 500,4,<CSF label>,0,0,0,0,A: the first asked in a frame.
		if (!savePending) {
			savePending = true;
			saveLabel = action->Text;
		}
		return 1;
	case 501:
		// 501,0,<variable>,<operation>,<number>,<global>,0,A
		Apply(action->Value, action->Param5 != 0, action->Param3, action->Param4);
		return 1;
	case 502: {
		// 502,0,<variable>,<min>,<max>,<global>,0,A
		int dummy = 0;
		if (ScenarioClass::Instance != nullptr && Value_Of(action->Value, action->Param5 != 0, &dummy)) {
			int const number = ScenarioClass::Instance->Random.RandomRanged(action->Param3, action->Param4);
			Assign(action->Value, action->Param5 != 0, number);
		}
		return 1;
	}
	case 503: {
		// 503,0,<variable>,<global>,0,0,0,A (the editor's layout).
		int value = 0;
		if (Value_Of(action->Value, action->Param3 != 0, &value)) {
			Print(value);
		}
		return 1;
	}
	case 504: {
		// 504,0,<variable>,<operation>,<other>,<global>,<other global>,A
		int number = 0;
		if (Value_Of(action->Param4, action->Param6 != 0, &number)) {
			Apply(action->Value, action->Param5 != 0, action->Param3, number);
		}
		return 1;
	}
	default:
		// 505 and 506 (delta3triggers.cpp).
		return Super_Action(action);
	}
}

bool Variable_Script(TeamClass * team, ScriptActionNode const & node)
{
	if (!In_Series() || team == nullptr || node.Action < 18000 || node.Action > 18071) {
		return false;
	}
	int const step = node.Action - 18000;
	int const group = step / 12; // number, local, global; each for a local then a global
	bool const global = (group & 1) != 0;
	unsigned const argument = static_cast<unsigned>(node.Argument);
	int const index = static_cast<int>(argument & 0xFFFFu);
	int const high = static_cast<int>(argument >> 16);
	int number = static_cast<short>(high); // a number: 16 bits, signed
	bool known = true;
	if (group >= 2) {
		known = Value_Of(high, group >= 4, &number); // a variable: its index
	}
	if (known) {
		Apply(index, global, step % 12, number);
	}
	team->StepCompleted = true;
	return true;
}

void Pending_Save()
{
	if (!savePending) {
		return;
	}
	savePending = false;
	if (In_Series()) {
		Trigger_Save(saveLabel.c_str());
	}
}

void Visit_Variables(bool global, void (*visit)(char const * name, int value, void * context), void * context)
{
	if (visit == nullptr) {
		return;
	}
	int const stock = Stock_Count(global);
	for (int index = 0; index < stock; ++index) {
		ScenarioVariable const * const flag = Stock(index, global);
		if (flag == nullptr || flag->Name[0] == '\0') {
			continue;
		}
		char name[sizeof(flag->Name) + 1];
		std::memcpy(name, flag->Name, sizeof(flag->Name));
		name[sizeof(flag->Name)] = '\0';
		int value = 0;
		Value_Of(index, global, &value);
		visit(name, value, context);
	}
	for (auto const & entry : names[global]) {
		int value = 0;
		if (entry.first < stock || entry.second.empty() || !Value_Of(entry.first, global, &value)) {
			continue;
		}
		visit(entry.second.c_str(), value, context);
	}
}

void Reset_Variables()
{
	values[0].clear();
	values[1].clear();
	names[0].clear();
	names[1].clear();
	savePending = false;
	saveLabel.clear();
}

} // namespace Delta3
} // namespace Library
