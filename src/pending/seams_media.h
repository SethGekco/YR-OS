#pragma once

// Not game functions: the forwarding seams of the media pass (wave 16v;
// AGENTS.md, runtime/pending.h). Each is Seam::Name(args...) whose whole
// body is Pending::Call<R>(0xADDRESS, args...): the call aborts unless a
// test installed a handler of that exact signature. When the owner
// converts the function, the forwarder becomes the real call.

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
// command-line parser's globals (game/init.h) or platform/cd.h, which
// describes the same byte for CD::ForceAvailable; kept here for its
// readers.
extern bool Media_NoCD;

} // namespace Seam
