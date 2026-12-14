#include "library/gamma12.h"

#include "library/library.h"

// Not game functions: library Gamma 12, Ares 3.0 and 3.0p1; gamma12.h.

namespace Library {
namespace Gamma12 {

bool In_Series()
{
	return Gamma_Series() >= 12;
}

void Reset()
{
	Reset_Warheads();
	Reset_Technos();
}

} // namespace Gamma12
} // namespace Library
