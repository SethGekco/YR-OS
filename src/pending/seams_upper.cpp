#include "pending/seams_upper.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x4AF2A0 sub_4AF2A0(Surface *, ConvertClass *, Surface *, RectangleStruct *, Point2D *, RectangleStruct *, int, int, int, int, int, int, int)
void sub_4AF2A0(Surface * destination, ConvertClass * convert, Surface * source, RectangleStruct * sourceRect,
	Point2D * where, RectangleStruct * clip, int flags, int blitter, int word7, int word8, int word9, int word10,
	int word11)
{
	Pending::Call<void>(0x4AF2A0, destination, convert, source, sourceRect, where, clip, flags, blitter, word7, word8,
		word9, word10, word11);
}

// pending 0x4AED70 CC_Draw_Shape(Surface *, ConvertClass *, SHPStruct *, int, Point2D const *, RectangleStruct const *, unsigned, int, int, int, int, int, SHPStruct *, int, int, int)
void CC_Draw_Shape(Surface * surface, ConvertClass * convert, SHPStruct * shape, int frame, Point2D const * where,
	RectangleStruct const * bounds, unsigned flags, int remap, int zAdjust, int zGradient, int brightness, int tint,
	SHPStruct * zShape, int zFrame, int xOffset, int yOffset)
{
	Pending::Call<void>(0x4AED70, surface, convert, shape, frame, where, bounds, flags, remap, zAdjust, zGradient,
		brightness, tint, zShape, zFrame, xOffset, yOffset);
}

// pending 0x4A91B0 DisplayClass::sub_4A91B0(CellStruct *, CellStruct const *)
CellStruct * DisplayClass_sub_4A91B0(DisplayClass * self, CellStruct * result, CellStruct const * cell)
{
	return Pending::Call<CellStruct *>(0x4A91B0, self, result, cell);
}

// pending 0x4A9890 DisplayClass::MapCell(CellStruct *, HouseClass *)
bool DisplayClass_MapCell(DisplayClass * self, CellStruct * cell, HouseClass * house)
{
	return Pending::Call<bool>(0x4A9890, self, cell, house);
}

// pending 0x5FF850 SpotlightClass::Draw()
void SpotlightClass_Draw(SpotlightClass * self)
{
	Pending::Call<void>(0x5FF850, self);
}

// pending 0x439B00 BounceClass::Update()
int BounceClass_Update(BounceClass * self)
{
	return Pending::Call<int>(0x439B00, self);
}

} // namespace Seam
