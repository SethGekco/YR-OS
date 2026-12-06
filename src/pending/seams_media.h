#pragma once

// Not game functions: the forwarding seams of the media pass (wave 16v;
// AGENTS.md, runtime/pending.h). Each was Seam::Name(args...) whose whole
// body was Pending::Call<R>(0xADDRESS, args...): the call aborted unless a
// test had installed a handler of that exact signature. When the owner
// converted the function, the forwarder became the real call.
//
// No forwarder is open here: every callee is converted (the ledger lists no
// pending seams).

namespace Seam {

// 0x4790A0: CDDriveManagerClass::GetCurrentCDNumber, converted in wave
// 16b (the forwarder is now the real call; ThemeClass::Play, 0x720BB0,
// still calls it here with timeout 0). Which disc is in the drive in use:
// 2 for Yuri's Revenge, -1 for none.
int Media_CurrentCDNumber(int timeout);

// (?) The byte at 0x89E3A0: set by the command-line parser
// (Game::Parse_Command_Line, 0x52F620, converted in wave 23a: any
// argument holding -CD) when the game is to run without CDs;
// ThemeClass::Play then skips the disc check. MERGE: belongs with the
// command-line parser's globals (game/init.h) or cddrive/cd.h, which
// describes the same byte for CD::ForceAvailable; kept here for its
// readers.
extern bool Media_NoCD;

} // namespace Seam
