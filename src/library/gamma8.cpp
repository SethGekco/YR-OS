#include "library/gamma8.h"

#include "library/library.h"

// Not game functions: library Gamma 8, Ares 0.C and 0.Cp1; gamma8.h.

namespace Library {
namespace Gamma8 {

bool In_Series()
{
	return Gamma_Series() >= 8;
}

void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini)
{
	Read_Economy_Keys(type, ini);
	Read_Weapon_Keys(type, ini);
	Read_Promote_Keys(type, ini);
}

void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini)
{
	Read_Economy_Warhead(warhead, ini);
}

void Read_General(CCINIClass * ini)
{
	Read_Economy_General(ini);
	Read_Promote_General(ini);
}

void Reset()
{
	Reset_Economy();
	Reset_Weapons();
	Reset_Promote();
	Reset_Particles();
}

} // namespace Gamma8
} // namespace Library
