// Library Gamma 9 (Ares 0.D): ParaDrop.Aircraft= for map-action teams
// (Team_Drop_Plane) and the hunter seekers' skipped targets
// (Hunter_Skips). The hooks (Reinforcements::Send's plane, Gamma 6's
// Hunter_Target and Hunter_Update, Gamma 1's Unit Delivery) are checked by
// the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "library/gamma9.h"
#include "library/library.h"
#include "temporal/temporalclass.h"

#include <cstdio>

using namespace W10a;

namespace {

void TestTeams()
{
	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	Check("gamma8: PDPLANE for a team", Library::Gamma9::Team_Drop_Plane(nullptr, 7) == 7);
	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Check("gamma9: no house, the plane given", Library::Gamma9::Team_Drop_Plane(nullptr, 7) == 7);
	Library::Clear();
}

void TestHunters()
{
	FakeUnit target;
	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	target.BeingWarpedOut = true;
	Check("gamma8: warped out, hunted", !Library::Gamma9::Hunter_Skips(&target));
	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Check("gamma9: warped out, skipped", Library::Gamma9::Hunter_Skips(&target));
	target.BeingWarpedOut = false;
	Check("gamma9: a plain target, hunted", !Library::Gamma9::Hunter_Skips(&target));
	TemporalClass * const warp = reinterpret_cast<TemporalClass *>(&target); // only compared with null
	target.TemporalTargetingMe = warp;
	Check("gamma9: under a temporal weapon, skipped", Library::Gamma9::Hunter_Skips(&target));
	target.TemporalTargetingMe = nullptr;
	Check("gamma9: nothing, nothing skipped", !Library::Gamma9::Hunter_Skips(nullptr));
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestTeams();
	TestHunters();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
