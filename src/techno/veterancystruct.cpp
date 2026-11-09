#include "techno/veterancystruct.h"

// gamemd 0x74FF30 VeterancyStruct::VeterancyStruct()
VeterancyStruct::VeterancyStruct()
	: Veterancy(0.0f)
{
}

// gamemd 0x74FF90 VeterancyStruct::IsVeteran() const
bool VeterancyStruct::IsVeteran() const
{
	// Compared against double constants in the original; the same as a float
	// compare since 1.0 and 2.0 are exact.
	return 1.0 <= Veterancy && Veterancy < 2.0;
}

// gamemd 0x750010 VeterancyStruct::IsElite() const
bool VeterancyStruct::IsElite() const
{
	return 2.0 <= Veterancy;
}

// gamemd 0x750090 VeterancyStruct::SetVeteran(bool yes)
void VeterancyStruct::SetVeteran(bool yes)
{
	Veterancy = yes ? 1.0f : 0.0f;
}

// gamemd 0x7500B0 VeterancyStruct::SetElite(bool yes)
void VeterancyStruct::SetElite(bool yes)
{
	Veterancy = yes ? 2.0f : 0.0f;
}
