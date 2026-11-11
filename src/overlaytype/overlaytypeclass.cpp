#include "overlaytype/overlaytypeclass.h"

#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "graphics/shpstruct.h"
#include "types/technotypeclass.h"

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

// gamemd 0x5FEC30 OverlayTypeClass::GetClassID(CLSID *) const
long OverlayTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 5AF2CE79, 11D20634, 6000A4AC, B55B0508.
	*id = ClassID{0x5AF2CE79u, 0x0634, 0x11D2, {0xAC, 0xA4, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

#include "overlay/overlayclass.h"

// gamemd 0x5FE530 OverlayTypeClass::SpawnAtMapCoords(CellStruct *, HouseClass *)
bool OverlayTypeClass::SpawnAtMapCoords(CellStruct * mapCoords, HouseClass * owner)
{
	(void)owner;
	new OverlayClass(this, *mapCoords, -1);
	return true;
}

// gamemd 0x5FED00 OverlayTypeClass::GetFrameColor(ColorStruct *, int) (?)
ColorStruct * OverlayTypeClass::GetFrameColor(ColorStruct * result, int frame)
{
	SHPStruct * image = GetImage(); // slot 39
	if (image == nullptr) {
		if (CellAnim != nullptr) { // +0x29C
			image = CellAnim->GetImage();
		}
		if (image == nullptr) {
			*result = ColorStruct{0, 0, 0};
			return result;
		}
	}
	ColorStruct color;
	image->GetColor(&color, frame);
	int const index = ArrayIndex; // +0x294
	if ((index >= 0x7F && index <= 0x8A) || (index >= 0x93 && index <= 0x9E)) {
		// Red stays, green and blue change places.
		*result = ColorStruct{color.R, color.B, color.G};
	} else {
		*result = color;
	}
	return result;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for OverlayTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F0570 VectorClass<OverlayTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F05C0 DynamicVectorClass<OverlayTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<OverlayTypeClass *>::~VectorClass();
// gamemd 0x4ED140 VectorClass<OverlayTypeClass *>::operator==(VectorClass<OverlayTypeClass *> const &) const
template bool VectorClass<OverlayTypeClass *>::operator==(VectorClass<OverlayTypeClass *> const &) const;
// gamemd 0x4ED180 VectorClass<OverlayTypeClass *>::SetCapacity(int, OverlayTypeClass * *)
template bool VectorClass<OverlayTypeClass *>::SetCapacity(int, OverlayTypeClass * *);
// gamemd 0x4ED2C0 DynamicVectorClass<OverlayTypeClass *>::SetCapacity(int, OverlayTypeClass * *)
template bool DynamicVectorClass<OverlayTypeClass *>::SetCapacity(int, OverlayTypeClass * *);
// gamemd 0x4ED230 VectorClass<OverlayTypeClass *>::Clear()
template void VectorClass<OverlayTypeClass *>::Clear();
// gamemd 0x4E8C60 DynamicVectorClass<OverlayTypeClass *>::Clear()
template void DynamicVectorClass<OverlayTypeClass *>::Clear();
// gamemd 0x4ED260 VectorClass<OverlayTypeClass *>::FindItemIndex(OverlayTypeClass * const &) const
template int VectorClass<OverlayTypeClass *>::FindItemIndex(OverlayTypeClass * const &) const;
// gamemd 0x4ED370 DynamicVectorClass<OverlayTypeClass *>::FindItemIndex(OverlayTypeClass * const &) const
template int DynamicVectorClass<OverlayTypeClass *>::FindItemIndex(OverlayTypeClass * const &) const;
// gamemd 0x4ED2A0 VectorClass<OverlayTypeClass *>::GetItemIndex(OverlayTypeClass * const *) const
// gamemd 0x4E8C90 VectorClass<OverlayTypeClass *>::GetItemIndex(OverlayTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<OverlayTypeClass *>::GetItemIndex(OverlayTypeClass * const *) const;
// gamemd 0x4E8CB0 VectorClass<OverlayTypeClass *>::GetItem(int) const
template OverlayTypeClass * VectorClass<OverlayTypeClass *>::GetItem(int) const;
