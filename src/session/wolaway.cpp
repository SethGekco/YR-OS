#include "session/wolaway.h"

#include "game/initialvalues.h"
#include "runtime/wstring.h"

namespace WOL {

bool IsAway = false; // 0xB77E40
WideWstring & AwayMessage = InitialValues::g_b76230; // 0xB76230

// gamemd 0x78ABF0 WOL::Set_Away(bool, wchar_t const *) (?)
void Set_Away(bool away, WideChar const * message)
{
	IsAway = away; // 0xB77E40
	AwayMessage.Set(message); // 0xB76230; 0x7B7600
}

} // namespace WOL
