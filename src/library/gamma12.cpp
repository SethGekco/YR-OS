#include "library/gamma12.h"

#include "library/library.h"

// Not game functions: library Gamma 12, Ares 3.0 and 3.0p1; gamma12.h.

namespace Library {
namespace Gamma12 {

bool In_Series()
{
	return Gamma_Series() >= 12;
}

bool Single_Team()
{
	return In_Series();
}

void Read_General(CCINIClass * ini)
{
	Read_Harvest_General(ini);
}

void Reset()
{
	Reset_Warheads();
	Reset_Technos();
	Reset_Harvests();
	Reset_Bases();
	Reset_Weapons();
	Reset_Radials();
	Reset_Fixes();
	Reset_Supers();
	Reset_Super_AI();
	Reset_Battery();
	Reset_Kinds();
	Reset_Events();
	Reset_Actions();
}

} // namespace Gamma12
} // namespace Library
