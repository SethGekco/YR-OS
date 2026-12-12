// VERIFIES 0x4DDC40 (FootClass::IsOnBridge) and VERIFIES 0x4D8F80
// (FootClass::Mission_Revert). Expected values worked out by hand from the
// disassembly: the tunnel index is tested as a signed byte, and the last
// destination is set again only when a suspended mission came back.
#include "fakes.h"
#include "w24l_standinlocomotor.h"

#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "map/mapclass.h"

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
	// IsOnBridge. No cells: the ground is InvalidCell's everywhere (flat,
	// level 0), so ObjectClass's answer is OnBridge as it stands.
	{
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
		MapClass::InvalidCell.Level = 0;
		MapClass::InvalidCell.SlopeIndex = 0;

		FakeFoot foot;
		LentLocomotor lent(foot); // ObjectClass's answer asks its destination
		ObjectClass const & slots = foot;
		Check("bridge: a new foot is in no tunnel", foot.TubeIndex == -1);
		foot.OnBridge = true;
		Check("bridge: in no tunnel, ObjectClass's answer (on it)", slots.IsOnBridge(nullptr));
		foot.OnBridge = false;
		Check("bridge: in no tunnel, ObjectClass's answer (off it)", !slots.IsOnBridge(nullptr));
		foot.OnBridge = true;
		foot.TubeIndex = 0;
		Check("bridge: never in tunnel 0", !slots.IsOnBridge(nullptr));
		foot.TubeIndex = 127;
		Check("bridge: never in tunnel 127", !slots.IsOnBridge(nullptr));
		foot.TubeIndex = -128;
		Check("bridge: any negative index is no tunnel", slots.IsOnBridge(nullptr));
		Check("bridge: the flag is only read", foot.OnBridge);
	}

	// Mission_Revert
	{
		FakeFoot foot;
		FakeFoot target;
		FakeFoot place;
		MissionClass & slots = foot;
		foot.CurrentMission = Mission::Attack;
		foot.LastTarget = &target;
		foot.LastDestination = &place;
		Check("revert: nothing suspended", !slots.Mission_Revert() && foot.CurrentMission == Mission::Attack
			&& foot.DestinationsSet == 0 && foot.TargetsSet == 0);
		foot.SuspendedMission = Mission::Guard;
		Check("revert: the suspended mission is back", slots.Mission_Revert() && foot.CurrentMission == Mission::Guard
			&& foot.SuspendedMission == Mission::None);
		Check("revert: the last target is the target again", foot.TargetsSet == 1 && foot.LastTargetSet == &target);
		Check("revert: the last destination is the destination again", foot.DestinationsSet == 1
			&& foot.LastDestinationSet == &place && foot.LastDestination == &place);
		Check("revert: only once", !slots.Mission_Revert() && foot.DestinationsSet == 1 && foot.TargetsSet == 1);
		foot.SuspendedMission = Mission::Move;
		foot.LastDestination = nullptr;
		Check("revert: no last destination clears it", slots.Mission_Revert() && foot.DestinationsSet == 2
			&& foot.LastDestinationSet == nullptr);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
