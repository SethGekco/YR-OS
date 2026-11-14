#pragma once

// Not game functions: the forwarding seams of the media pass (wave 16v;
// AGENTS.md, runtime/pending.h). Each is Seam::Name(args...) whose whole
// body is Pending::Call<R>(0xADDRESS, args...): the call aborts unless a
// test installed a handler of that exact signature. When the owner
// converts the function, the forwarder becomes the real call.

namespace Seam {

// 0x4790A0, a 13-byte thunk next to the CD code (not converted, outside
// the media pass's ranges): CDDriveManagerClass::GetCDNumber (0x4A80D0)
// for the drive in use (CDFileClass::CurrentDrive, 0x89E414) with
// `timeout` (in ECX; the thunk moves it to EDX). Which disc is in the
// drive: 2 for Yuri's Revenge, -1 for none. Called by ThemeClass::Play
// (0x720BB0, timeout 0).
int Media_CurrentCDNumber(int timeout);

// (?) The byte at 0x89E3A0: set by the command-line parser (0x52F620,
// not converted) when the game is to run without CDs; ThemeClass::Play
// then skips the disc check. Read only here. MERGE: belongs with the
// command-line parser's globals (or platform/cd.h, which describes the
// same byte for CD::ForceAvailable) once that is converted.
extern bool Media_NoCD;

} // namespace Seam
