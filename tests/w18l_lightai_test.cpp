// BuildingLightClass's logic frame (wave 18, lower range), on the small
// world of w10a_world.h. Expected values by hand from the disassembly of
// 0x4361D0. The places are checked where the turn is by 0 (the game's
// cosine 1 and sine 0, as w11y_light_test uses) or the offset is zero, so
// the float matrix work is exact; the sweep's speed and acceleration
// follow the chopped double arithmetic (FPU). The event is seen through a
// semi-persistent tag with two instances whose one trigger waits for
// event 35: raising it detaches the tag from the building
// (TagClass::RaiseEvent lets it go, ObjectClass::AttachTrigger), any other
// event leaves it. Distances: the stray step is 0 within
// SpotlightLocationRadius (1000) of the owner, else (d - 1000) / 100
// with a movement radius of 2000; the seeing radius is that step x
// 5.973333333333333 truncated, plus 30 and SpotlightRadius (175). The
// game's square root is approximate (Math::sqrt), so no distance is
// tested within a lepton or two of a limit.
// VERIFIES 0x4361D0
#include "w10a_world.h"

#include "buildinglight/buildinglightclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

World * worldPointer = nullptr;

bool Same(CoordStruct const & a, int x, int y, int z)
{
	return a.X == x && a.Y == y && a.Z == z;
}

// A light whose removal is counted.
struct Light : BuildingLightClass
{
	void UnInit() override { ++UnInits; }
	int UnInits = 0;
};

// The owner: a building whose power the test sets; at its Location.
struct Tower : FakeBuilding
{
	bool IsPowerOnline() const override { return Powered; }
	CoordStruct * GetCoords(CoordStruct * result) const override
	{
		*result = Location;
		return result;
	}
	bool Powered = true;
};

template<class Base>
struct At : Base
{
	CoordStruct * GetCoords(CoordStruct * result) const override
	{
		*result = this->Location;
		return result;
	}
};

using Walker = At<FakeUnit>;
using Soldier = At<FakeInfantry>;

struct Scene
{
	Scene()
	{
		RulesClass & rules = *RulesClass::Instance;
		rules.SpotlightMovementRadius = 2000;
		rules.SpotlightLocationRadius = 1000;
		rules.SpotlightSpeed = 0.05;
		rules.SpotlightAcceleration = 0.005;
		rules.SpotlightAngle = 20.0;
		rules.SpotlightRadius = 175;
		house = new HouseClass; // kept: the executable's houses live on
		house->ArrayIndex = 0;
		enemy = new HouseClass;
		enemy->ArrayIndex = 1;
		tower.Owner = house;
		tower.IsAlive = true;
		tower.Location = CoordStruct{3 * 256 + 128, 3 * 256 + 128, 0};
		// The tag: semi-persistent, two instances, one trigger on event 35.
		tagType.Persistence = 1;
		event.EventKind = 0x23;
		triggerType.FirstEvent = &event;
		trigger.Type = &triggerType;
		trigger.Enabled = true;
		tag.Type = &tagType;
		tag.FirstTrigger = &trigger;
	}

	// The tag attached to the tower again (two instances).
	void Tag()
	{
		tower.AttachedTag = &tag;
		tag.InstanceCount = 2;
		trigger.OccuredEvents = 0;
	}
	bool Raised() const { return tower.AttachedTag == nullptr && tag.InstanceCount == 1; }

	HouseClass * house = nullptr;
	HouseClass * enemy = nullptr;
	Tower tower;
	TagTypeClass tagType;
	TEventClass event;
	TriggerTypeClass triggerType;
	TriggerClass trigger;
	TagClass tag;
};

// A light of `scene`'s tower in `mode`, at (x, y).
void Prepare(Light & light, Scene & s, SpotlightBehaviour mode, int x, int y)
{
	light.OwnerObject = &s.tower;
	light.BehaviourMode = mode;
	light.Location = CoordStruct{x, y, 0};
	light.Origin = CoordStruct{x, y, 0};
	light.Destination = CoordStruct{x, y, 0};
	light.Speed = 0.0;
	light.Acceleration = 0.0;
	light.Direction = false;
	light.FollowingObject = nullptr;
	light.UnInits = 0;
}

void TestGone(Scene & s)
{
	Light light;
	Prepare(light, s, SpotlightBehaviour::Sweep, 900, 900);
	light.OwnerObject = nullptr;
	light.Update();
	Check("no owner: removed, not moved", light.UnInits == 1 && Same(light.Location, 900, 900, 0)
		&& light.Speed == 0.0);
	Prepare(light, s, SpotlightBehaviour::Sweep, 900, 900);
	s.tower.IsAlive = false;
	light.Update();
	Check("a dead owner: removed", light.UnInits == 1 && light.Speed == 0.0);
	s.tower.IsAlive = true;

	Prepare(light, s, SpotlightBehaviour::None, 900, 900);
	light.Origin = CoordStruct{100, 100, 0};
	light.Update();
	Check("none: where it is", light.UnInits == 0 && Same(light.Location, 900, 900, 0));
}

