// Library Gamma 6 (Ares 0.8): the multiplayer super weapons option no
// longer reaches campaigns, the repair wrench hides on a building being
// warped out or cloaked, and the AI defends only against a launch. The
// hooks (the five readers of the option, TechnoClass::DrawExtras,
// SuperClass::Launch, HouseClass::Fire_SW) are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "session/sessionclass.h"

#include <cstdio>

using namespace W12n;

namespace {

void TestOption()
{
	bool const savedAllowed = Unsorted::SWAllowed;
	int const savedMode = SessionClass::Instance.GameMode;
	Unsorted::SWAllowed = false;

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	SessionClass::Instance.GameMode = 0;
	Check("gamma5: the option reaches campaigns", !Library::Gamma6::Super_Weapons_Allowed());

	Library::Select(Library::Id::Gamma6);
	Check("campaign: always allowed", Library::Gamma6::Super_Weapons_Allowed());
	SessionClass::Instance.GameMode = 5;
	Check("skirmish: the option", !Library::Gamma6::Super_Weapons_Allowed());
	Unsorted::SWAllowed = true;
	Check("skirmish: allowed", Library::Gamma6::Super_Weapons_Allowed());

	Library::Clear();
	Unsorted::SWAllowed = savedAllowed;
	SessionClass::Instance.GameMode = savedMode;
}

void TestWrench()
{
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass * const savedObserver = HouseClass::Observer;
	static BuildingTypeClass pillbox;
	HouseClass & player = *new HouseClass; // kept
	HouseClass & watcher = *new HouseClass; // kept
	HouseClass::CurrentPlayer = &player;
	HouseClass::Observer = &watcher;
	FakeBuilding & building = *new FakeBuilding; // kept
	building.Type = &pillbox;
	building.Owner = &player;
	building.CloakState = 2;

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	Check("gamma5: the wrench shows", !Library::Gamma6::Wrench_Hidden(&building));

	Library::Select(Library::Id::Gamma6);
	Check("cloaked: hidden", Library::Gamma6::Wrench_Hidden(&building));
	HouseClass::CurrentPlayer = &watcher;
	Check("cloaked: the observer sees it", !Library::Gamma6::Wrench_Hidden(&building));
	HouseClass::CurrentPlayer = &player;
	building.CloakState = 3;
	Check("uncloaking: shown", !Library::Gamma6::Wrench_Hidden(&building));
	building.CloakState = 0;
	Check("plain: shown", !Library::Gamma6::Wrench_Hidden(&building));
	building.BeingWarpedOut = true;
	Check("warped out: hidden", Library::Gamma6::Wrench_Hidden(&building));
	building.BeingWarpedOut = false;

	Library::Clear();
	HouseClass::CurrentPlayer = savedPlayer;
	HouseClass::Observer = savedObserver;
}

void TestDefence()
{
	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	int launches = Library::Gamma6::Launches();
	Check("gamma5: defended without a launch", Library::Gamma6::Defend_After(launches));

	Library::Select(Library::Id::Gamma6);
	launches = Library::Gamma6::Launches();
	Check("series: no launch, no defence", !Library::Gamma6::Defend_After(launches));
	Library::Gamma6::Note_Launch();
	Check("series: a launch, the defence", Library::Gamma6::Defend_After(launches));
	Library::Clear();
}

} // namespace

int main()
{
	World & world = *new World; // kept
	world.Reset();
	TestOption();
	TestWrench();
	TestDefence();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
