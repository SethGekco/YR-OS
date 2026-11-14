// The hover locomotor's helpers (wave 11b, middle range).
// VERIFIES 0x517020 (HoverLocomotionClass::Kick)
// VERIFIES 0x515E30 (HoverLocomotionClass::HaltAndForget)
// VERIFIES 0x515E60 (HoverLocomotionClass::HaltHere)
//
// Expected values by hand from the disassembly. The size of a kick is not
// worked out: the two draws are repeated on a second generator with the
// same seed (Randomizer has its own test). SetDestination and
// UnmarkAllOccupationBits are fakes.h's recorders; SetSpeedPercentage is
// FootClass's converted body (it stores the clamped value).
#include "locomotion/hoverlocomotionclass.h"
#include "fakes.h"

#include "game/initialvalues.h"
#include "scenario/scenarioclass.h"
#include "unittype/unittypeclass.h"

#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <new>
#include "w12a_typerules.h"

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

struct TechnoArrayGuard
{
	int Count = TechnoClass::Array.Count;
	~TechnoArrayGuard()
	{
		while (TechnoClass::Array.Count > Count) {
			TechnoClass::Array.RemoveItem(TechnoClass::Array.Count - 1);
		}
	}
};

class Owner : public FakeFoot
{
public:
	Owner()
	{
		static UnitTypeClass type;
		TypePtr = &type;
	}
};

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

AbstractClass * const Somewhere = reinterpret_cast<AbstractClass *>(static_cast<std::uintptr_t>(0x0B0B));

void TestKick()
{
	TechnoArrayGuard guard;
	static ScenarioClass scenario;
	ScenarioClass * const before = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	Owner owner;
	FakeHover hover;
	hover.Link_To_Object(&owner);

	for (unsigned seed : {1u, 5u, 77u, 1234u, 99999u}) {
		new (&scenario.Random) Randomizer(seed);
		Randomizer model(seed);
		int const size = model.RandomRanged(20, 30);
		int const expected = model.RandomRanged(0, 99) < 50 ? -size : size;
		hover.unknown_bool_68 = false;
		hover.unknown_int_6C = 0;
		hover.Kick();
		Check("kick: flag set", hover.unknown_bool_68);
		Check("kick: size and sign", hover.unknown_int_6C == expected);
		Check("kick: 20..30 either way", (hover.unknown_int_6C >= 20 && hover.unknown_int_6C <= 30)
			|| (hover.unknown_int_6C <= -20 && hover.unknown_int_6C >= -30));
		// Two draws were taken.
		model = Randomizer(seed);
		model.RandomRanged(20, 30);
		model.RandomRanged(0, 99);
		Check("kick: two draws", scenario.Random.RandomRanged(0, 1000000) == model.RandomRanged(0, 1000000));
	}
	ScenarioClass::Instance = before;
}

void TestHalts()
{
	TechnoArrayGuard guard;
	Owner owner;
	FakeHover hover;
	hover.Link_To_Object(&owner);

	// HaltAndForget: no destination (null), speeds 0, percentage 0.
	owner.Destination = Somewhere;
	owner.SpeedPercentage = 0.75;
	hover.MaxSpeed = 3.0;
	hover.CurrentSpeed = 2.5;
	hover.HeadToCoord = CoordStruct{300, 400, 0};
	int const destinations = owner.DestinationsSet;
	hover.HaltAndForget();
	Check("forget: SetDestination once, with null", owner.DestinationsSet == destinations + 1 && owner.LastDestinationSet == nullptr);
	Check("forget: speeds 0", hover.MaxSpeed == 0.0 && hover.CurrentSpeed == 0.0);
	Check("forget: percentage 0", owner.SpeedPercentage == 0.0);
	Check("forget: HeadToCoord kept, nothing unmarked", Same(hover.HeadToCoord, CoordStruct{300, 400, 0}) && owner.Unmarks == 0);
	Check("forget: other speeds kept", hover.BoostSpeed == 1.0);

	// HaltHere with a coordinate to head to: unmarked there, then zero.
	owner.SpeedPercentage = 0.5;
	hover.MaxSpeed = 4.0;
	hover.CurrentSpeed = 1.0;
	hover.HaltHere();
	Check("here: speeds 0", hover.MaxSpeed == 0.0 && hover.CurrentSpeed == 0.0);
	Check("here: percentage 0", owner.SpeedPercentage == 0.0);
	Check("here: the old head-to cell unmarked", owner.Unmarks == 1 && Same(owner.LastUnmarked, CoordStruct{300, 400, 0}));
	Check("here: HeadToCoord zero", Same(hover.HeadToCoord, CoordStruct{0, 0, 0}));
	Check("here: no destination set", owner.DestinationsSet == destinations + 1);

	// Again, with nothing to head to: nothing unmarked.
	hover.MaxSpeed = 1.0;
	hover.HaltHere();
	Check("here: unset HeadToCoord, nothing unmarked", owner.Unmarks == 1 && hover.MaxSpeed == 0.0);

	// Only X set still counts as set.
	hover.HeadToCoord = CoordStruct{0, 0, 7};
	hover.HaltHere();
	Check("here: Z alone counts", owner.Unmarks == 2 && Same(owner.LastUnmarked, CoordStruct{0, 0, 7})
		&& Same(hover.HeadToCoord, CoordStruct{0, 0, 0}));
	owner.Destination = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // unit types die announcing themselves to the rules (0x748190)
	TestKick();
	TestHalts();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
