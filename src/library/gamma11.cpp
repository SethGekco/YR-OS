#include "library/gamma11.h"

#include "library/library.h"

// Not game functions: library Gamma 11, Ares 2.0 and 2.0p1; gamma11.h.

namespace Library {
namespace Gamma11 {

bool In_Series()
{
	return Gamma_Series() >= 11;
}

void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini)
{
	Read_Type_Keys(type, ini);
	Read_Spy_Keys(type, ini);
	Read_Convert_Keys(type, ini);
	Read_Build_Keys(type, ini);
}

void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini)
{
	Read_Warhead_Keys(warhead, ini);
}

void Read_General(CCINIClass * ini)
{
	Read_Country_Keys(ini);
}

void Reset()
{
	Reset_Warheads();
	Reset_Spies();
	Reset_Converts();
	Reset_Builds();
}

void Scenario_Cleared()
{
	Spies_Cleared();
}

} // namespace Gamma11
} // namespace Library
