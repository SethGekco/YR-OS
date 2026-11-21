#pragma once

#include "session/wol.h"

// The channel's users as the chat sink hears of them (wave 20b, upper
// range).
namespace WOL {

// (?) A user leaving the channel or the service (a __fastcall, the user in
// ECX; 0x785740, 1,883 bytes, not converted: it updates the lobby's rows
// and lists). The chat sink's OnChannelLeave and OnLogout call it. Named
// by behavior.
void User_Left(TUser * user);

} // namespace WOL
