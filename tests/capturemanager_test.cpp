// VERIFIES 0x4722A0 (CaptureManagerClass::CannotControlAnyMore),
// VERIFIES 0x4722C0 (IsControllingSomething), VERIFIES 0x4722D0
// (GetControlledCount), VERIFIES 0x4722F0 (GetOriginalOwner),
// VERIFIES 0x4717D0 (the constructor) and VERIFIES 0x4726C0 (IsOverloading). Expected
// values worked out by hand from the pseudocode.
#include "capture/capturemanagerclass.h"
#include "fakes.h"

#include "house/houseclass.h"
#include "techno/technoclass.h"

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

// TechnoClass is abstract; the test only needs addresses.
class Techno : public FakeTechno
{
public:
	TechnoTypeClass * GetTechnoType() const override { return nullptr; }
	WeaponStruct * GetWeapon(int) override { return nullptr; }
};

} // namespace

int main()
{
	Techno unitA;
	Techno unitB;
	HouseClass houseA;
	HouseClass houseB;
	HouseClass houseC;
	ControlNode nodeA{&unitA, &houseA, {}};
	ControlNode nodeB{&unitB, &houseB, {}};
	ControlNode nodeA2{&unitA, &houseC, {}};

	CaptureManagerClass manager;
	manager.MaxControlNodes = 2;
	Check("nothing controlled", !manager.IsControllingSomething() && manager.GetControlledCount() == 0);
	Check("room for more", !manager.CannotControlAnyMore());
	Check("unknown unit has no original owner", manager.GetOriginalOwner(&unitA) == nullptr);

	manager.ControlNodes.AddItem(&nodeA);
	Check("one controlled", manager.IsControllingSomething() && manager.GetControlledCount() == 1 && !manager.CannotControlAnyMore());
	Check("original owner found", manager.GetOriginalOwner(&unitA) == &houseA);
	manager.ControlNodes.AddItem(&nodeB);
	Check("at the limit", manager.CannotControlAnyMore());
	manager.InfiniteMindControl = true;
	Check("infinite control never fills", !manager.CannotControlAnyMore());
	manager.InfiniteMindControl = false;
	manager.ControlNodes.AddItem(&nodeA2);
	Check("over the limit", manager.CannotControlAnyMore() && manager.GetControlledCount() == 3);
	Check("searched from the end: the later node wins", manager.GetOriginalOwner(&unitA) == &houseC);
	Check("other unit", manager.GetOriginalOwner(&unitB) == &houseB);

	// Constructor
	{
		Techno owner;
		CaptureManagerClass * manager = new CaptureManagerClass(&owner, 3, true);
		Check("constructor fields", manager->Owner == &owner && manager->MaxControlNodes == 3 && manager->InfiniteMindControl
			&& !manager->OverloadDeathSoundPlayed && manager->OverloadPipState == 0 && manager->OverloadDamageDelay == 0x1E
			&& manager->ControlNodes.Count == 0 && manager->ControlNodes.Items == nullptr && manager->ControlNodes.CapacityIncrement == 10);
		// The default-constructed manager above registered too (0x471890).
		Check("constructor registers", CaptureManagerClass::Array.Count == 2 && CaptureManagerClass::Array.Items[1] == manager);

		// IsOverloading
		bool pip = false;
		Check("not over the maximum: not overloading", !manager->IsOverloading(&pip) && !pip);
		ControlNode nodes[4];
		ControlNode * nodePointers[4] = {&nodes[0], &nodes[1], &nodes[2], &nodes[3]};
		manager->ControlNodes.SetCapacity(4, nodePointers);
		manager->ControlNodes.Count = 4;
		Check("over the maximum with infinite control: overloading, pip off", manager->IsOverloading(&pip) && !pip);
		manager->OverloadPipState = 2;
		Check("pip state passed out", manager->IsOverloading(&pip) && pip);
		manager->InfiniteMindControl = false;
		pip = true;
		Check("finite control never overloads (pip untouched)", !manager->IsOverloading(&pip) && pip);
		manager->ControlNodes.Count = 0;
		manager->ControlNodes.SetCapacity(0);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
