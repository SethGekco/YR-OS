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
	Read_Fake_Keys(type, ini);
	Read_Techno_Keys(type, ini);
}

void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini)
{
	Read_Warhead_Keys(warhead, ini);
}

void Read_General(CCINIClass * ini)
{
	Read_Country_Keys(ini);
	Read_AI_General(ini);
	Read_Weapons_General(ini);
	Read_Units_General(ini);
}

void Reset()
{
	Reset_Warheads();
	Reset_Spies();
	Reset_Converts();
	Reset_Builds();
	Reset_AI();
	Reset_Technos();
	Reset_Weapons();
	Reset_Units();
}

void Scenario_Cleared()
{
	Spies_Cleared();
	AI_Cleared();
	Techno_Cleared();
	Units_Cleared();
}

} // namespace Gamma11
} // namespace Library
