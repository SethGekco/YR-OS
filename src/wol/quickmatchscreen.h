#pragma once

// The quick match screen (wave 24w): WOL::Main's game kinds 1 and 2 (and
// the tour's match, kind 3, through the tour screen) run it; its dialog
// (0x117) is modeless, the screen's own loop waits on the online events.

#include "platform/systemcall.h"
#include <cstdint>

namespace WOL {

// (?) The quick match dialog's procedure (0x7A2110, a __stdcall DLGPROC;
// in the ledger since wave 26): WM_DESTROY the dot timer (0) killed (0);
// WM_PAINT the owner-draw paint, the pending fade-out and the window
// validated (1); WM_ERASEBKGND 1; WM_DRAWITEM OwnerDraw::DrawItem (1);
// WM_TIMER of timer 0 a dot added to the chat output (NetShare::
// Add_Chat_Dot; 0); 0x497 the dot timer (0) set to 2,000 ms (0);
// WM_COMMAND: the cancel button 0x5C0 closes the dialog (0) when
// MatchState is 11, else sets EventAbort; the hidden buttons 0x708 and
// 0x709 send a fixed "start 4439,..." text as a public message (the
// developers' test starts, kept). Everything else 0. Named by behavior.
std::intptr_t OPENYR_CALLBACK Quick_Match_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The quick match screen (0x79FC40; 0 back to the menus, 1 a game
// starts). Observer mode cleared (the observer choices shown again),
// ChatMuted cleared, the match state 1 (result 0, no time-out), the away
// state set with TXT_AWAY_QUICKMATCH, GamePhase 0, the network set up
// (NetShare::Init_Network), the match state 2 (30 seconds), the quick
// lobbies forgotten (LobbyChannels' count 0) and the string 0xB76AC4
// released. The channel lists asked (an earlier request waited for
// first; a refused request sets EventAbort) and waited for; any failure:
// the away state cleared, 0. No quick lobby listed: WOL:NoMatchingAgentFound
// in NetShare's box, the away state cleared, 0. Otherwise the first lobby
// whose name starts "Lob_39_" (game kind 2) or "Lob_40_" (else) is the
// one; none: WOL:MatchingServerUnavailable, 0, the away state kept (a
// quirk). The quick match art loaded and the dialog 0x117 opened
// (Quick_Match_Proc, registered, told 0x4A9 and shown), the events reset,
// Buddies and BuddyFinds emptied (their blocks kept), BuddyStates and
// BuddyChannels cleared, the buddy list asked of the chat object, the
// next buddy looked for (outside game kinds 3, 1 and 2) and the buddies'
// ladders queued. Then, until it ends: in state 2 the lobby joined with
// the key "zotclot9" (TXT_JOINLOB): joined, state 3 for 20 seconds; not,
// result 1 state 0, WOL:ChannelJoinFailure in the box, the away state
// cleared and the end. In state 3 once the lobby is the channel the
// match asked (Request_Match). The events waited for (20 ms, the pump
// between): 0 or 6 the away state cleared and the end; 17 the users
// queued for pings and the pings asked; 5 in state 0 the lobby left (when
// a join is pending: logged, the chat object told, WOL:LeavingChannel
// shown, up to 150 waits of 100 ms with the pump while the join stays
// pending, the waiting dialog's bit 0x40 dropped and the top dialog's
// field focused), the result's text in the box (1 WOL:NoMatchingAgentFound,
// 2 WOL:MatchTimeout, else WOL:MatchFailExit), the away state cleared and
// the end; 16 the match game started (Start_Match_Game) and, for a tour
// match (kind 3), the match wait dialog 0x11F opened (Match_Wait_Proc),
// state 10 for 180 seconds, the dialog told 0x4A9 and shown; 7
// WOL:MatchGameStarting to the chat output, GameStartSent cleared, the
// answer 1 and the end. At the end: the dialog closed (0), the art
// unloaded, the match wait dialog closed when up, the match state 1
// unless it is 11, the lobby left as above (the wait message waiting),
// the lobby's map preview deleted. Named by behavior.
int Quick_Match_Screen();

} // namespace WOL
