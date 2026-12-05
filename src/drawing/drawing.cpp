#include "drawing/drawing.h"

// gamemd 0x6D1A60 Drawing::DirtyAreas initializer (?)
// gamemd 0x6D1AA0 Drawing::DirtyAreas exit routine (?)
DynamicVectorClass<DirtyAreaStruct> Drawing::DirtyAreas;
Matrix3D Drawing::VoxelTransformMatrix{}; // 0x887430

bool operator==(DirtyAreaStruct const & left, DirtyAreaStruct const & right)
{
	return left.alphabool10 == right.alphabool10 && left.Rect.X == right.Rect.X && left.Rect.Y == right.Rect.Y
		&& left.Rect.Width == right.Rect.Width && left.Rect.Height == right.Rect.Height;
}

// gamemd 0x421B60 Drawing::Intersect(RectangleStruct *, RectangleStruct const &, RectangleStruct const &, int *, int *)
void Drawing::Intersect(RectangleStruct * result, RectangleStruct const & rect1, RectangleStruct const & rect2,
	int * deltaLeft, int * deltaTop)
{
	int x = rect2.X;
	int y = rect2.Y;
	int width = rect2.Width;
	int height = rect2.Height;

	// Each clip is followed by an emptiness test, so a rectangle that ends
	// up empty along the way is reported as all zeros.
	if (rect1.Width > 0 && rect1.Height > 0 && rect2.Width > 0 && rect2.Height > 0) {
		if (x < rect1.X) {
			width += x - rect1.X;
			x = rect1.X;
		}
		if (width > 0) {
			if (y < rect1.Y) {
				height += y - rect1.Y;
				y = rect1.Y;
			}
			if (height > 0) {
				if (rect1.X + rect1.Width < x + width) {
					width = rect1.X - x + rect1.Width;
				}
				if (width > 0) {
					int const bottom = rect1.Y + rect1.Height;
					if (bottom < y + height) {
						height = bottom - y;
					}
					if (height > 0) {
						if (deltaLeft != nullptr) {
							*deltaLeft += rect2.X - x;
						}
						if (deltaTop != nullptr) {
							*deltaTop += rect2.Y - y;
						}
						result->X = x;
						result->Y = y;
						result->Width = width;
						result->Height = height;
						return;
					}
				}
			}
		}
	}

	result->X = 0;
	result->Y = 0;
	result->Width = 0;
	result->Height = 0;
}

