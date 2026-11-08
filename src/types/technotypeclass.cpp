#include "types/technotypeclass.h"

// gamemd 0x717880 TechnoTypeClass::HasMultipleTurrets() const
bool TechnoTypeClass::HasMultipleTurrets() const
{
	return TurretCount > 0;
}