void TestSweep(Scene & s)
{
	Light light;
	// At rest, turning back (Direction false): the speed stays 0, so the
	// place is Destination unturned; the acceleration drops by 0.005.
	Prepare(light, s, SpotlightBehaviour::Sweep, 900, 900);
	light.Origin = CoordStruct{1000, 1000, 0};
	light.Destination = CoordStruct{1600, 1000, 20};
	light.Update();
	Check("sweep, at rest: Destination", Same(light.Location, 1600, 1000, 20));
	Check("sweep, at rest: speed 0, acceleration -0.005", light.Speed == 0.0 && light.Acceleration == -0.005
		&& !light.Direction);
	// Then the speed takes it.
	light.Destination = light.Origin;
	light.Update();
	Check("sweep: the speed grows by the acceleration", light.Speed == -0.005
		&& light.Acceleration == FPU::Chop_Subtract(-0.005, 0.005));
	Check("sweep: a zero offset stays at Origin", Same(light.Location, 1000, 1000, 0));
	// At -SpotlightSpeed it stops building up.
	light.Speed = 0.0;
	light.Acceleration = -0.06;
	light.Update();
	Check("sweep: no faster than SpotlightSpeed", light.Acceleration == -0.06 && light.Speed == -0.06);

	// Past the far half: easing off, turned around once positive.
	light.Speed = -9.99;
	light.Acceleration = -0.02;
	light.Update();
	double const speed = FPU::Chop_Add(-0.02, -9.99);
	Check("sweep, past -10: easing off", light.Speed == speed && light.Acceleration == FPU::Chop_Add(0.005, -0.02)
		&& !light.Direction);
	light.Speed = -10.0;
	light.Acceleration = -0.003;
	light.Update();
	Check("sweep, past -10, turned: acceleration 0, Direction set", light.Speed == FPU::Chop_Add(-0.003, -10.0)
		&& light.Acceleration == 0.0 && light.Direction);
	// Direction set: past +10 it eases off and turns at zero.
	light.Speed = 9.999;
	light.Acceleration = 0.002;
	light.Update();
	Check("sweep, past 10, turned: acceleration 0, Direction cleared", light.Acceleration == 0.0 && !light.Direction);
	light.Direction = true;
	light.Speed = 9.0;
	light.Acceleration = 0.01;
	light.Update();
	Check("sweep, Direction set, inside: building up", light.Acceleration == FPU::Chop_Add(0.005, 0.01)
		&& light.Direction);
	light.Speed = 9.0;
	light.Acceleration = 0.05;
	light.Update();
	Check("sweep, Direction set, at SpotlightSpeed: kept", light.Acceleration == 0.05);
	// Exactly at half the angle: not past it.
	light.Speed = 10.0;
	light.Acceleration = 0.0;
	light.Update();
	Check("sweep, at 10: building up", light.Acceleration == 0.005 && light.Direction);
}

void TestCircle(Scene & s)
{
	Light light;
	RulesClass & rules = *RulesClass::Instance;
	// About the owner: with no speed the place is Destination.
	Prepare(light, s, SpotlightBehaviour::Circle, 900, 900);
	rules.SpotlightSpeed = 0.0;
	light.Destination = CoordStruct{s.tower.Location.X + 300, s.tower.Location.Y - 40, 7};
	light.Update();
	Check("circle, no speed: Destination", Same(light.Location, s.tower.Location.X + 300, s.tower.Location.Y - 40, 7));
	rules.SpotlightSpeed = 0.05;
	// The speed grows by 0.2 and wraps past 2 pi; a Destination at the
	// owner stays there whatever the angle.
	light.Destination = s.tower.Location;
	light.Speed = 6.2;
	light.Update();
	double const grown = FPU::Chop_Add(0.2, 6.2);
	Check("circle: wrapped past 2 pi", light.Speed == FPU::Chop_Subtract(grown, 6.283185307179586)
		&& Same(light.Location, s.tower.Location.X, s.tower.Location.Y, 0));
	light.Speed = 1.0;
	light.Update();
	Check("circle: not wrapped below", light.Speed == FPU::Chop_Add(0.2, 1.0));
}

void TestFollow(Scene & s)
{
	World & world = *worldPointer;
	Light light;
	Walker target;
	target.Owner = s.enemy;
	target.IsAlive = true;
	// Near the owner (well inside 2000): a quarter of the way to it.
	Prepare(light, s, SpotlightBehaviour::Follow, 1000, 1000);
	target.Location = CoordStruct{1400, 1800, 0};
	light.FollowingObject = &target;
	light.Update();
	Check("follow: a quarter of the way", Same(light.Location, 1100, 1200, 0)
		&& light.BehaviourMode == SpotlightBehaviour::Follow);
	// Gone or too far: sweeping, the light where it was.
	target.IsAlive = false;
	light.Location = CoordStruct{1000, 1000, 0};
	light.Update();
	Check("follow, dead: sweeping, not moved (stack words not reproduced)", light.BehaviourMode == SpotlightBehaviour::Sweep
		&& Same(light.Location, 1000, 1000, 0) && light.Speed == 0.0);
	target.IsAlive = true;
	Prepare(light, s, SpotlightBehaviour::Follow, 1000, 1000);
	target.Location = CoordStruct{s.tower.Location.X + 2100, s.tower.Location.Y, 0};
	light.FollowingObject = &target;
	light.Update();
	Check("follow, at 2100: sweeping", light.BehaviourMode == SpotlightBehaviour::Sweep
		&& Same(light.Location, 1000, 1000, 0));
	Prepare(light, s, SpotlightBehaviour::Follow, 1000, 1000);
	target.Location = CoordStruct{s.tower.Location.X + 1900, s.tower.Location.Y, 0};
	light.FollowingObject = &target;
	light.Update();
	// 2796 x 0.25 + 1000 x 0.75.
	Check("follow, at 1900: followed", light.BehaviourMode == SpotlightBehaviour::Follow && light.Location.X == 1449);
	(void)world;
}

