#include "pending/seams_upper.h"

#include "runtime/pending.h"

namespace Seam {

// (0x5BDF70 MouseClass::Load had a forwarder here; converted in wave
// 19g.)

// pending 0x5F0120 FUN_005f0120()
bool NullModem_Reconnect()
{
	return Pending::Call<bool>(0x5F0120);
}

// (0x5BCC90 DebugPage::Clear and 0x5BD1F0 DebugPage::Printf had
// forwarders here; converted in wave 20a, game/debugpages.h.)

// (0x5CAFC0 CPU::Speed had a forwarder here; converted in wave 20a,
// platform/cpu.h.)

} // namespace Seam