// gamemd 0x487F40 Drawing::Union(RectangleStruct *, RectangleStruct const &, RectangleStruct const &)
void Drawing::Union(RectangleStruct * result, RectangleStruct const & rect1, RectangleStruct const & rect2)
{
	if (rect1.Width < 1 || rect1.Height < 1) {
		*result = rect2;
		return;
	}
	if (rect2.Width > 0 && rect2.Height > 0) {
		int x = rect1.X;
		int y = rect1.Y;
		int width = rect1.Width;
		int height = rect1.Height;
		if (rect2.X < x) {
			width += x - rect2.X;
			x = rect2.X;
		}
		if (rect2.Y < y) {
			height += y - rect2.Y;
			y = rect2.Y;
		}
		// Quirk: when rect2 reaches further right or down, the extent is one
		// larger than it should be (the +1), so unions grow by a pixel there.
		if (x + width < rect2.X + rect2.Width) {
			width = rect2.X - x + 1 + rect2.Width;
		}
		int const bottom = rect2.Y + rect2.Height;
		if (y + height < bottom) {
			height = bottom - y + 1;
		}
		result->X = x;
		result->Y = y;
		result->Width = width;
		result->Height = height;
		return;
	}
	*result = rect1;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for DirtyAreaStruct: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x6DCC30 VectorClass<DirtyAreaStruct>::~VectorClass() (deleting)
// gamemd 0x6DCC80 DynamicVectorClass<DirtyAreaStruct>::~DynamicVectorClass() (deleting)
template VectorClass<DirtyAreaStruct>::~VectorClass();
// gamemd 0x6DC780 VectorClass<DirtyAreaStruct>::Clear()
template void VectorClass<DirtyAreaStruct>::Clear();
// gamemd 0x6DC4E0 DynamicVectorClass<DirtyAreaStruct>::Clear()
template void DynamicVectorClass<DirtyAreaStruct>::Clear();
// gamemd 0x6DC820 VectorClass<DirtyAreaStruct>::GetItemIndex(DirtyAreaStruct const *) const
// gamemd 0x6DC510 VectorClass<DirtyAreaStruct>::GetItemIndex(DirtyAreaStruct const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<DirtyAreaStruct>::GetItemIndex(DirtyAreaStruct const *) const;

#include "runtime/vectorbuilt.h"

// SetCapacity: every element of the new storage is built as zeroes first
// (runtime/vectorbuilt.h), a caller's buffer as well.

// gamemd 0x6DC660 VectorClass<DirtyAreaStruct>::SetCapacity(int, DirtyAreaStruct *)
template<>
bool VectorClass<DirtyAreaStruct>::SetCapacity(int capacity, DirtyAreaStruct * items)
{
	return Vector_SetCapacityBuilt(*this, capacity, items);
}

// gamemd 0x6DC850 DynamicVectorClass<DirtyAreaStruct>::SetCapacity(int, DirtyAreaStruct *)
template<>
bool DynamicVectorClass<DirtyAreaStruct>::SetCapacity(int capacity, DirtyAreaStruct * items)
{
	return DynamicVector_SetCapacityBuilt(*this, capacity, items);
}

// The template's bodies with the struct's own copy and comparison (the
// flag first, then the rectangle's four fields: operator== above).
// gamemd 0x6DC540 VectorClass<DirtyAreaStruct>::GetItem(int) const
template DirtyAreaStruct VectorClass<DirtyAreaStruct>::GetItem(int) const;
// gamemd 0x6DC5E0 VectorClass<DirtyAreaStruct>::operator==(VectorClass<DirtyAreaStruct> const &) const
template bool VectorClass<DirtyAreaStruct>::operator==(VectorClass<DirtyAreaStruct> const &) const;
// gamemd 0x6DC7B0 VectorClass<DirtyAreaStruct>::FindItemIndex(DirtyAreaStruct const &) const
template int VectorClass<DirtyAreaStruct>::FindItemIndex(DirtyAreaStruct const &) const;
// gamemd 0x6DC970 DynamicVectorClass<DirtyAreaStruct>::FindItemIndex(DirtyAreaStruct const &) const
template int DynamicVectorClass<DirtyAreaStruct>::FindItemIndex(DirtyAreaStruct const &) const;

#include "bitfont/bitfont.h"

// gamemd 0x4A60D0 Drawing::GetFont() (?)
BitFont * Drawing::GetFont()
{
	return BitFont::Instance;
}

// gamemd 0x4A59E0 Drawing::GetTextDimensions(RectangleStruct*, wchar_t const*, Point2D, WORD, int, int)
RectangleStruct * Drawing::GetTextDimensions(RectangleStruct * result, WideChar const * text, Point2D location,
	unsigned flags, int paddingX, int paddingY)
{
	BitFont const * const font = BitFont::Instance; // 0x89C4D0
	int const width = font->GetTextWidth(text, 0); // 0x433ED0
	int const height = font->LineHeight;           // +0x1C
	int x = location.X;
	if ((flags & 0x100) != 0) {
		x -= width / 2; // cdq, sub, sar: toward zero
	} else if ((flags & 0x200) != 0) {
		x -= width;
	}
	result->X = x - paddingX;
	result->Y = location.Y - paddingY;
	result->Width = width + paddingX * 2;
	result->Height = height + paddingY * 2;
	return result;
}

// gamemd 0x6DA980 Drawing::ClearDirtyAreas() (?)
void Drawing::ClearDirtyAreas()
{
	while (DirtyAreas.Count > 0) { // 0xB0CE88
		DirtyAreas.RemoveItem(0);
	}
}

// gamemd 0x4A5E50 Drawing::GetTextLines(wchar_t const *, int, int *, int *) (?)
int Drawing::GetTextLines(WideChar const * text, int columns, int * width, int * height)
{
	*width = 0;
	*height = 0;
	BitFont * const font = BitFont::Instance; // 0x89C4D0
	if (text == nullptr || font == nullptr) {
		return 0;
	}
	int const wide = font->GetCharacterWidth(u'W') * columns; // 0x4349B0
	font->GetTextDimension(text, width, height, wide);       // 0x433CF0
	return *height / font->LineHeight;                       // +0x1C
}
