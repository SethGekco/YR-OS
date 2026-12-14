// Library Gamma 7 (Ares 0.9): Abductor=, KillDriver= and the urban combat
// occupant damage on direct hits only: the projectile's target, burst
// within half a cell of it (a building: on one of its cells). The hooks
// (Gamma2::Abduct, Gamma2::Kill_Driver, Gamma1::Pass_Through) are checked
// by the code review.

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
	FakeUnit tank;
	tank.Location = CoordStruct{10 * 256 + 128, 12 * 256 + 128, 0};
	FakeUnit other;
	other.Location = tank.Location;
	TypedFakeBullet shell;
	shell.Target = &tank;
	shell.Location = CoordStruct{tank.Location.X + 100, tank.Location.Y - 60, 0};

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Check("gamma6: no test", !Library::Gamma7::Glancing(nullptr, &tank));

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Check("gamma7: a short miss is a direct hit", !Library::Gamma7::Glancing(&shell, &tank));
	Check("gamma7: not on another object", Library::Gamma7::Glancing(&shell, &other));
	Check("gamma7: without a projectile", Library::Gamma7::Glancing(nullptr, &tank));
	shell.Location = CoordStruct{tank.Location.X + 200, tank.Location.Y, 0};
	Check("gamma7: a wide miss", Library::Gamma7::Glancing(&shell, &tank));
	shell.Target = nullptr;

	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
