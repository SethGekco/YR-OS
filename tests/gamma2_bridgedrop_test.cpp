// Library Gamma 2 (Ares 0.2p1): "bridges jammed by tank paradrop", as
// modelled: a vehicle's OnBridge is cleared before a parachute drop.

#include "w10a_world.h"
#include "fakes.h"

#include "library/gamma2.h"
#include "library/library.h"

#include <cstdio>

using namespace W10a;

namespace {

void TestBridgeDrop()
{
	FakeUnit unit;
	FakeInfantry trooper;
	auto const reset = [&]() {
		unit.OnBridge = true;
		trooper.OnBridge = true;
	};

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	reset();
	Library::Gamma2::Drop_Off_Bridge(&unit);
	Check("gamma1: gamemd's flag kept", unit.OnBridge);

	Library::Select(Library::Id::Gamma2);
	reset();
	Library::Gamma2::Drop_Off_Bridge(&unit);
	Library::Gamma2::Drop_Off_Bridge(&trooper);
	Check("a vehicle's flag cleared", !unit.OnBridge);
	Check("infantry keep gamemd's", trooper.OnBridge);
	Library::Gamma2::Drop_Off_Bridge(nullptr);
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestBridgeDrop();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
