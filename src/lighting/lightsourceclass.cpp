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
