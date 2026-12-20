#include "library/beta3.h"

#include "library/library.h"

// Not game functions: library Beta 3 (NPatch AE); beta3.h.

namespace Library {
namespace Beta3 {

bool In_Series()
{
	// AE, and NPExt on AE (Beta 5); not NPExt on SE (4) or NPSE 2.0 (6).
	return Beta_Series() == 3 || Beta_Series() == 5;
}

void Reset()
{
	Reset_Sides();
	Reset_Eva();
	Reset_Mod();
}

} // namespace Beta3
} // namespace Library
