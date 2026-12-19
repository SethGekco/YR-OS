// Library Delta 5 (Phobos 0.4.0.2): the series and the fixes 0.4.0.2
// made (docs/LIBRARIES.md "Delta 5"); delta5.h.

#include "library/delta5.h"

#include "library/library.h"

namespace Library {
namespace Delta5 {

bool In_Series()
{
	return Delta_Series() >= 5;
}

} // namespace Delta5
} // namespace Library
