#pragma once

// The wait for the chat server's channel list (wave 22w, WOL pass) and
// the event calls it makes.

#include "core/basicstructures.h"

namespace WOL {

// (?) The message an online wait that failed leaves for its caller to
// show (0xB77AD0; 256 wide characters before the next of the executable's
// globals): Get_Channel_List writes TXT_CANT_CONNECT there, the code that
// reads it (0x79F140 and others) is not converted. Named by behavior.
extern WideChar ErrorText[256]; // 0xB77AD0

// Platform shim, not a conversion (MERGE: platform/ is the place; the
// WOL pass may not add files there): the KERNEL32 calls the online
// waiting loops make on WOL::Events.
//   WaitForMultipleObjects (0x7E113C), any of `count` handles,
//   `milliseconds` long: WAIT_OBJECT_0 + i for the first signalled,
//   0x80 + i (WAIT_ABANDONED_0 + i), 0x102 (WAIT_TIMEOUT) or 0xFFFFFFFF
//   (WAIT_FAILED). Without a handler WAIT_FAILED, as for the null handles
//   the events are until the internet code (not converted) opens them.
//   ResetEvent (0x7E1178): without a handler nothing (false).
unsigned Wait_Events(void * const * events, unsigned count, unsigned milliseconds);
extern unsigned (*WaitEventsHandler)(void * const * events, unsigned count, unsigned milliseconds);
bool Reset_Event(void * event);
extern bool (*ResetEventHandler)(void * event);

// (?) The channel list asked for is waited for (the name is the
// executable's log text's): TXT_REQ_CHANLIST shown in the waiting dialog
// (Show_Wait_Message with bit 1, no modal wait), then the eighteen events
// (Events) waited on 100 ms at a time, the online pump run after each
// wait that timed out. After more than 30 seconds of time-outs (counted
// over the whole wait) TXT_CANT_CONNECT in ErrorText, the abort event
// set, false. An event that came is reset (an abandoned one counts as
// it): the channel list's (3) answers true, the abort (0) or the error
// (5) false, any other is waited past. The wait failing (0xFFFFFFFF) logs
// "WaitForMultipleObjects() failed in Get_Channel_List" and answers false.
// Each answer but the time-out's and an index past the events' (false,
// nothing else) first takes bit 1 from AwaitedAnswers, closing the
// waiting dialog (0xC4) when no other is left, and gives the top
// dialog's input field (0x540) the focus. Named by behavior.
bool Get_Channel_List();

} // namespace WOL
