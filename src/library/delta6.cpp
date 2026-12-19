// Library Delta 6 (Phobos 0.5): the series (docs/LIBRARIES.md "Delta 6");
// delta6.h.

#include "library/delta6.h"

#include "library/library.h"

namespace Library {
namespace Delta6 {

bool In_Series()
{
	return Delta_Series() >= 6;
}

} // namespace Delta6
} // namespace Library
