#pragma once

#include "core/basicstructures.h"

class WideWstring;

// The internet player's "away" state (named by behavior; the internet
// code reads it when a page arrives, 0x7A9200 and 0x7A9550, and answers
// the sender with the message through the chat object's slot +0xEC while
// IsAway is set). The quick-match start (0x794BA0) sets it with the string
// table's TXT_AWAY_QUICKMATCH.
namespace WOL {

// (?) The flag (a byte at 0xB77E40), false until set.
extern bool IsAway; // 0xB77E40

// (?) The message sent back (a WideWstring at 0xB76230, its static
// constructor generated: InitialValues::g_b76230).
extern WideWstring & AwayMessage; // 0xB76230

// (?) A __fastcall (`away` in CL, `message` in EDX): IsAway set to `away`
// and AwayMessage to `message` (WideWstring::Set). Named by behavior;
// ScenarioClass::StartScenario clears both with the empty string
// (0x887734) in an internet game.
void Set_Away(bool away, WideChar const * message);

} // namespace WOL
