#include "lighting/lightsourceclass.h"

DynamicVectorClass<LightSourceClass *> LightSourceClass::Array;

// gamemd 0x554760 LightSourceClass::LightSourceClass(int, int, int, int, int, int, int, int)
LightSourceClass::LightSourceClass(int x, int y, int z, int visibility, int intensity, int red, int green, int blue)
{
	LightIntensity = intensity;
	LightTint[0] = red;
	LightTint[1] = green;
	LightTint[2] = blue;
	DetailLevel = 2;
	Location.X = x;
	Location.Y = y;
	Location.Z = z;
	LightVisibility = visibility;
	Activated = false;
	Array.AddItem(this); // inlined in the original
}

// gamemd 0x555080 LightSourceClass::GetClassID(ClassID *) const
long LightSourceClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords 0x6F9C48F0, 0x11D21207, 0x60007481, 0xB55B0508.
	*id = ClassID{0x6F9C48F0, 0x1207, 0x11D2, {0x81, 0x74, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

// gamemd 0x555070 LightSourceClass::ComputeCRC(CRCEngine &) const
void LightSourceClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
}

// w7b vector instantiations. The executable holds these members of the
// vector templates as functions of their own next to LightSourceClass; each
// is, instruction for instruction after renaming, the template body
// converted in runtime/vectorclass.h (SetCapacity 0x40B9A0 / 0x477E10,
// Clear 0x477D20 / 0x40B640, FindItemIndex 0x40BB90, the constructor
// 0x477BE0), compared mechanically on the pseudocode.
// gamemd 0x555300 VectorClass<LightSourceClass *>::SetCapacity(int, LightSourceClass * *)
template bool VectorClass<LightSourceClass *>::SetCapacity(int, LightSourceClass * *);
// gamemd 0x5553B0 VectorClass<LightSourceClass *>::Clear()
template void VectorClass<LightSourceClass *>::Clear();
// gamemd 0x555440 DynamicVectorClass<LightSourceClass *>::SetCapacity(int, LightSourceClass * *)
template bool DynamicVectorClass<LightSourceClass *>::SetCapacity(int, LightSourceClass * *);
// gamemd 0x555200 DynamicVectorClass<LightSourceClass *>::Clear()
template void DynamicVectorClass<LightSourceClass *>::Clear();
// gamemd 0x5554F0 DynamicVectorClass<LightSourceClass *>::FindItemIndex(LightSourceClass * const &) const
template int DynamicVectorClass<LightSourceClass *>::FindItemIndex(LightSourceClass * const &) const;
// gamemd 0x555560 VectorClass<LightSourceClass::PendingCellClass *>::SetCapacity(int, LightSourceClass::PendingCellClass * *)
template bool VectorClass<LightSourceClass::PendingCellClass *>::SetCapacity(int, LightSourceClass::PendingCellClass * *);
// gamemd 0x555610 VectorClass<LightSourceClass::PendingCellClass *>::Clear()
template void VectorClass<LightSourceClass::PendingCellClass *>::Clear();
// gamemd 0x5556A0 DynamicVectorClass<LightSourceClass::PendingCellClass *>::SetCapacity(int, LightSourceClass::PendingCellClass * *)
template bool DynamicVectorClass<LightSourceClass::PendingCellClass *>::SetCapacity(int, LightSourceClass::PendingCellClass * *);
// gamemd 0x555260 DynamicVectorClass<LightSourceClass::PendingCellClass *>::Clear()
template void DynamicVectorClass<LightSourceClass::PendingCellClass *>::Clear();
// gamemd 0x555750 DynamicVectorClass<LightSourceClass::PendingCellClass *>::FindItemIndex(LightSourceClass::PendingCellClass * const &) const
template int DynamicVectorClass<LightSourceClass::PendingCellClass *>::FindItemIndex(LightSourceClass::PendingCellClass * const &) const;
