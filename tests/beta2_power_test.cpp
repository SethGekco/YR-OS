// Library Beta 2 (NPatch SE): toggle power (TogglePower.htm):
// [UISettings] UseTogglePower and NoRepairButToggle from the rules file
// itself, the "Toggle power" command, the power-off marker's buildings.

#include "w10a_world.h"

#include "buildingtype/buildingtypeclass.h"
#include "command/commandclass.h"
#include "display/displayclass.h"
#include "ini/cciniclass.h"
#include "library/beta2.h"
#include "library/library.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

// The commands Add_Commands made, taken off the list again.
int Added(int before)
{
	int const added = CommandClass::Array.Count - before;
	while (CommandClass::Array.Count > before) {
		delete CommandClass::Array.Items[CommandClass::Array.Count - 1];
		CommandClass::Array.RemoveItem(CommandClass::Array.Count - 1);
	}
	return added;
}

void TestCommands()
{
	CCINIClass * const savedRules = CCINIClass::INI_Rules;
	CCINIClass rules;
	CCINIClass::INI_Rules = &rules;
	int const before = CommandClass::Array.Count;

	Library::Clear();
	Library::Select(Library::Id::Beta2);
	Library::Beta2::Add_Commands();
	Check("beta2, not asked for: no command", Added(before) == 0 && !Library::Beta2::Use_Toggle_Power());

	rules.WriteString("UISettings", "UseTogglePower", "yes");
	rules.WriteString("UISettings", "NoRepairButToggle", "yes");
	Library::Clear();
	Library::Select(Library::Id::Beta1);
	Library::Beta2::Add_Commands();
	Check("beta1: no command", Added(before) == 0 && !Library::Beta2::Use_Toggle_Power());

	Library::Clear();
	Library::Select(Library::Id::Beta2);
	Library::Beta2::Add_Commands();
	bool const named = CommandClass::Array.Count == before + 1
		&& std::strcmp(CommandClass::Array.Items[before]->GetName(), "TogglePower") == 0;
	Check("beta2: the Toggle power command", named && Library::Beta2::Use_Toggle_Power()
		&& Library::Beta2::Repair_Button_Toggles());
	if (named) {
		DisplayClass & display = DisplayClass::Instance;
		bool const saved = display.PowerToggleMode;
		display.PowerToggleMode = true;
		CommandClass::Array.Items[before]->Execute(0);
		Check("the command: the mode off again", !display.PowerToggleMode);
		display.PowerToggleMode = saved;
	}
	Added(before);

	// A secondary rules file's [UISettings] counts for nothing: the keys
	// come from the rules file as the commands are made.
	CCINIClass secondary;
	secondary.WriteString("UISettings", "UseTogglePower", "no");
	Library::Read_General(&secondary);
	Check("a later file does not turn it off", Library::Beta2::Use_Toggle_Power());

	rules.WriteString("UISettings", "UseTogglePower", "no");
	Library::Beta2::Add_Commands();
	Check("NoRepairButToggle only with UseTogglePower", Added(before) == 0
		&& !Library::Beta2::Repair_Button_Toggles());

	Library::Clear();
	CCINIClass::INI_Rules = savedRules;
}

void TestMarker()
{
	CCINIClass * const savedRules = CCINIClass::INI_Rules;
	CCINIClass rules;
	rules.WriteString("UISettings", "UseTogglePower", "yes");
	CCINIClass::INI_Rules = &rules;
	int const before = CommandClass::Array.Count;

	BuildingTypeClass drains;
	drains.Drain = 50;
	BuildingTypeClass powered;
	powered.Powered = true;
	BuildingTypeClass plain;
	auto * const building = new FakeBuilding;
	building->Type = &drains;
	building->HasPower = false;

	Library::Clear();
	Library::Select(Library::Id::Beta2);
	Check("not turned on: no marker", !Library::Beta2::Shows_Power_Off(building));
	Library::Beta2::Add_Commands();
	Added(before);
	Check("off and drains power: the marker", Library::Beta2::Shows_Power_Off(building));
	building->HasPower = true;
	Check("on: none", !Library::Beta2::Shows_Power_Off(building));
	building->HasPower = false;
	building->Type = &powered;
	Check("off and Powered=yes: the marker", Library::Beta2::Shows_Power_Off(building));
	building->Type = &plain;
	Check("one that cannot be off: none", !Library::Beta2::Shows_Power_Off(building));
	Library::Clear();
	building->Type = &drains;
	Check("cleared: none", !Library::Beta2::Shows_Power_Off(building));

	Retire(*building);
	delete building;
	CCINIClass::INI_Rules = savedRules;
}

} // namespace

int main()
{
	static World world;
	TestCommands();
	TestMarker();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
