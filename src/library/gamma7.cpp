#include "library/gamma7.h"

#include "library/library.h"

// Not game functions: library Gamma 7, Ares 0.9 to 0.B; gamma7.h.

namespace Library {
namespace Gamma7 {

bool In_Series()
{
	return Gamma_Series() >= 7;
}

void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini)
{
	Read_Manual_Keys(type, ini);
	Read_Tag_Keys(type, ini);
}

void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini)
{
	Read_Tag_Warhead(warhead, ini);
}

void Read_General(CCINIClass * ini)
{
	Read_Tag_General(ini);
}

void Reset()
{
	Reset_Manual();
	Reset_Tags();
}

} // namespace Gamma7
} // namespace Library
