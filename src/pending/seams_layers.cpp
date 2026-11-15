// The map layers' forwarding seams (pending/seams_layers.h).

#include "pending/seams_layers.h"

#include "foggedobject/foggedobjectclass.h"
#include "runtime/pending.h"
#include "techno/technoclass.h"

namespace Seam {

// pending 0x545150 IsometricTileTypeClass::LoadTiles(TheaterType, bool) (?)
void IsometricTileTypeClass_LoadTiles(int theater, bool flag)
{
	Pending::Call<void>(0x545150, theater, flag);
}

// pending 0x480180 CellClass::DrawBlankTile(Point2D const *, RectangleStruct const *) (?)
void CellClass_DrawBlankTile(CellClass * self, Point2D const * where, RectangleStruct const * clip)
{
	Pending::Call<void>(0x480180, self, where, clip);
}

// pending 0x480350 CellClass::DrawTile(Point2D const *, RectangleStruct const *, bool) (?)
void CellClass_DrawTile(CellClass * self, Point2D const * where, RectangleStruct const * clip, bool skip)
{
	Pending::Call<void>(0x480350, self, where, clip, skip);
}

// pending 0x4802A0 CellClass::DrawTileExtra(Point2D const *, RectangleStruct const *) (?)
void CellClass_DrawTileExtra(CellClass * self, Point2D const * where, RectangleStruct const * clip)
{
	Pending::Call<void>(0x4802A0, self, where, clip);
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

// pending 0x550240 LaserDrawClass::DrawAll() (?)
void LaserDrawClass_DrawAll()
{
	Pending::Call<void>(0x550240);
}

// pending 0x6591B0 RadBeam::DrawAll() (?)
void RadBeam_DrawAll()
{
	Pending::Call<void>(0x6591B0);
}

// pending 0x7CB4AA _rand()
int CRT_rand()
{
	return Pending::Call<int>(0x7CB4AA);
}

} // namespace Seam
