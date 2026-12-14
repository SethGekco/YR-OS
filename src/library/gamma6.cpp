#include "library/gamma6.h"

#include "library/library.h"

// Not game functions: library Gamma 6, Ares 0.6 to 0.8; gamma6.h.

namespace Library {
namespace Gamma6 {

bool In_Series()
{
	return Gamma_Series() >= 6;
}

void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini)
{
	Read_Tag_Keys(type, ini);
	Read_Return_Keys(type, ini);
	Read_Factory_Keys(type, ini);
}

void Read_General(CCINIClass * ini)
{
	Read_Return_General(ini);
}

void Reset()
{
	Reset_Tags();
	Reset_Return();
	Reset_Factory();
	Reset_Projectiles();
	Reset_Defaults();
}

} // namespace Gamma6
} // namespace Library
