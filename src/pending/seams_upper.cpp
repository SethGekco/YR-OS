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

// (0x51FB00 InfantryClass::ReadINI had a forwarder here; converted in
// wave 21a, infantry/infantryini.cpp.)

// (0x5EE9D0 Assign_Starting_Points had a forwarder here; converted in
// wave 21a by the lobby pass, session/netsharestarts.h.)

// (0x5D6D80 MPGameModeClass::CreateUnits had a forwarder here; converted
// in wave 21a, mpgamemode/mpgamemodeclass.cpp.)

// pending 0x728280 TubeClass::Write_INI(CCINIClass &) (?)
void TubeClass_Write_INI(CCINIClass & ini)
{
	return Pending::Call<void>(0x728280, &ini);
}

} // namespace Seam
