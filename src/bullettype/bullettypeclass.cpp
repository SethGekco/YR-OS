#include "bullettype/bullettypeclass.h"

#include "animtype/animtypeclass.h"
#include "map/mapclass.h"
#include "types/technotypeclass.h"  // ClassID

// gamemd 0x46C820 BulletTypeClass::PointerExpired(AbstractClass *, bool)
void BulletTypeClass::PointerExpired(AbstractClass * object, bool removed)
{
	(void)removed;
	if (object == Trailer) {
		Trailer = nullptr;
	}
}

// gamemd 0x46C4F0 BulletTypeClass::vt_entry_6C(CoordStruct *, CoordStruct *) const
CoordStruct * BulletTypeClass::vt_entry_6C(CoordStruct * dest, CoordStruct * source) const
{
	// On the global map (0x87F7E8). The floor is asked a second time when
	// the height is not above it.
	CoordStruct coord = *source;
	if (coord.Z <= MapClass::Instance.GetZPos(coord)) {
		coord.Z = MapClass::Instance.GetZPos(coord) + 1;
	}
	*dest = coord;
	return dest;
}

// gamemd 0x46C840 BulletTypeClass::SetScaledSpawnDelay(int)
void BulletTypeClass::SetScaledSpawnDelay(int delay)
{
	ScaledSpawnDelay = delay;
}

// gamemd 0x46C750 BulletTypeClass::GetClassID(ClassID *) const
long BulletTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x5AF2CE77, 0x11D20634, 0x6000A4AC, 0xB55B0508.
	*id = ClassID{0x5AF2CE77, 0x0634, 0x11D2, {0xAC, 0xA4, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}
