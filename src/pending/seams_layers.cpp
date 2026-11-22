// The map layers' forwarding seams (pending/seams_layers.h).

#include "pending/seams_layers.h"

#include "cell/cellclass.h"
#include "foggedobject/foggedobjectclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "laserdraw/laserdrawclass.h"
#include "radbeam/radbeam.h"
#include "runtime/pending.h"
#include "techno/technoclass.h"

namespace Seam {

// The real call: IsometricTileTypeClass::LoadTiles (0x545150), converted
// in wave 19b (isotiletype/isotileload.cpp).
void IsometricTileTypeClass_LoadTiles(int theater, bool flag)
{
	IsometricTileTypeClass::LoadTiles(theater, flag);
}

// The real call: CellClass::DrawBlankTile (0x480180), converted in wave
// 19b (cell/celltiledraw.cpp).
void CellClass_DrawBlankTile(CellClass * self, Point2D const * where, RectangleStruct const * clip)
{
	self->DrawBlankTile(where, clip);
}

// The real call: CellClass::DrawTile (0x480350), converted in wave 19b.
void CellClass_DrawTile(CellClass * self, Point2D const * where, RectangleStruct const * clip, bool skip)
{
	self->DrawTile(where, clip, skip);
}

// The real call: CellClass::DrawTileExtra (0x4802A0), converted in wave 19b.
void CellClass_DrawTileExtra(CellClass * self, Point2D const * where, RectangleStruct const * clip)
{
	self->DrawTileExtra(where, clip);
}

// The real call: FoggedObjectClass::DrawIn (0x4D1890) was converted in
// wave 19a (foggedobject/foggeddraw.cpp).
void FoggedObjectClass_DrawIn(RectangleStruct const * area)
{
	FoggedObjectClass::DrawIn(*area);
}

// The real call: TechnoClass::IsPsychicSensed (0x43B150) was converted in
// wave 19a (techno/technovisual.cpp).
bool TechnoClass_IsPsychicSensed(TechnoClass * self)
{
	return self->IsPsychicSensed();
}

// The real call: LaserDrawClass::DrawAll (0x550240) was converted in wave
// 19b (laserdraw/laserdrawclass.cpp).
void LaserDrawClass_DrawAll()
{
	LaserDrawClass::DrawAll();
}

// The real call: RadBeam::DrawAll (0x6591B0) was converted in wave 19b
// (radbeam/radbeam.cpp). TacticalClass::Render calls it directly now.
void RadBeam_DrawAll()
{
	RadBeam::DrawAll();
}

// (0x7CB4AA _rand had a forwarder here; converted in wave 22a:
// runtime/crtrand.cpp.)

} // namespace Seam
