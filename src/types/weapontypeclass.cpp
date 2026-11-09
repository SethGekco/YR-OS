#include "types/weapontypeclass.h"

#include "types/technotypeclass.h"

#include "bullettype/bullettypeclass.h"

// gamemd 0x772A90 WeaponTypeClass::AllowedThreats()
unsigned WeaponTypeClass::AllowedThreats() const
{
	// The projectile is read without a null check, as in the original.
	unsigned threats = 0;
	if (Projectile->AA) {
		threats = 0x4;   // ThreatType::Air
	}
	if (Projectile->AG) {
		threats |= 0xB8; // Infantry | Vehicles | Buildings | Fakes
	}
	return threats;
}

// gamemd 0x772C90 WeaponTypeClass::GetClassID(ClassID *) const
long WeaponTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x9FD219CA, 0x11D20F7B, 0x60007281, 0xB55B0508.
	*id = ClassID{0x9FD219CA, 0x0F7B, 0x11D2, {0x81, 0x72, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}