void TestSeen(Scene & s)
{
	World & world = *worldPointer;
	Light light;
	Walker enemy;
	enemy.Owner = s.enemy;
	enemy.IsAlive = true;
	Walker friendUnit;
	friendUnit.Owner = s.house;
	Soldier soldier;
	soldier.Owner = s.enemy;
	CellClass & cell = world.At(4, 3);
	CellClass & beside = world.At(4, 4);
	CellClass & far = world.At(6, 3);

	// The light at the tower's own place (stray 0): radius 205. An enemy
	// 200 leptons east (in the cell beside) is seen.
	auto put = [](ObjectClass & object, CellClass & where, int x, int y) {
		object.Location = CoordStruct{x, y, 0};
		object.NextObject = where.FirstObject;
		where.FirstObject = &object;
	};
	auto clear = [&] {
		cell.FirstObject = nullptr;
		beside.FirstObject = nullptr;
		far.FirstObject = nullptr;
		enemy.NextObject = friendUnit.NextObject = soldier.NextObject = nullptr;
	};
	int const x = s.tower.Location.X;
	int const y = s.tower.Location.Y;

	s.Tag();
	Prepare(light, s, SpotlightBehaviour::Sweep, x, y);
	put(enemy, cell, x + 200, y);
	light.Update();
	Check("seen: an enemy at 200 raises event 35", s.Raised());
	clear();
	s.Tag();
	put(enemy, cell, x + 215, y);
	light.Update();
	Check("not seen: at 215", !s.Raised());
	clear();
	// A friend, or not a foot: not.
	s.Tag();
	put(friendUnit, cell, x + 100, y);
	light.Update();
	Check("not seen: a friend", !s.Raised());
	clear();
	// Infantry count; the third cell over is outside the 3x3.
	s.Tag();
	put(soldier, beside, x + 150, y + 150);
	light.Update();
	Check("not seen: an enemy soldier diagonally at 212", !s.Raised());
	clear();
	s.Tag();
	put(soldier, beside, x + 140, y + 140); // 197.99: 197
	light.Update();
	Check("seen: an enemy soldier at 197", s.Raised());
	clear();
	s.Tag();
	put(enemy, far, x + 100, y); // listed in a cell two over: not looked at
	light.Update();
	Check("not seen: outside the 3x3", !s.Raised());
	clear();

	// Strayed 1350 from the tower: step 3, radius 17 + 205 = 222.
	s.Tag();
	Prepare(light, s, SpotlightBehaviour::Sweep, x + 1350, y);
	CellClass & strayed = world.At((x + 1350) / 256, y / 256);
	put(enemy, strayed, x + 1350 + 215, y);
	light.Update();
	Check("strayed: seen at 215", s.Raised());
	strayed.FirstObject = nullptr;
	enemy.NextObject = nullptr;
	s.Tag();
	put(enemy, strayed, x + 1350 + 230, y);
	light.Update();
	Check("strayed: not at 230", !s.Raised());
	strayed.FirstObject = nullptr;
	enemy.NextObject = nullptr;

	// Not sweeping, unpowered, untagged: no event.
	s.Tag();
	put(enemy, cell, x + 100, y);
	Prepare(light, s, SpotlightBehaviour::None, x, y);
	light.Update();
	Check("not sweeping: none", !s.Raised());
	s.tower.Powered = false;
	Prepare(light, s, SpotlightBehaviour::Sweep, x, y);
	light.Update();
	Check("unpowered: none", !s.Raised());
	s.tower.Powered = true;
	s.tower.AttachedTag = nullptr;
	light.Update();
	Check("untagged: nothing raised", s.tag.InstanceCount == 2);
	// A followed object lost: sweeping this frame already, so it looks.
	s.Tag();
	Prepare(light, s, SpotlightBehaviour::Follow, x, y);
	light.Update();
	Check("follow lost: sweeping, seen at once", light.BehaviourMode == SpotlightBehaviour::Sweep && s.Raised());
	clear();
	s.tower.AttachedTag = nullptr;
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	RulesClass::Instance = &theWorld.Rules;
	// Kept: the tag, trigger and building are left to the process's end.
	Scene & scene = *new Scene;
	TestGone(scene);
	TestSweep(scene);
	TestCircle(scene);
	TestFollow(scene);
	TestSeen(scene);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_lightai: all passed\n");
	return 0;
}
