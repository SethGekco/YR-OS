// VERIFIES 0x55A8C0 (LocomotionClass::Shadow_Point) and VERIFIES 0x55AD10
// (LocomotionClass::Apparent_Speed). Expected values by hand from the
// pseudocode: the shadow sits TacticalClass::AdjustForZ(height) pixels down
// (height * HeightToPixelFactor, plus one from 728 leptons up, plus a half,
// truncated); the speed is the owner's GetCurrentSpeed.
#include "locomotion/locomotionclass.h"
#include "fakes.h"

#include "tactical/tacticalclass.h"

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

class SpeedyFoot : public FakeFoot
{
public:
	int GetCurrentSpeed() const override { return Speed; }
	int Speed = 0;
};

} // namespace

int main()
{
	TacticalClass::HeightToPixelFactor = 0.5;
	SpeedyFoot owner;
	LocomotionClass locomotor;
	locomotor.Link_To_Object(&owner);

	owner.Height = 100;
	Point2D shadow = locomotor.Shadow_Point();
	Check("Shadow_Point at height 100: 50.5 truncated", shadow.X == 0 && shadow.Y == 50);
	owner.Height = 728;
	shadow = locomotor.Shadow_Point();
	Check("Shadow_Point at height 728: 364 + 1 + 0.5", shadow.X == 0 && shadow.Y == 365);
	owner.Height = 0;
	shadow = locomotor.Shadow_Point();
	Check("Shadow_Point on the ground", shadow.X == 0 && shadow.Y == 0);

	Check("Apparent_Speed of a still owner", locomotor.Apparent_Speed() == 0);
	owner.Speed = 37;
	Check("Apparent_Speed follows the owner", locomotor.Apparent_Speed() == 37);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
