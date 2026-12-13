#include "library/beta2.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "command/commandclass.h"
#include "display/displayclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "text/stringtable.h"

#include <new>

// Not game functions: library Beta 2's toggle power
// (NPatch_Docs_TogglePower.htm); beta2.h.

namespace Library {
namespace Beta2 {

namespace {

// [UISettings] UseTogglePower and NoRepairButToggle as the primary rules
// file gave them when the commands were made.
bool TogglePower = false;
bool RepairButtonToggles = false;

// "Toggle power" in the keyboard options' "Interface" category (the help:
// "you will see a new hotkey - "Toggle power" in "Interface" section"),
// keyboardmd.ini TogglePower= (modelled: the help names no key).
class TogglePowerCommand : public CommandClass
{
public:
	TogglePowerCommand() {}
	virtual ~TogglePowerCommand() {}

	virtual char const * GetName() const
	{
		return "TogglePower";
	}
	virtual WideChar const * GetUIName() const
	{
		return u"Toggle power";
	}
	virtual WideChar const * GetUICategory() const
	{
		return StringTable::LoadString("TXT_INTERFACE", nullptr, "beta2power.cpp", 0);
	}
	virtual WideChar const * GetUIDescription() const
	{
		return u"Turns buildings off and on to save power.";
	}
	virtual void Execute(unsigned) const
	{
		DisplayClass::Instance.SetTogglePowerMode(-1);
	}
};

} // namespace

void Add_Commands()
{
	TogglePower = false;
	RepairButtonToggles = false;
	if (!In_Series() || CCINIClass::INI_Rules == nullptr) {
		return;
	}
	// "only valid in primary rules file. It have no effect in secondary
	// rules files": read from the rules file alone, as the game starts.
	TogglePower = CCINIClass::INI_Rules->ReadBool("UISettings", "UseTogglePower", false);
	if (!TogglePower) {
		return;
	}
	RepairButtonToggles = CCINIClass::INI_Rules->ReadBool("UISettings", "NoRepairButToggle", false);
	CommandClass * const command = new (std::nothrow) TogglePowerCommand;
	if (command != nullptr) {
		CommandClass::Array.AddItem(command);
	}
}

bool Use_Toggle_Power()
{
	return In_Series() && TogglePower;
}

bool Repair_Button_Toggles()
{
	return Use_Toggle_Power() && RepairButtonToggles;
}

bool Shows_Power_Off(BuildingClass const * building)
{
	if (!Use_Toggle_Power() || building == nullptr || building->HasPower) {
		return false;
	}
	// A building that can be off (BuildingClass::GoOffline's own test).
	BuildingTypeClass const * const type = building->Type;
	return type != nullptr && (type->Drain > 0 || type->Powered);
}

void Reset_Power()
{
	TogglePower = false;
	RepairButtonToggles = false;
}

} // namespace Beta2
} // namespace Library
