#pragma once

// Not game functions: the map layers' forwarding seams (wave 19g;
// AGENTS.md, runtime/pending.h). Each was Seam::Name(args...) whose whole
// body was Pending::Call<R>(0xADDRESS, args...): the call aborted unless a
// test had installed a handler of that exact signature. When the owner
// converted the function, the forwarder became the real call.
//
// No forwarder is open here: every callee is converted (the ledger lists no
// pending seams).

#include "core/basicstructures.h"

class CellClass;
class TechnoClass;

namespace Seam {

// (?) The theater's tile sets read anew (0x545150): now the real call,
// IsometricTileTypeClass::LoadTiles (converted in wave 19b). MouseClass::
// Load (0x5BDF70) calls it with the scenario's theater and true.
void IsometricTileTypeClass_LoadTiles(int theater, bool flag);

// The cell's blank tile (0x480180): now the real call, CellClass::
// DrawBlankTile (converted in wave 19b). TacticalClass::ClearDirtyAreas
// (0x6D2B60) calls it for each visible cell.
void CellClass_DrawBlankTile(CellClass * self, Point2D const * where, RectangleStruct const * clip);

// The cell's tile (0x480350): now the real call, CellClass::DrawTile
// (converted in wave 19b). TacticalClass::DrawTilesIn (0x6D7560) and
// DrawTilesAround (0x6D7F20) call it with false.
void CellClass_DrawTile(CellClass * self, Point2D const * where, RectangleStruct const * clip, bool skip);

// The cliff shadow of the cell's tile (0x4802A0): now the real call,
// CellClass::DrawTileExtra (converted in wave 19b).
// TacticalClass::DrawTileExtrasIn (0x6D7C00) calls it.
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

// (?) Every laser draw drawn, from the last (0x550240): now the real call,
// LaserDrawClass::DrawAll (converted in wave 19b). TacticalClass::Render
// calls it.
void LaserDrawClass_DrawAll();

// (?) Every rad beam drawn (0x6591B0): now the real call, RadBeam::DrawAll
// (converted in wave 19b); TacticalClass::Render calls that directly.
void RadBeam_DrawAll();

// (The runtime's rand, 0x7CB4AA, had a forwarder here; converted in wave
// 22a: CRT_rand in runtime/crtrand.h, which PixelFXClass::Reset calls.)

} // namespace Seam
