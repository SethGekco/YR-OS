// Library Gamma 9 (Ares 0.D and 0.Dp1, series A9): the series is chosen
// by name, answers 9, and carries Gamma 8 to 1.

#include "library/gamma1.h"
#include "library/gamma8.h"
#include "library/gamma9.h"
#include "library/library.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	Check("by name", Library::Find("gamma9") == Library::Id::Gamma9);
	Library::Clear();
	Check("none: not in the series", !Library::Gamma9::In_Series() && Library::Gamma_Series() == 0);
	Library::Select(Library::Id::Gamma8);
	Check("gamma8: series 8, not 9", Library::Gamma_Series() == 8 && !Library::Gamma9::In_Series());
	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Check("gamma9: series 9", Library::Gamma_Series() == 9 && Library::Gamma9::In_Series());
	Check("gamma9 carries gamma 8 to 1", Library::Gamma8::In_Series() && Library::Gamma1::In_Series());
	Check("gamma9: an Ares series, no RockPatch or NPatch", Library::Alpha_Series() == 0 && Library::Beta_Series() == 0);
	Library::Clear();
	Check("cleared", !Library::Gamma9::In_Series());
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
