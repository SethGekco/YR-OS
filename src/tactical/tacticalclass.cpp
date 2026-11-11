#include "tactical/tacticalclass.h"

#include "game/initialvalues.h"
#include "runtime/fpu.h"

#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/matrix3dmath.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "object/objectclass.h"

TacticalSelectableStruct TacticalClass::TacticalSelectables[500];
RectangleStruct TacticalClass::view_bound = {0, 0, 0, 0};
TacticalClass * TacticalClass::Instance = nullptr;
double TacticalClass::HeightToPixelFactor = 0.0;
double & TacticalClass::PixelToHeightFactor = InitialValues::LightningStorm_CloudHeightFactor;
CoordStruct TacticalClass::OffViewCoords = {0, 0, 0};

namespace {

// product / 256 rounded toward zero: the original adds 0xFF to a negative
// product before the arithmetic shift.
int Div256TowardZero(int product)
{
	return (product + ((product >> 31) & 0xFF)) >> 8;
}

} // namespace

// gamemd 0x6D20E0 TacticalClass::AdjustForZ(int height)
int TacticalClass::AdjustForZ(int height)
{
	// fild height; fmul factor; fiadd flag; fadd 0.5; _ftol.
	int flag = height >= 728 ? 1 : 0;
	return static_cast<int>(static_cast<double>(height) * HeightToPixelFactor + flag + 0.5);
}

// gamemd 0x6D1F10 TacticalClass::CoordsToScreen(Point2D * screen, CoordStruct const * coords) const
void TacticalClass::CoordsToScreen(Point2D * screen, CoordStruct const * coords) const
{
	// Each product is divided by 2 toward zero before the sum, as the
	// original's cdq/sub/sar sequence does.
	int x = (coords->X * 60) / 2 + (coords->Y * -60) / 2;
	int y = (coords->X * 30) / 2 + (coords->Y * 30) / 2;
	int rise = AdjustForZ(coords->Z);
	screen->X = Div256TowardZero(x);
	screen->Y = Div256TowardZero(y) - rise;
}

// gamemd 0x6D2140 TacticalClass::CoordsToClient(CoordStruct const * coords, Point2D * client) const
bool TacticalClass::CoordsToClient(CoordStruct const * coords, Point2D * client) const
{
	CoordsToScreen(client, coords);
	client->X -= TacticalPos.X;
	client->Y -= TacticalPos.Y;
	if (client->X < -360) {
		return false;
	}
	if (client->X <= view_bound.Width + 360) {
		if (client->Y < -180) {
			return false;
		}
		return client->Y <= view_bound.Height + 180;
	}
	return false;
}

// gamemd 0x6D2070 TacticalClass::ApplyMatrix_Pixel(Point2D * result, Point2D const * offset) const
void TacticalClass::ApplyMatrix_Pixel(Point2D * result, Point2D const * offset) const
{
	Vector3D<float> vector;
	vector.X = static_cast<float>(offset->X);
	vector.Y = static_cast<float>(offset->Y);
	vector.Z = 0.0f;
	Vector3D<float> transformed;
	Matrix3D_MatrixApply(&transformed, &IsoTransformMatrix, &vector);
	result->X = static_cast<int>(transformed.X);
	result->Y = static_cast<int>(transformed.Y);
}

// gamemd 0x6D2280 TacticalClass::ClientToCoords(CoordStruct * result, Point2D const & client) const
CoordStruct * TacticalClass::ClientToCoords(CoordStruct * result, Point2D const & client) const
{
	// Quirk: the left and top edges are not checked, and the bottom test
	// adds the view's Y to its height while the right test does not add X.
	if (client.X < view_bound.Width && client.Y < view_bound.Y + view_bound.Height) {
		Vector3D<float> vector;
		vector.X = static_cast<float>(client.X + TacticalPos.X);
		vector.Y = static_cast<float>(client.Y + TacticalPos.Y);
		vector.Z = 0.0f;
		Vector3D<float> transformed;
		Matrix3D_MatrixApply(&transformed, &IsoTransformMatrix, &vector);
		result->X = static_cast<int>(transformed.X);
		result->Y = static_cast<int>(transformed.Y);
		result->Z = 0;
		return result;
	}
	*result = OffViewCoords;
	return result;
}

