// Library Gamma 6 (Ares 0.6 to 0.8), part A: the series, carrying Gamma 5
// to 1, chosen by name.

#include "w12n_common.h"

#include "library/gamma4.h"
#include "library/gamma5.h"
#include "library/gamma6.h"
#include "library/library.h"

#include <cstdio>

using namespace W12n;

namespace {

void TestSeries()
{
	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Check("gamma6: series 6, carrying 5 and 4", Library::Gamma_Series() == 6 && Library::Gamma6::In_Series()
		&& Library::Gamma5::In_Series() && Library::Gamma4::In_Series());
	Library::Select(Library::Id::Gamma5);
	Check("gamma5 replaces it (one series a family)", Library::Gamma_Series() == 5 && !Library::Gamma6::In_Series());
	Library::Clear();
	Check("by name", Library::Find("Gamma6") == Library::Id::Gamma6);
	Check("none", Library::Gamma_Series() == 0 && !Library::Gamma6::In_Series());
}

} // namespace

int main()
{
	TestSeries();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
