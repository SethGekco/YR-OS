// Library Gamma 11 (Ares 2.0 and 2.0p1, series A11): the series is
// chosen by name, answers 11, and carries Gamma 10 to 1.

#include "library/gamma1.h"
#include "library/gamma10.h"
#include "library/gamma11.h"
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
	Check("by name", Library::Find("gamma11") == Library::Id::Gamma11);
	Check("gamma1 still its own", Library::Find("gamma1") == Library::Id::Gamma1);
	Library::Clear();
	Check("none: not in the series", !Library::Gamma11::In_Series() && Library::Gamma_Series() == 0);
	Library::Select(Library::Id::Gamma10);
	Check("gamma10: series 10, not 11", Library::Gamma_Series() == 10 && !Library::Gamma11::In_Series());
	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	Check("gamma11: series 11", Library::Gamma_Series() == 11 && Library::Gamma11::In_Series());
	Check("gamma11 carries gamma 10 to 1", Library::Gamma10::In_Series() && Library::Gamma1::In_Series());
	Check("gamma11: an Ares series, no RockPatch or NPatch", Library::Alpha_Series() == 0 && Library::Beta_Series() == 0);
	Library::Clear();
	Check("cleared", !Library::Gamma11::In_Series());
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
