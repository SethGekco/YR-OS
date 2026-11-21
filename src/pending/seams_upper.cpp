#include "pending/seams_upper.h"

#include "runtime/pending.h"

namespace Seam {

// (0x5BDF70 MouseClass::Load had a forwarder here; converted in wave
// 19g.)

// (0x5F0120 NullModem_Reconnect had a forwarder here; converted in wave
// 20b as NullModemDialogs::Reconnect, ipx/nullmodemdialogs.h.)

// (0x5BCC90 DebugPage::Clear and 0x5BD1F0 DebugPage::Printf had
// forwarders here; converted in wave 20a, game/debugpages.h.)

// (0x5CAFC0 CPU::Speed had a forwarder here; converted in wave 20a,
// platform/cpu.h.)

// (0x597A10 MapSeedClass::Load and 0x5009B0 HouseClass::LoadFromINIList
// had forwarders here; converted in wave 20b, mapseed/mapseedclass.h and
// house/houseclass.h.)

// pending 0x51FB00 FUN_0051fb00()
void InfantryClass_ReadINI(CCINIClass * ini)
{
	Pending::Call<void>(0x51FB00, ini);
}

// pending 0x5EE9D0 FUN_005ee9d0()
void Assign_Starting_Points(bool official)
{
	Pending::Call<void>(0x5EE9D0, official);
}

// pending 0x5D6D80 FUN_005d6d80()
void MPGameModeClass_CreateUnits(MPGameModeClass * self)
{
	Pending::Call<void>(0x5D6D80, self);
}

} // namespace Seam
