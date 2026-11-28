#pragma once

// The chat sink's public game options (wave 24w, wol/sinkpublic.cpp):
// OnPublicGameOptions, the preview request timer it keeps and the host
// poke it sends after asking for a preview.
#include "runtime/timer.h"

namespace WOL {

// (?) The guard bits of OnPublicGameOptions' function-local timer
// (0xB78600, bit 0: started) and the timer (0xB78608: started on the
// system clock at the first call, its clock word 0xB7860C; restarted when
// a preview is asked for or turns out not needed). A preview not received
// 900 ticks after it was asked for is asked for again. Named by behavior.
extern unsigned char PreviewTimerGuard; // 0xB78600
extern CDTimerClass PreviewTimer;       // 0xB78608

// (?) A guest of an internet game (any game mode but 4) with another user
// in the channel pokes the host: nothing when the first operator of Users
// (flags bit 0, kept in FlaggedUser) is this player, the game is starting
// (GamePhase) or the channel is a chat channel. Otherwise the users made
// the session's players (User_List_To_Session_Players), a CallBack, the
// IPX manager's timing set (0x32, -1, 5000, global), the host's address
// logged and a packet of command 0xD (the first node's narrow name) sent
// to the first operator by name (0x1C7 bytes, acknowledged), then a
// CallBack. Named after its log text ("Poke_The_Host - Host address is
// %s").
void Poke_The_Host();

} // namespace WOL