// gamemd 0x6D1FE0 TacticalClass::AdjustForZShapeMove(Point2D*, Point2D*)
Point2D * TacticalClass::AdjustForZShapeMove(Point2D * result, Point2D const * offset) const
{
	int const x = (offset->X * 0x3C) / 2 + (offset->Y * -0x3C) / 2;
	int const y = (offset->X * 0x1E) / 2 + (offset->Y * 0x1E) / 2;
	// Division by 256 toward zero: a negative sum gets 255 added before the
	// arithmetic shift.
	result->X = (x + ((x >> 31) & 0xFF)) >> 8;
	result->Y = (y + ((y >> 31) & 0xFF)) >> 8;
	return result;
}

// gamemd 0x6D2360 TacticalClass::PixelToCoords(CoordStruct*, Point2D const&) (?)
CoordStruct * TacticalClass::PixelToCoords(CoordStruct * result, Point2D const & pixel) const
{
	// As ClientToCoords, but the camera position is not added and the
	// bottom test does not add the view's Y either. The left and top edges
	// are not checked.
	if (pixel.X < view_bound.Width && pixel.Y < view_bound.Height) {
		Vector3D<float> vector;
		vector.X = static_cast<float>(pixel.X);
		vector.Y = static_cast<float>(pixel.Y);
		vector.Z = 0.0f;
		Vector3D<float> transformed;
		Matrix3D_MatrixApply(&transformed, &IsoTransformMatrix, &vector);
		result->X = static_cast<int>(transformed.X);
		result->Y = static_cast<int>(transformed.Y);
		result->Z = 0;
		return result;
	}
	*result = OffViewCoords;
	return result;
}

// gamemd 0x6D2790 TacticalClass::RegisterDirtyArea(RectangleStruct, bool)
void TacticalClass::RegisterDirtyArea(RectangleStruct rect, bool alpha)
{
	DynamicVectorClass<DirtyAreaStruct> & areas = Drawing::DirtyAreas;
	int bestIndex = -1;
	int bestArea = 0x7FFFFFFF;
	// The count is read again on every pass: areas leave the list on the way.
	for (int i = 0; i < areas.Count; ++i) {
		RectangleStruct const entry = areas.Items[i].Rect;
		RectangleStruct overlap;
		Drawing::Intersect(&overlap, entry, rect, nullptr, nullptr);
		// The rectangle enclosing both, computed in place by the original
		// exactly as Drawing::Union does (its one-pixel quirk included).
		RectangleStruct enclosing;
		Drawing::Union(&enclosing, entry, rect);
		if (overlap.Width <= 0 || overlap.Height <= 0) {
			continue;
		}
		if (overlap.X == rect.X && overlap.Y == rect.Y && overlap.Width == rect.Width && overlap.Height == rect.Height) {
			// The new rect lies within this area: nothing to add, unless
			// it wants alpha and the area has none (then the walk goes on).
			if (!alpha) {
				return;
			}
			if (areas.Items[i].alphabool10) {
				return;
			}
		} else if (overlap.X == entry.X && overlap.Y == entry.Y && overlap.Width == entry.Width
			&& overlap.Height == entry.Height) {
			// This area lies within the new rect: it leaves the list,
			// unless it has alpha and the rect does not.
			if (alpha || !areas.Items[i].alphabool10) {
				areas.RemoveItem(i);
				--i;
			}
		} else {
			// Partial overlap: a candidate to merge with when the union is
			// smaller than the two areas added up. Quirk: the first of two
			// equally small unions wins (a strict comparison).
			int const area = enclosing.Width * enclosing.Height;
			if (area < rect.Height * rect.Width + entry.Height * entry.Width && area < bestArea) {
				bestIndex = i;
				bestArea = area;
			}
		}
	}
	if (bestIndex != -1) {
		bool const merged = alpha || areas.Items[bestIndex].alphabool10;
		// Here the rect is Union's first argument and the listed area its
		// second (the other way round from the measuring above), so the
		// extra pixel of Union's quirk can differ from the measured one.
		RectangleStruct grown;
		Drawing::Union(&grown, rect, areas.Items[bestIndex].Rect);
		areas.Items[bestIndex] = DirtyAreaStruct{grown, merged};
		return;
	}
	// An AddItem in place; a vector that cannot grow drops the rect.
	areas.AddItem(DirtyAreaStruct{rect, alpha});
}

