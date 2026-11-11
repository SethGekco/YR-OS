// VERIFIES 0x70F820
// VERIFIES 0x70E360
// VERIFIES 0x734270
// VERIFIES 0x70F820 (TechnoClass::GetOriginalOwner), 0x70E360
// (GetEffectTintIntensity) and 0x734270 (ClearSidebarTabObject). Expected
// values worked out by hand from the pseudocode.
#include "capture/capturemanagerclass.h"
#include "fakes.h"
#include "game/globals.h"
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

class PlainTechno : public FakeTechno
{
public:
	TechnoTypeClass * GetTechnoType() const override { return nullptr; }
	WeaponStruct * GetWeapon(int) override { return nullptr; }
};

} // namespace

int main()
{
	HouseClass * owner = reinterpret_cast<HouseClass *>(0x100);
	HouseClass * before = reinterpret_cast<HouseClass *>(0x200);
	HouseClass * recorded = reinterpret_cast<HouseClass *>(0x300);
	HouseClass * controllingHouse = reinterpret_cast<HouseClass *>(0x400);

	PlainTechno techno{};
	techno.Owner = owner;
	Check("plain owner", techno.GetOriginalOwner() == owner);

	// House-level mind control: the house it was owned by before.
	techno.MindControlledByHouse = controllingHouse;
	techno.OriginallyOwnedByHouse = before;
	Check("owned before house control", techno.GetOriginalOwner() == before);

	// Object mind control wins: the controller's capture manager's record.
	PlainTechno controller{};
	CaptureManagerClass manager;
	ControlNode node;
	node.Unit = &techno;
	node.OriginalOwner = recorded;
	ControlNode other;
	other.Unit = &controller;
	other.OriginalOwner = owner;
	ControlNode * nodes[2] = {&other, &node};
	manager.ControlNodes.SetCapacity(2, nodes);
	manager.ControlNodes.Count = 2;
	controller.CaptureManager = &manager;
	techno.MindControlledBy = &controller;
	Check("recorded owner under mind control", techno.GetOriginalOwner() == recorded);
	node.Unit = nullptr;
	Check("no record gives null", techno.GetOriginalOwner() == nullptr);
	manager.ControlNodes.SetCapacity(0);
	// The controller's destructor would delete the manager on the stack.
	controller.CaptureManager = nullptr;

	// GetEffectTintIntensity: the airstrike curve over the invulnerability
	// one. Stage 2 of either is a flat 0x200/256 = 2x.
	techno.IronTintStage = 2;
	techno.AirstrikeTintStage = 0;
	Check("iron only", techno.GetEffectTintIntensity(100) == 200);
	techno.AirstrikeTintStage = 2;
	Check("both doubled", techno.GetEffectTintIntensity(100) == 400);
	techno.IronTintStage = 0;
	Check("airstrike only", techno.GetEffectTintIntensity(100) == 200);
	techno.IronTintStage = 2;
	Check("capped at 2000 each", techno.GetEffectTintIntensity(1500) == 2000);

	// ClearSidebarTabObject.
	PlainTechno a{};
	PlainTechno b{};
	TechnoClass::SidebarTabObjects[0] = &a;
	TechnoClass::SidebarTabObjects[1] = &b;
	TechnoClass::ClearSidebarTabObject(&techno);
	Check("unknown object changes nothing", TechnoClass::SidebarTabObjects[0] == &a && TechnoClass::SidebarTabObjects[1] == &b);
	TechnoClass::ClearSidebarTabObject(&b);
	Check("second slot cleared", TechnoClass::SidebarTabObjects[0] == &a && TechnoClass::SidebarTabObjects[1] == nullptr);
	TechnoClass::SidebarTabObjects[1] = &a;
	TechnoClass::ClearSidebarTabObject(&a);
	Check("first slot cleared first only", TechnoClass::SidebarTabObjects[0] == nullptr && TechnoClass::SidebarTabObjects[1] == &a);
	TechnoClass::SidebarTabObjects[0] = &b;
	TechnoClass::ClearSidebarTabObject(nullptr);
	Check("null clears both", TechnoClass::SidebarTabObjects[0] == nullptr && TechnoClass::SidebarTabObjects[1] == nullptr);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
