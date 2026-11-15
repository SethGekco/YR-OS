#pragma once

// Not game functions: the map layers' forwarding seams (wave 19g;
// AGENTS.md, runtime/pending.h). Each is Seam::Name(args...) whose whole
// body is Pending::Call<R>(0xADDRESS, args...): the call aborts unless a
// test installed a handler of that exact signature. When the owner
// converts the function, the forwarder becomes the real call.

#include "core/basicstructures.h"

class CellClass;
class TechnoClass;

namespace Seam {

// (?) The theater's tile sets read anew (0x545150, the tile loader of
// isotiletype/isometrictiletypeclass.h; a __fastcall: the theater in ECX,
// the flag in DL; handler signature void(int, bool)). MouseClass::Load
// (0x5BDF70) calls it with the scenario's theater and true.
void IsometricTileTypeClass_LoadTiles(int theater, bool flag);

// (?) The cell's blank tile (0x480180, a thiscall on the cell: the first
// tile type's picture drawn on DSurface::Temp at `where` within `clip`,
// at the cell's level; handler signature void(CellClass *, Point2D
// const *, RectangleStruct const *)). TacticalClass::ClearDirtyAreas
// (0x6D2B60) calls it for each visible cell.
void CellClass_DrawBlankTile(CellClass * self, Point2D const * where, RectangleStruct const * clip);

// (?) The cell's tile (0x480350, a thiscall on the cell: its tile's
// picture on DSurface::Temp at `where`, raised by its level, within
// `clip`, and its smudge; nothing when `skip`; handler signature
// void(CellClass *, Point2D const *, RectangleStruct const *, bool)).
// TacticalClass::DrawTilesIn (0x6D7560) and DrawTilesAround (0x6D7F20)
// call it with false.
void CellClass_DrawTile(CellClass * self, Point2D const * where, RectangleStruct const * clip, bool skip);

// (?) The extra picture of the cell's tile (0x4802A0, a thiscall on the
// cell; handler signature void(CellClass *, Point2D const *,
// RectangleStruct const *)). TacticalClass::DrawTileExtrasIn (0x6D7C00)
// calls it.
void CellClass_DrawTileExtra(CellClass * self, Point2D const * where, RectangleStruct const * clip);

// (?) The fogged objects that lie in `area` drawn (0x4D1890): now the
// real call, FoggedObjectClass::DrawIn (converted in wave 19a).
// TacticalClass::RedrawFoggedObjects (0x6D3470) calls it.
void FoggedObjectClass_DrawIn(RectangleStruct const * area);

// Whether one of the player's psychic sensors senses the techno's target
// (0x43B150): now the real call, TechnoClass::IsPsychicSensed (converted
// in wave 19a). TacticalClass::Render (0x6D3D10) asks it of each techno
// the player does not control.
bool TechnoClass_IsPsychicSensed(TechnoClass * self);

// (?) Every laser draw drawn, from the last (0x550240, LaserDrawClass's;
// handler signature void()). TacticalClass::Render calls it.
void LaserDrawClass_DrawAll();

// (?) Every rad beam drawn (0x6591B0, RadBeam's; handler signature
// void()). TacticalClass::Render calls it.
void RadBeam_DrawAll();

// The runtime's rand (0x7CB4AA, _rand: the C library's generator kept per
// thread; handler signature int()). PixelFXClass::Reset (0x631D40)
// calls it.
int CRT_rand();

} // namespace Seam
