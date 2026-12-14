// Library Gamma 7 (Ares 0.9 to 0.B, series A7): the series is chosen by
// name, answers 7, and carries Gamma 6 to 1.

#include "library/gamma1.h"
#include "library/gamma6.h"
#include "library/gamma7.h"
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
	Check("by name", Library::Find("gamma7") == Library::Id::Gamma7);
	Library::Clear();
	Check("none: not in the series", !Library::Gamma7::In_Series() && Library::Gamma_Series() == 0);
	Library::Select(Library::Id::Gamma6);
	Check("gamma6: series 6, not 7", Library::Gamma_Series() == 6 && !Library::Gamma7::In_Series());
	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Check("gamma7: series 7", Library::Gamma_Series() == 7 && Library::Gamma7::In_Series());
	Check("gamma7 carries gamma 6 to 1", Library::Gamma6::In_Series() && Library::Gamma1::In_Series());
	Check("gamma7: an Ares series, no RockPatch or NPatch", Library::Alpha_Series() == 0 && Library::Beta_Series() == 0);
	Library::Clear();
	Check("cleared", !Library::Gamma7::In_Series());
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
