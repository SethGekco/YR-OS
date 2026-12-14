// Library Gamma 7 (Ares 0.9): a building's first owner kept through
// undeploying and deploying again (FactoryOwners=). The hooks
// (BuildingClass's undeploy, UnitClass::TryToDeploy) are checked by the
// code review.

#include "w10a_world.h"
#include "fakes.h"

#include "house/houseclass.h"
#include "library/gamma7.h"
#include "library/library.h"

#include <cstdio>

using namespace W10a;

int main()
{
	static World world;
	world.Reset();
	HouseClass & builder = *new HouseClass; // kept
	HouseClass & taker = *new HouseClass;   // kept
	FakeBuilding yard;
	yard.Owner = &taker;
	yard.InitialOwner = &builder;
	FakeUnit vehicle;
	vehicle.Owner = &taker;
	vehicle.InitialOwner = &taker;

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Library::Gamma7::Keep_Initial_Owner(&yard, &vehicle);
	Check("gamma6: the new owner", vehicle.InitialOwner == &taker);

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Library::Gamma7::Keep_Initial_Owner(&yard, &vehicle);
	Check("gamma7: the first owner kept", vehicle.InitialOwner == &builder);
	FakeBuilding again;
	again.Owner = &taker;
	again.InitialOwner = &taker;
	Library::Gamma7::Keep_Initial_Owner(&vehicle, &again);
	Check("gamma7: and on deploying", again.InitialOwner == &builder);

	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
