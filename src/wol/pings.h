#pragma once

#include "runtime/wstring.h"
#include "wol/lists.h"

// The online code's ping requests (wave 21w, WOL pass): the channel's
// users queued to be pinged.
namespace WOL {

// (?) The names of the users still to be pinged, oldest first (0xB76AD0;
// zeroed by the start-up initializer 0x77CE50). Queue_User_Pings appends;
// 0x7A0690, 0x7A1060 and 0x79FC40 (not converted) take them. Named after
// the executable's log text.
extern GlobalList<Wstring> PingQueue; // 0xB76AD0

// (?) Every user of Users queued for a ping (appended to PingQueue),
// each logged, but for a channel operator (flags bit 1) and the player
// (the nick, InitialValues::g_b73e40, without case). Named after the
// executable's log text.
void Queue_User_Pings();

} // namespace WOL
