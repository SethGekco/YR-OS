// Library Gamma 7 (Ares 0.A): language-neutral string tables
// (new/misc/stringtableenhancements); gamma7.h.

#include "library/gamma7.h"

namespace Library {
namespace Gamma7 {

bool Table_Loads(int language, int loaded)
{
	// A table of the loaded ra2md.csf's language, or a neutral one (-1).
	return !In_Series() || language == -1 || language == loaded;
}

} // namespace Gamma7
} // namespace Library
