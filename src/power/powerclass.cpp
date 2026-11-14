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
