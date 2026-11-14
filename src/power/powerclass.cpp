#include "power/powerclass.h"

#include "house/houseclass.h"
#include "platform/wprintf.h"
#include "radar/radarclass.h"
#include "text/stringtable.h"

#include <cstdarg>

PowerClass PowerClass::Instance;
WideChar PowerClass::PowerTipBuffer[0x80] = {}; // 0xAC4D30

namespace {

// swprintf (0x7CA564) into PowerTipBuffer; unbounded in the original, cut
// at the buffer's end here.
void FormatPowerTip(WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(PowerClass::PowerTipBuffer, 0x80, format, args);
	va_end(args);
}

} // namespace

// gamemd 0x640450 PowerClass::GetToolTip(unsigned int)
WideChar const * PowerClass::GetToolTip(unsigned id)
{
	if (id != 999) {
		return RadarClass::Instance.GetToolTip(id); // 0x658770 (MERGE: this object)
	}
	HouseClass const * const player = HouseClass::CurrentPlayer; // 0xA83D4C
	FormatPowerTip(StringTable::LoadString("TXT_POWER_DRAIN", nullptr, "D:\\ra2mdpost\\Power.CPP", 0x29E), // 0x836DA8, 0x836DB8
		player->PowerOutput, player->PowerDrain); // +0x53A4, +0x53A8
	return PowerTipBuffer;
}

#include "graphics/surface.h"
#include "scenario/scenarioclass.h"
#include "sidebar/sidebarclass.h"
#include "ui/tooltipmanager.h"

// gamemd 0x6403A0 PowerClass::InitGUI()
void PowerClass::InitGUI()
{
	(void)this;
	RadarClass::Instance.InitGUI(); // 0x654320 on the map object
	if (ToolTipManager::GameInstance == nullptr) { // 0x887368
		return;
	}
	ToolTip tip;
	tip.GadgetID = 999; // 0x3E7
	int const shift = ScenarioClass::Instance->PlayerSideIndex == 0 ? 5 : 0; // 0xA8B230; +0x34B8
	tip.Bounds = RectangleStruct{DSurface::SidebarBounds.X + shift, DSurface::SidebarBounds.Y + 0x45, 8,
		SidebarClass::StripHeight}; // 0x886F90, 0x886F94; 0xB0B504
	tip.Text = nullptr;
	tip.Unknown_18 = false;
	ToolTipManager::GameInstance->Remove(999); // 0x724730
	ToolTipManager::GameInstance->Add(tip);    // 0x724580
}
