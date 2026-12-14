// Library Gamma 8 (Ares 0.C and 0.Cp1, series A8): the series is chosen
// by name, answers 8, and carries Gamma 7 to 1.

#include "library/gamma1.h"
#include "library/gamma7.h"
#include "library/gamma8.h"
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
	Check("by name", Library::Find("gamma8") == Library::Id::Gamma8);
	Library::Clear();
	Check("none: not in the series", !Library::Gamma8::In_Series() && Library::Gamma_Series() == 0);
	Library::Select(Library::Id::Gamma7);
	Check("gamma7: series 7, not 8", Library::Gamma_Series() == 7 && !Library::Gamma8::In_Series());
	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	Check("gamma8: series 8", Library::Gamma_Series() == 8 && Library::Gamma8::In_Series());
	Check("gamma8 carries gamma 7 to 1", Library::Gamma7::In_Series() && Library::Gamma1::In_Series());
	Check("gamma8: an Ares series, no RockPatch or NPatch", Library::Alpha_Series() == 0 && Library::Beta_Series() == 0);
	Library::Clear();
	Check("cleared", !Library::Gamma8::In_Series());
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
