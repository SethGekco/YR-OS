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
	(void)type;
	(void)ini;
}

void Read_General(CCINIClass * ini)
{
	(void)ini;
}

void Reset()
{
}

} // namespace Gamma6
} // namespace Library
