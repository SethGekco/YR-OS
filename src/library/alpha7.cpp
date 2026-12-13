#include "library/alpha7.h"

#include "library/library.h"

// Not game functions: library Alpha 7 (alpha7.h).

namespace Library {
namespace Alpha7 {

bool Renamed()
{
	return Alpha_Series() >= 7;
}

char const * Key(char const * old, char const * renamed)
{
	return Renamed() ? renamed : old;
}

void Reset()
{
	Reset_UI();
	Reset_Cursors();
	Reset_Supers();
	Reset_Colors();
	Reset_Side();
	Reset_Tools();
}

} // namespace Alpha7
} // namespace Library
