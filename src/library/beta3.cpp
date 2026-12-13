#include "library/beta3.h"

#include "library/library.h"

// Not game functions: library Beta 3 (NPatch AE); beta3.h.

namespace Library {
namespace Beta3 {

bool In_Series()
{
	return Beta_Series() >= 3;
}

void Reset()
{
	Reset_Sides();
	Reset_Eva();
	Reset_Mod();
}

} // namespace Beta3
} // namespace Library
