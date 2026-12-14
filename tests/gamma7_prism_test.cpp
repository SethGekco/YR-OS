// Library Gamma 7 (Ares 0.9): a support beam from a prism tower that
// others feed gains a negative PrismForwarding.Intensity= (negated), as
// the supported firing beam does. The hook (Gamma2's support beam) is
// checked by the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "library/gamma7.h"
#include "library/library.h"

#include <cstdio>

using namespace W10a;

int main()
{
	static World world;
	world.Reset();

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	CheckIs("gamma6: no growth", Library::Gamma7::Support_Extra(-2, 1, 0), 0);

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	CheckIs("gamma7: a fed supporter", Library::Gamma7::Support_Extra(-2, 1, 0), 2);
	CheckIs("gamma7: the farthest", Library::Gamma7::Support_Extra(-2, 0, 0), 0);
	CheckIs("gamma7: positive as before", Library::Gamma7::Support_Extra(3, 2, 6), 6);
	CheckIs("gamma7: none", Library::Gamma7::Support_Extra(0, 2, 0), 0);

	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