// gamemd 0x6DA560 TacticalClass::PointerExpired(AbstractClass*, bool)
void TacticalClass::PointerExpired(AbstractClass * object, bool removed)
{
	(void)removed; // not read
	for (TacticalSelectableStruct & entry : TacticalSelectables) {
		if (static_cast<AbstractClass *>(entry.Object) == object) {
			entry.Object = nullptr;
		}
	}
	DisplayClass & display = DisplayClass::Instance;
	// Quirk: a null `object` matches an empty copy and resets it again.
	if (object == static_cast<AbstractClass *>(display.CurrentBuildingCopy)) {
		display.SetActiveFoundationCopy(nullptr);
		display.CurrentBuildingCopy = nullptr;
		display.CurrentBuildingTypeCopy = nullptr;
		display.CurrentBuildingOwnerArrayIndexCopy = -1;
	}
}

// gamemd 0x6DBCE0 TacticalClass::GetClassID(ClassID*) const
long TacticalClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords 0xCF56B38A, 0x11D2240D, 0x60007C81, 0xB55B0508.
	*id = ClassID{0xCF56B38A, 0x240D, 0x11D2, {0x81, 0x7C, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

namespace {

// The edge picture for each pattern of hidden neighbours (the 256 signed
// bytes at 0x7F4194). Bit 0x40 is the neighbour at (-1, -1), 0x80 (0, -1),
// 0x01 (+1, -1), 0x20 (-1, 0), 0x02 (+1, 0), 0x10 (-1, +1), 0x08 (0, +1),
// 0x04 (+1, +1).
signed char const OcclusionFrames[256] = {
	-1, 33, 2, 2, 34, 37, 2, 2, 4, 26, 6, 6, 4, 26, 6, 6,
	35, 45, 17, 17, 38, 41, 17, 17, 4, 26, 6, 6, 4, 26, 6, 6,
	8, 21, 10, 10, 27, 31, 10, 10, 12, 23, 14, 14, 12, 23, 14, 14,
	8, 21, 10, 10, 27, 31, 10, 10, 12, 23, 14, 14, 12, 23, 14, 14,
	32, 36, 25, 25, 44, 40, 25, 25, 19, 30, 20, 20, 19, 30, 20, 20,
	39, 43, 29, 29, 42, 46, 29, 29, 19, 30, 20, 20, 19, 30, 20, 20,
	8, 21, 10, 10, 27, 31, 10, 10, 12, 23, 14, 14, 12, 23, 14, 14,
	8, 21, 10, 10, 27, 31, 10, 10, 12, 23, 14, 14, 12, 23, 14, 14,
	1, 1, 3, 3, 16, 16, 3, 3, 5, 5, 7, 7, 5, 5, 7, 7,
	24, 24, 18, 18, 28, 28, 18, 18, 5, 5, 7, 7, 5, 5, 7, 7,
	9, 9, 11, 11, 22, 22, 11, 11, 13, 13, -2, -2, 13, 13, -2, -2,
	9, 9, 11, 11, 22, 22, 11, 11, 13, 13, -2, -2, 13, 13, -2, -2,
	1, 1, 3, 3, 16, 16, 3, 3, 5, 5, 7, 7, 5, 5, 7, 7,
	24, 24, 18, 18, 28, 28, 18, 18, 5, 5, 7, 7, 5, 5, 7, 7,
	9, 9, 11, 11, 22, 22, 11, 11, 13, 13, -2, -2, 13, 13, -2, -2,
	9, 9, 11, 11, 22, 22, 11, 11, 13, 13, -2, -2, 13, 13, -2, -2,
};

// The neighbours in the order the executable asks them, with the bit each
// contributes when it is hidden.
struct OcclusionNeighbour
{
	short X;
	short Y;
	unsigned Bit;
};

OcclusionNeighbour const OcclusionNeighbours[8] = {
	{-1, -1, 0x40}, {0, -1, 0x80}, {1, -1, 0x01}, {-1, 0, 0x20},
	{1, 0, 0x02}, {-1, 1, 0x10}, {0, 1, 0x08}, {1, 1, 0x04},
};

} // namespace

// gamemd 0x6DA7D0 TacticalClass::RegisterCellAsVisible(CellClass *)
void TacticalClass::RegisterCellAsVisible(CellClass * cell)
{
	// 0x87F7F4 is the map object's +0x0C.
	if (MapClass::Instance.RedrawBitfield != 0) {
		return;
	}
	if (cell->VisibleFrame == Unsorted::CurrentFrame) {
		return;
	}
	if ((cell->AltFlags & static_cast<unsigned>(AltCellFlag::Mapped)) == 0 && !cell->VisibilityChanged) {
		return;
	}
	cell->VisibleFrame = Unsorted::CurrentFrame;
	CoordStruct temporary;
	CoordStruct const centre = *cell->GetCellCoords(&temporary);
	// The original has the projection twice, in two identical branches
	// (one for a cell both Mapped and NoFog, one for the others). The
	// centre's height is copied to the stack and never used: AdjustForZ is
	// called with 0, so a raised cell is tested where its foot would be.
	int const x = (centre.X * 60) / 2 + (centre.Y * -60) / 2;
	int const y = (centre.X * 30) / 2 + (centre.Y * 30) / 2;
	int const column = Div256TowardZero(x) - TacticalPos.X;
	int const row = Div256TowardZero(y) - AdjustForZ(0) - TacticalPos.Y;
	RectangleStruct const & view = DSurface::ViewBounds;
	if (column < view.X - 30 || row < -30 || column > view.Width + 30 + view.X || row > view.Height + 15 + view.Y) {
		return;
	}
	// 799, not 800: the last entry is never used.
	if (VisibleCellCount < 799) {
		VisibleCells[VisibleCellCount] = cell;
		++VisibleCellCount;
	}
	cell->VisibilityChanged = false;
	Redrawing = true;
}

// gamemd 0x6D8700 TacticalClass::GetOcclusion(CellStruct const &, bool) const
char TacticalClass::GetOcclusion(CellStruct const & cell, bool fog) const
{
	// The two halves of the original differ only in the word they read
	// (AltFlags for the shroud, Flags for the fog) and its bits. The map
	// asked is the global one.
	unsigned CellClass::* const word = fog ? &CellClass::Flags : &CellClass::AltFlags;
	unsigned const anyBits = fog ? 0x3u : 0x18u;  // shroud: Mapped | NoFog
	unsigned const seenBit = fog ? 0x2u : 0x8u;   // shroud: Mapped

	CellClass const * const centre = MapClass::Instance.GetCellAt(cell);
	char result = -1;
	if ((centre->*word & anyBits) == 0) {
		result = -2;
	}
	if ((centre->*word & seenBit) == 0) {
		return result;
	}
	unsigned pattern = 0;
	for (OcclusionNeighbour const & neighbour : OcclusionNeighbours) {
		// The coordinates wrap as 16-bit values, as the original's do.
		CellStruct const at{static_cast<short>(cell.X + neighbour.X), static_cast<short>(cell.Y + neighbour.Y)};
		if ((MapClass::Instance.GetCellAt(at)->*word & seenBit) == 0) {
			pattern |= neighbour.Bit;
		}
	}
	return static_cast<char>(OcclusionFrames[pattern]);
}

// gamemd 0x6D2120 TacticalClass::HeightFromPixels(int) (?)
int TacticalClass::HeightFromPixels(int pixels)
{
	// fild pixels; fsub 0.5 (0x7E1738); fmul factor; _ftol.
	return FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(static_cast<double>(pixels), 0.5), PixelToHeightFactor));
}
