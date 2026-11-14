#pragma once

// The game's off-screen surfaces, made anew for each display mode (wave
// 15b, middle range). Game::ChangeVideoMode (game/game.h) calls the maker.

struct RectangleStruct;

namespace Game {

// YRpp Game::bVideoBackBuffer: the composite and tile surfaces may live in
// video memory (otherwise they are asked in system memory). The
// executable's data has it set.
extern bool VideoBackBuffer; // 0x840A6C

// YRpp: Allocate_Surfaces. Deletes the five off-screen surfaces
// (Alternate, Hidden, Composite, TileSurface, Sidebar, each nulled) and
// makes them anew at the given sizes, each only when both sides of its
// rectangle are positive, and fills each new one with 0 (slot 6):
// Composite and TileSurface in system memory unless VideoBackBuffer, as
// 3D-device surfaces where Direct3D is allowed; when exactly one of the
// two ended up in video memory, both are deleted and made again in system
// memory (not filled). Sidebar in system memory unless the options allow
// a video-memory sidebar; Hidden in neither, and last Alternate (the size
// of `hidden`) in system memory. `flag` set: Hidden is made first, before
// Composite; clear: after Sidebar. Always answers true. A __fastcall with
// `hidden` in ECX and `composite` in EDX.
bool Allocate_Surfaces(RectangleStruct * hidden, RectangleStruct * composite, RectangleStruct * tile,
	RectangleStruct * sidebar, bool flag);

} // namespace Game
