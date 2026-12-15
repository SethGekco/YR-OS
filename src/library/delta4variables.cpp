// Library Delta 4 (Phobos 0.4): saving the scenario's variables to files
// (docs/LIBRARIES.md "Delta 4"); delta4.h.
//
// The "Save Variables" hotkey (Interface; TXT_SAVE_VARIABLES,
// TXT_SAVE_VARIABLES_DESC; only with [GlobalControls] DebugKeysEnabled=,
// Delta 2's test) and, with [General] SaveVariablesOnScenarioEnd=yes (no),
// the scenario's end (Do_Win, Do_Lose: Scenario_Ended) write the local
// variables named to locals.ini and the global ones to globals.ini, each
// as Name=value (0 or 1) in a section named after the scenario's file in
// capitals ([MYCAMPAIGN.MAP]). A file that is there is read first and
// written back with all its sections; one that is not is made. Modelled:
// the section's other keys are kept too; a variable without a name is not
// written.

#include "library/delta4.h"

#include "file/rawfileclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/delta2.h"
#include "library/library.h"
#include "scenario/scenarioclass.h"

#include <cctype>
#include <cstring>

namespace Library {
namespace Delta4 {

extern void (*Variables_Saver)();

namespace {

bool saveOnEnd = false; // [General] SaveVariablesOnScenarioEnd=

void Save_To_File(char const * name, bool locals)
{
	CCINIClass ini;
	RawFileClass file(name);
	if (file.Exists(false)) {
		ini.ReadCCFile(&file, false, true);
	}
	Fill_Variables(&ini, locals);
	RawFileClass out(name);
	ini.WriteCCFile(&out, false);
}

void Save_To_Files()
{
	Save_To_File("locals.ini", true);
	Save_To_File("globals.ini", false);
}

void Run_Save_Variables()
{
	if (!In_Series() || !Delta2::Debug_Keys_Enabled()) {
		return;
	}
	Variables_Saver();
}

} // namespace

// Where the variables go (a test may watch it).
void (*Variables_Saver)() = &Save_To_Files;

void Variables_Section(char * section, unsigned size)
{
	if (section == nullptr || size == 0) {
		return;
	}
	section[0] = '\0';
	ScenarioClass const * const scenario = ScenarioClass::Instance;
	if (scenario == nullptr) {
		return;
	}
	unsigned n = 0;
	for (; n + 1 < size && scenario->FileName[n] != '\0'; ++n) {
		section[n] = static_cast<char>(std::toupper(static_cast<unsigned char>(scenario->FileName[n])));
	}
	section[n] = '\0';
}

void Fill_Variables(CCINIClass * ini, bool locals)
{
	ScenarioClass const * const scenario = ScenarioClass::Instance;
	if (ini == nullptr || scenario == nullptr) {
		return;
	}
	char section[0x104];
	Variables_Section(section, sizeof(section));
	if (section[0] == '\0') {
		return;
	}
	ScenarioVariable const * const list = locals ? scenario->LocalVariables : scenario->GlobalVariables;
	int const count = locals ? ScenarioClass::LocalVariableCount : ScenarioClass::GlobalVariableCount;
	for (int i = 0; i < count; ++i) {
		if (list[i].Name[0] == '\0') {
			continue;
		}
		char name[sizeof(list[i].Name) + 1];
		std::memcpy(name, list[i].Name, sizeof(list[i].Name));
		name[sizeof(list[i].Name)] = '\0';
		ini->WriteInteger(section, name, list[i].Value ? 1 : 0, 0);
	}
}

void Read_Variable_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	saveOnEnd = ini->ReadBool("General", "SaveVariablesOnScenarioEnd", saveOnEnd);
}

void Scenario_Ended()
{
	if (!In_Series() || !saveOnEnd) {
		return;
	}
	Variables_Saver();
}

void Add_Variable_Commands()
{
	if (!In_Series()) {
		return;
	}
	Delta2::Add_Command("SaveVariables", "TXT_SAVE_VARIABLES", u"Save Variables", "TXT_SAVE_VARIABLES_DESC",
		u"Saves the local and global variables to locals.ini and globals.ini.", Run_Save_Variables);
}

void Reset_Variables()
{
	saveOnEnd = false;
}

} // namespace Delta4
} // namespace Library
