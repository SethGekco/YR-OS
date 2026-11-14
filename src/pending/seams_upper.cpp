#include "pending/seams_upper.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x560BF0 sub_560BF0(int, int)
bool sub_560BF0(int width, int height)
{
	return Pending::Call<bool>(0x560BF0, width, height);
}

// pending 0x524CB0 InfantryTypeClass::FindOrAllocate(char const *)
InfantryTypeClass * InfantryTypeClass_FindOrAllocate(char const * name)
{
	return Pending::Call<InfantryTypeClass *>(0x524CB0, name);
}

// pending 0x4653C0 BuildingTypeClass::FindOrAllocate(char const *)
BuildingTypeClass * BuildingTypeClass_FindOrAllocate(char const * name)
{
	return Pending::Call<BuildingTypeClass *>(0x4653C0, name);
}

// pending 0x4A66D0 sub_4A66D0(Point2D *, wchar_t const *, Surface *, RectangleStruct *, Point2D *, COLORREF, COLORREF, TextPrintType, int, bool)
Point2D * sub_4A66D0(Point2D * result, WideChar const * text, Surface * surface, RectangleStruct const * rect,
	Point2D const * position, unsigned color, unsigned backColor, unsigned style, int scheme, bool unknown)
{
	return Pending::Call<Point2D *>(0x4A66D0, result, text, surface, rect, position, color, backColor, style, scheme,
		unknown);
}

} // namespace Seam
