#include "overlaytype/overlaytypeclass.h"

#include "cell/cellclass.h"

DynamicVectorClass<OverlayTypeClass *> OverlayTypeClass::Array;
OverlayTypeClass **& OverlayTypeClass::ArrayItems = OverlayTypeClass::Array.Items;
int & OverlayTypeClass::ArrayCount = OverlayTypeClass::Array.Count;

// Unmarked: the loading path; the INI constructor (not converted) is the
// one the executable has.
OverlayTypeClass::OverlayTypeClass()
	: Land(LandType::Clear)
{
}

// gamemd 0x5FE4C0 OverlayTypeClass::GetFoundationData(bool) const
CellStruct * OverlayTypeClass::GetFoundationData(bool includeBib) const
{
	(void)includeBib;
	static CellStruct data[2] = {{0, 0}, {0x7FFF, 0x7FFF}};
	return data;
}
