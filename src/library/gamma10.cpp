#include "library/gamma10.h"

#include "library/library.h"

// Not game functions: library Gamma 10, Ares 0.E, 1.0 and 1.0p1;
// gamma10.h.

namespace Library {
namespace Gamma10 {

void Read_Ability_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Driver_Keys(WarheadTypeClass const * warhead, INIClass * ini);
void Reset_Abilities();

bool In_Series()
{
	return Gamma_Series() >= 10;
}

void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini)
{
	Read_Ability_Keys(type, ini);
	Read_Techno_Keys(type, ini);
	Read_Gunner_Keys(type, ini);
	Read_Tunnel_Keys(type, ini);
}

void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini)
{
	Read_Driver_Keys(warhead, ini);
	Read_Warhead_Durations(warhead, ini);
	Read_Relative_Damage(warhead, ini);
}

void Read_General(CCINIClass * ini)
{
	Read_Techno_General(ini);
	Read_Tunnel_Types(ini);
}

void Reset()
{
	Reset_Abilities();
	Reset_Warheads();
	Reset_Damage();
	Reset_Technos();
	Reset_Gunners();
	Reset_Movies();
	Reset_Tunnels();
}

} // namespace Gamma10
} // namespace Library
