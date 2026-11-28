// The net-util sink's world domination state (wave 24w): slot 8
// (OnWDTState) of CNetUtilEventSink.
#include "wol/eventsinks.h"

#include "platform/window.h"
#include "runtime/debuglog.h"
#include "session/wol.h"
#include "wol/wdt.h"

#include <ctime>

// gamemd 0x7A2FE0 CNetUtilEventSink::OnWDTState(HRESULT, unsigned char *, int)
long WOL::CNetUtilEventSink::OnWDTState(int res, unsigned char * state, int length)
{
	if (res < 0 || length < 1) {
		Platform::Set_Event(Events[5]); // 0xB73698; SetEvent 0x7E1234
		return 0;
	}
	rc_ptr<WDTState> made;
	WDTState::Make(&made, reinterpret_cast<char const *>(state)); // 0x76ABA0, ECX and EDX
	auto * const current = static_cast<WDTState *>(made.Pointer);
	if (current == nullptr || !current->Has_Grid()) { // 0x76B080
		Debug::Log("OnWDTState: NACK received from server\n"); // 0x84A960
	} else if (current->Is_Previous_Cycle()) { // 0x76B090
		Debug::Log("OnWDTState: Previous cycle data received\n"); // 0x84A9B4
		Set_Previous_WDT_State(made); // 0x7B02A0
	} else {
		Debug::Log("OnWDTState: Current cycle data received\n"); // 0x84A988
		NextWDTStateTime = static_cast<int>(std::time(nullptr)) + current->unknown_28; // 0xB7646C; 0x7CA67F; +0x28
		Set_Current_WDT_State(made); // 0x7B0220
	}
	Platform::Set_Event(Events[11]); // 0xB736B0
	return 0; // `made` released: vtable 0x7F70EC, 0x65D460
}
