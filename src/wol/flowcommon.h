#pragma once

// Small pieces of the online code's flow that several of its parts call
// (wave 23w, WOL pass, fork C1): the events reset, the buddy search step
// and the nick slot store.

#include "runtime/wstring.h"

namespace WOL {

// (?) The buddy whose whereabouts were asked last (0xB73ACC, a Wstring
// made by the start-up initializer 0x77CA00: InitialValues::g_b73acc):
// Find_Next_Buddy takes it from BuddyFinds; the chat sink's OnFind
// (0x7A9970) and OnBuddyList (0x7AC220) read it. Named by behavior.
extern Wstring & BuddyFindName; // 0xB73ACC

// (?) When Find_Next_Buddy last asked for a buddy (0xB779D0) and when it
// last ran (0xB778C8), the C runtime's time() in seconds. Named by
// behavior.
extern int LastFindTime;  // 0xB779D0
extern int FindStepTime;  // 0xB778C8

// (?) Each of the eighteen Events reset (ResetEvent 0x7E1178, WOL::
// Reset_Event of wol/channellist.h), first to last. Named by behavior.
void Reset_Events();

// (?) One step of the buddy search: FindStepTime set to the clock. When a
// channel list was asked for and is not there yet (ChannelListRequests
// not empty and Get_Channel_List failing), the error event set; else the
// events reset and the channel list of type 0x29 asked for with pings
// (Request_Channel_List): failing, the abort and then the error event set.
// Otherwise BuddyFinds emptied and filled with a copy of every buddy
// (Buddies, in order); while BuddyFindName is not empty and the last ask
// (LastFindTime) is less than 5 seconds old (unsigned) nothing more,
// else BuddyFindName emptied (ReleaseBuffer). With BuddyFinds not empty its
// first name moved into BuddyFindName, LastFindTime the clock and the chat
// object asked where that user is (RequestFind, slot +0x60, with a zeroed
// user of that name). Named by behavior.
void Find_Next_Buddy();

// (?) The nick and its password stored in a slot of the chat object's
// list (1 to 32): the slot already holding `nick` (GetNick, slot +0x90,
// answering 0 with a nick equal to it, strcmp), else the first slot whose
// GetNick fails or gives a null or empty nick, else the session's
// LastNickSlot (1 for -1; it then moves on by one, from 32 back to 1).
// The slot told SetNick (+0x94: `nick`, `password`, `mangle`) and
// SetNickLocale (+0xC8: `locale`) unless it is 0 (only LastNickSlot can
// give 0); the slot is the answer. A __fastcall (`nick` in ECX,
// `password` in EDX). Named by behavior.
int Store_Nick(char const * nick, char const * password, bool mangle, int locale);


// (?) The first `count` of the online code's Events waited on, 100 ms at
// a time with a pump between, for `seconds` (0x7982D0, a __fastcall:
// `seconds` in ECX, `count` in EDX; no caller): the signalled event reset
// and its index answered (WaitForMultipleObjects' answer, also
// WAIT_FAILED, whose word the executable resets unchecked; see FIX
// WaitForEventIndexBound); 0x12 once the time is up. Named by behavior.
unsigned Wait_First_Events(int seconds, unsigned count);

} // namespace WOL
