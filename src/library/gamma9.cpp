#include "library/gamma9.h"

#include "library/library.h"

// Not game functions: library Gamma 9, Ares 0.D and 0.Dp1; gamma9.h.

namespace Library {
namespace Gamma9 {

bool In_Series()
{
	return Gamma_Series() >= 9;
}

void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini)
{
	Read_Unit_Keys(type, ini);
	Read_Building_Keys(type, ini);
}

void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini)
{
	(void)warhead;
	(void)ini;
}

void Read_General(CCINIClass * ini)
{
	Read_Building_General(ini);
	Read_Country_Keys(ini);
}

void Reset()
{
	Reset_Units();
	Reset_Buildings();
	Reset_Countries();
}

} // namespace Gamma9
} // namespace Library
