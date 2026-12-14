// Library Gamma 7 (Ares 0.9, Type 1): the house's threat estimates
// adjusted only inside their grid; the AI's psychic dominator and genetic
// mutator count no cloaked object. The hooks (HouseClass::
// AdjustThreatPosed, Fire_PsyDom, Fire_GenMutator) are checked by the
// code review.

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
	FakeUnit hidden;
	hidden.CloakState = 2;
	FakeUnit seen;
	seen.CloakState = 0;
	FakeBuilding faded;
	faded.Translucency = 0xF;

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Check("gamma6: every cell", !Library::Gamma7::Threat_Cell_Skipped(-1, 16900));
	Check("gamma6: cloaked counted", !Library::Gamma7::Hidden_Target(&hidden));

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Check("gamma7: before the grid", Library::Gamma7::Threat_Cell_Skipped(-1, 16900));
	Check("gamma7: past it", Library::Gamma7::Threat_Cell_Skipped(16900, 16900));
	Check("gamma7: inside", !Library::Gamma7::Threat_Cell_Skipped(16899, 16900));
	Check("gamma7: cloaked not counted", Library::Gamma7::Hidden_Target(&hidden));
	Check("gamma7: a hidden building", Library::Gamma7::Hidden_Target(&faded));
	Check("gamma7: a seen one counted", !Library::Gamma7::Hidden_Target(&seen));

	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
