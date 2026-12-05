#pragma once

#include "runtime/wstring.h"
#include "wol/lists.h"

// The ladder queries the online code sends about the player's buddies
// (wave 21w, WOL pass): their names queued, then sent ten at a time to the
// ladder server as a ladder list and a high score request.
namespace WOL {

// (?) The ladder server's host name and port as the server list gave
// them (0xB761A8, 128 bytes up to the next global the executable reads;
// 0xB77A90), copied by the chat sink's OnServerList (0x7A41C0, not
// converted). Named by behavior.
extern char LadderHost[0x80]; // 0xB761A8
extern int LadderPort;        // 0xB77A90

// (?) The product SKU the ladder requests carry (masked with 0xFFFF00):
// 0x2900 at start, the registry's language byte added by 0x786390 (not
// converted). Named by behavior.
extern unsigned ProductSKU; // 0x84A234

// (?) The names whose ladder entries are still to be asked for, oldest
// first (0xB779B0; zeroed by the start-up initializer 0x77C9A0). Named by
// behavior.
extern GlobalList<Wstring> LadderQueries; // 0xB779B0

// (?) Up to ten names taken from the front of LadderQueries (none queued:
// nothing), joined with ':', and sent to the ladder server (LadderHost,
// LadderPort) as a ladder list request (slot +0x14: the SKU ProductSKU
// masked with 0xFFFF00, team -1, condition 0, sort 0) and a high score
// request (slot +0x38). Named by behavior.
void Send_Ladder_Queries();

// (?) LadderQueries emptied and filled with the buddies' names in order
// (Buddies), then Send_Ladder_Queries. Named by behavior.
void Queue_Buddy_Ladders();

} // namespace WOL
