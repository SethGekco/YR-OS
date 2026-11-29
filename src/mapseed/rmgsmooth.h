#pragma once

// The hills' corner smoothing (wave 25a): hand-written code at 0x7C6620
// (cdecl, no source), read from the disassembly, on the corner grid of
// mapseed/rmgcells.h (RMG::Corners). Nothing calls it but itself (the
// hills code in rmghills.cpp spreads its moves another way); it is kept
// as the executable has it. Named by behavior (?): YRpp names none of
// this.
namespace RMG {

// (?) The corners round (x, y) brought within 12 of its height (0x7C6620),
// each moved corner smoothed round in turn (a recursion). The eight
// neighbours are taken a row at a time from (x - 1, y - 1). A Locked one
// (bit 0 of the byte at +0x04) is left: with `mode` 0 one more than 12
// away fails the whole (0), with any other mode it is passed over. An
// unlocked one more than 12 away (the difference's absolute value,
// unsigned) is moved when `direction` is 1 and it is lower (h0 - 12), or
// when `direction` is anything else and it is higher (h0 + 12), the
// heights compared unsigned; a moved corner gets bit 1 of the byte at
// +0x04 (the Locked byte, not Changed). Either way it is smoothed round
// next; a failure there fails the whole when `mode` is 0. Returns 1
// otherwise. Quirks kept: h0 is read once, so the recursion may move
// (x, y) itself and the rest of its neighbours are still measured from the
// old height; a corner not moved (the other way) is still visited. No
// bounds check (FIX RMGSmoothBounds, see RMG::Smooth_Corners).
int Smooth_Corners(int x, int y, int direction, int mode);

} // namespace RMG
