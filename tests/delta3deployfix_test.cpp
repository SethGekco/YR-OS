// Library Delta 3 (Phobos 0.3.0.1), batch d-7a: the deploy fixes in
// delta3deploy.cpp. A cloaked vehicle whose deploy weapon has
// DecloakToFire= decloaks when the fire check answers "cloaked"
// (Deploy_Fire_Decloak); a mind-controlled vehicle deploying into a
// building the control cannot hold frees it (Deployed_Control, through the
// Control_Freed seam: CaptureManagerClass::FreeUnit plays the
// MindClearedSound). The hooks (Delta 2's deploy fire, UnitClass::
// TryToDeploy) are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "house/houseclass.h"
#include "library/delta1.h"
#include "library/delta3.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W12n;

namespace Library {
namespace Delta3 {
extern bool (*Control_Freed)(CaptureManagerClass *, TechnoClass *);
} // namespace Delta3
} // namespace Library

namespace {

CaptureManagerClass * freedBy = nullptr;
TechnoClass * freed = nullptr;

bool Note_Freed(CaptureManagerClass * manager, TechnoClass * techno)
{
	freedBy = manager;
	freed = techno;
	return true;
}

void TestDecloak()
{
	UnitTypeClass & tank = *new UnitTypeClass("D3DFTANK"); // kept
	FakeUnit unit;
	unit.Type = &tank;
	unit.CloakState = 2;

	Library::Clear();
	Library::Select(Library::Id::Delta2);
	// The fakes record Uncloak (TechnoClass's own body is tested elsewhere).
	Check("Delta2: stays cloaked", !Library::Delta3::Deploy_Fire_Decloak(&unit, 9) && unit.Uncloaks == 0);
	Library::Select(Library::Id::Delta3);
	Check("another answer: stays cloaked", !Library::Delta3::Deploy_Fire_Decloak(&unit, 0) && unit.Uncloaks == 0);
	Check("cloaked (9): decloaks", Library::Delta3::Deploy_Fire_Decloak(&unit, 9));
	CheckIs("once, not silently", unit.Uncloaks, 1);
	Library::Clear();
}

void TestControl()
{
	BuildingTypeClass & yard = *new BuildingTypeClass("D3DFYARD");     // kept
	BuildingTypeClass & shrine = *new BuildingTypeClass("D3DFSHRINE"); // kept
	// gamemd's BuildingTypeClass constructor: psionics-immune.
	Check("a building type is psionics-immune by default", shrine.ImmuneToPsionics);
	yard.ImmuneToPsionics = false; // ImmuneToPsionics=no
	UnitTypeClass & mcv = *new UnitTypeClass("D3DFMCV"); // kept
	HouseClass victimHouse;
	HouseClass controllerHouse;
	FakeInfantry master;
	master.Owner = &controllerHouse;
	CaptureManagerClass manager(&master, 3, false);
	master.CaptureManager = &manager;
	auto const controlled = [&](FakeUnit & vehicle) {
		vehicle.Type = &mcv;
		vehicle.Owner = &controllerHouse;
		ControlNode * const node = new ControlNode;
		node->Unit = &vehicle;
		node->OriginalOwner = &victimHouse;
		manager.ControlNodes.AddItem(node);
		vehicle.MindControlledBy = &master;
		vehicle.OriginallyOwnedByHouse = &victimHouse;
	};
	bool (*const saved)(CaptureManagerClass *, TechnoClass *) = Library::Delta3::Control_Freed;
	Library::Delta3::Control_Freed = &Note_Freed;

	FakeUnit first;
	controlled(first);
	FakeBuilding & immune = *new FakeBuilding; // kept
	immune.Type = &shrine;
	immune.Owner = &controllerHouse;
	Library::Clear();
	Library::Select(Library::Id::Delta2);
	Library::Delta1::Deployed(&first, &immune);
	Check("Delta2: kept on the immune building", !Library::Delta3::Deployed_Control(&immune) && freed == nullptr
		&& immune.MindControlledBy == &master);

	FakeUnit second;
	controlled(second);
	FakeBuilding & plain = *new FakeBuilding; // kept
	plain.Type = &yard;
	plain.Owner = &controllerHouse;
	Library::Select(Library::Id::Delta3);
	Library::Delta1::Deployed(&second, &plain);
	Check("ImmuneToPsionics=no: kept", !Library::Delta3::Deployed_Control(&plain) && freed == nullptr
		&& plain.MindControlledBy == &master);
	Check("psionics-immune (the default): freed by the controller's manager", Library::Delta3::Deployed_Control(&immune)
		&& freed == &immune && freedBy == &manager);
	freed = nullptr;
	FakeBuilding & loose = *new FakeBuilding; // kept
	loose.Type = &shrine;
	Check("not controlled: nothing", !Library::Delta3::Deployed_Control(&loose) && freed == nullptr);

	Library::Delta3::Control_Freed = saved;
	for (int i = manager.ControlNodes.Count - 1; i >= 0; --i) {
		delete manager.ControlNodes.Items[i];
		manager.ControlNodes.RemoveItem(i);
	}
	master.CaptureManager = nullptr;
	immune.MindControlledBy = nullptr;
	plain.MindControlledBy = nullptr;
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestDecloak();
	TestControl();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
