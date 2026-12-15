// VERIFIES 0x6FCDB0 (TechnoClass::SetTarget)
// VERIFIES 0x6F7780 (TechnoClass::IsCloseEnoughToAttack)
// VERIFIES 0x6301A0 (ParticleSystemClass::GetClassID)
// VERIFIES 0x630210 (ParticleSystemClass::WhatAmI)
// VERIFIES 0x630200 (ParticleSystemClass::Size)
// VERIFIES 0x62FE60 (ParticleSystemClass::IsDead)
// VERIFIES 0x62FE80 (ParticleSystemClass::InWhichLayer)
// VERIFIES 0x6301E0 (ParticleSystemClass::UnInit)
// TechnoClass's target slot with the "close enough to attack" slot it asks,
// and the six small slots of the particle system it tells to die. Expected
// values are worked out by hand from the pseudocode.
#include "fakes.h"
#include "w12a_typerules.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "airstrike/airstrikeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "particle/particlesystemclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "spawn/spawnmanagerclass.h"
#include "trigger/destroyedobjects.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// The scenario and the rules, alive until the program ends (the type
// objects of the tests are made after them and so die before them).
struct World
{
	World()
	{
		ScenarioClass::Instance = &Scenario;
		RulesClass::Instance = &Rules;
	}
	ScenarioClass Scenario;
	RulesClass Rules;
};

World & TheWorld()
{
	static World world;
	return world;
}

// A 512 x 512 map with cells only where the test asks for them.
struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(8)
	{
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
	}
	~Board()
	{
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
	}
	CellClass & At(int x, int y)
	{
		CellClass *& slot = Cells[static_cast<std::size_t>(y * 0x200 + x)];
		if (slot == nullptr) {
			slot = &Storage[static_cast<std::size_t>(Used++)];
			slot->MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
		}
		return *slot;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	int Used = 0;
};

// A particle system with its unconverted slots filled in.
struct TestParticles : ParticleSystemClass
{
	void PointerExpired(AbstractClass *, bool) override {}
	void ComputeCRC(CRCEngine &) const override {}
	void Update() override {}
	ObjectTypeClass * GetType() const override { return nullptr; }
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
	// ObjectClass slot 91 is pure (no body is converted yet).
	DamageState ReceiveDamage(int *, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *) override { return DamageState::Unaffected; }
};

// A techno whose weapon choice (slot 185) the test sets.
struct Picker : FakeTechno
{
	using FakeTechno::FakeTechno;
	int SelectWeapon(AbstractClass * target) const override
	{
		++Selects;
		LastSelectTarget = target;
		return Pick;
	}
	int Pick = 0;
	mutable int Selects = 0;
	mutable AbstractClass * LastSelectTarget = nullptr;
};

// A live object.
template<class T>
void Revive(T & object)
{
	object.IsAlive = true;
	object.Health = 10;
}

void TestParticleSystem()
{
	TestParticles particles;
	ClassID id{};
	Check("particles: class id needs a place", particles.GetClassID(nullptr) == static_cast<long>(0x80004003u));
	Check("particles: class id answers S_OK", particles.GetClassID(&id) == 0);
	unsigned char const tail[8] = {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1};
	Check("particles: class id", id.Data1 == 0x0E272DC8 && id.Data2 == 0x9C0F && id.Data3 == 0x11D1
		&& std::memcmp(id.Data4, tail, 8) == 0);
	Check("particles: kind 24", particles.WhatAmI() == AbstractType::ParticleSystem
		&& static_cast<int>(particles.WhatAmI()) == 0x18);
	Check("particles: 0x100 bytes", particles.Size() == 0x100);
	Check("particles: ground layer", particles.InWhichLayer() == Layer::Ground
		&& static_cast<int>(particles.InWhichLayer()) == 2);

	// Dead means told to die with no particle left; IsAlive is not asked.
	Check("particles: new, not dead", !particles.IsDead());
	particles.IsAlive = false;
	Check("particles: not alive is not dead", !particles.IsDead());
	particles.IsAlive = true;

	int const destroyed = DestroyedObjects.Count;
	bool const limbo = particles.InLimbo;
	particles.Particles.Count = 1;
	particles.UnInit();
	Check("particles: UnInit sets the flag only", particles.TimeToDie && particles.IsAlive
		&& particles.InLimbo == limbo && DestroyedObjects.Count == destroyed);
	Check("particles: dying with a particle left is not dead", !particles.IsDead());
	particles.Particles.Count = 0;
	Check("particles: dying with none left is dead", particles.IsDead());
	particles.TimeToDie = false;
	Check("particles: no particles alone is not dead", !particles.IsDead());
	// Through the base's slots.
	ObjectClass & base = particles;
	base.UnInit();
	Check("particles: slot 62 is the class's own", particles.TimeToDie && base.IsDead());
}

void TestCloseEnoughToAttack()
{
	Picker techno;
	FakeObject target;
	techno.Pick = 1;
	techno.CloseEnough = true;
	Check("close enough: yes", techno.IsCloseEnoughToAttack(&target));
	Check("close enough: the weapon is picked for the target", techno.Selects == 1
		&& techno.LastSelectTarget == &target);
	Check("close enough: asked with the picked weapon", techno.CloseEnoughAsked == 1
		&& techno.LastCloseEnoughTarget == &target && techno.LastCloseEnoughWeapon == 1);
	techno.CloseEnough = false;
	techno.Pick = -1;
	Check("close enough: no", !techno.IsCloseEnoughToAttack(nullptr));
	Check("close enough: null and -1 go through as they are", techno.Selects == 2
		&& techno.LastSelectTarget == nullptr && techno.CloseEnoughAsked == 2
		&& techno.LastCloseEnoughTarget == nullptr && techno.LastCloseEnoughWeapon == -1);
}

void TestPlainTargets()
{
	static UnitTypeClass shooterType;
	bool const savedActive = Game::IsActive;
	Game::IsActive = true;

	FakeTechno techno;
	techno.TypePtr = &shooterType;
	FakeTechno other;
	other.TypePtr = &shooterType;
	FakeObject first;
	FakeObject second;
	Revive(first);
	Revive(second);
	SpawnManagerClass manager{};
	manager.Owner = &techno;
	manager.Target = &first;
	manager.NewTarget = &first;
	techno.SpawnManager = &manager;
	AirstrikeClass own(&techno);
	AirstrikeClass foreign(&other);

	// The target it has already: only the low byte of the flag goes.
	techno.Target = &first;
	techno.ShouldLoseTargetNow = 0x12345678;
	techno.CurrentBurstIndex = 3;
	techno.Airstrike = &own;
	own.unknown_bool_3D = true;
	techno.TechnoClass::SetTarget(&first);
	Check("same target: the low byte of the flag is cleared", techno.ShouldLoseTargetNow == 0x12345600);
	Check("same target: nothing else", techno.Target == &first && techno.CurrentBurstIndex == 3
		&& own.unknown_bool_3D && manager.NewTarget == &first && techno.CloseEnoughAsked == 0);

	// A new live object: taken; its own air strike is called off, the
	// burst and the spawn manager are left alone.
	techno.ShouldLoseTargetNow = 0xFF;
	techno.TechnoClass::SetTarget(&second);
	Check("new target: taken", techno.Target == &second && techno.ShouldLoseTargetNow == 0);
	Check("new target: the own air strike is called off", !own.unknown_bool_3D);
	Check("new target: burst and spawns untouched", techno.CurrentBurstIndex == 3
		&& manager.NewTarget == &first);
	Check("new target: no fire particles, nobody asked", techno.CloseEnoughAsked == 0);

	// Somebody else's air strike is not this object's to call off.
	techno.Airstrike = &foreign;
	foreign.unknown_bool_3D = true;
	techno.TechnoClass::SetTarget(&first);
	Check("foreign air strike: left alone", techno.Target == &first && foreign.unknown_bool_3D);
	techno.Airstrike = nullptr;

	// No target: the spawn manager drops its own, the burst starts over.
	techno.TechnoClass::SetTarget(nullptr);
	Check("null: no target", techno.Target == nullptr);
	Check("null: the spawn manager is told", manager.NewTarget == nullptr && manager.Target == &first);
	Check("null: the burst starts over", techno.CurrentBurstIndex == 0);

	// A dead object, or one without health, is no target.
	techno.Target = &second;
	techno.CurrentBurstIndex = 2;
	manager.NewTarget = &first;
	first.IsAlive = false;
	techno.TechnoClass::SetTarget(&first);
	Check("dead object: no target", techno.Target == nullptr && techno.CurrentBurstIndex == 0
		&& manager.NewTarget == nullptr);
	first.IsAlive = true;
	first.Health = 0;
	techno.Target = &second;
	techno.TechnoClass::SetTarget(&first);
	Check("object without health: no target", techno.Target == nullptr);
	first.Health = 1;
	techno.TechnoClass::SetTarget(&first);
	Check("object with one point of health: taken", techno.Target == &first);

	// A cell is not an object: taken as it is. Itself: the cell it is in.
	{
		Board board;
		CellClass & far = board.At(40, 41);
		CellClass & here = board.At(10, 12);
		techno.Location = CoordStruct{10 * 256 + 5, 12 * 256 + 250, 77};
		techno.TechnoClass::SetTarget(&far);
		Check("cell: taken", techno.Target == &far);
		techno.TechnoClass::SetTarget(&techno);
		Check("itself: the cell under it", techno.Target == &here);
		techno.Target = nullptr;
	}

	// A sinking foot and a dying infantry are no targets; a sinking techno
	// that is not a foot is one.
	{
		FakeFoot foot(AbstractType::Unit);
		Revive(foot);
		techno.TechnoClass::SetTarget(&foot);
		Check("foot: taken", techno.Target == &foot);
		techno.Target = nullptr;
		foot.IsSinking = true;
		techno.CurrentBurstIndex = 4;
		techno.TechnoClass::SetTarget(&foot);
		Check("sinking foot: no target", techno.Target == nullptr && techno.CurrentBurstIndex == 0);

		FakeTechno hull(AbstractType::Building);
		Revive(hull);
		hull.IsSinking = true;
		techno.TechnoClass::SetTarget(&hull);
		Check("sinking techno that is no foot: taken", techno.Target == &hull);

		FakeInfantry soldier;
		Revive(soldier);
		soldier.SequenceAnim = Sequence::Ready;
		techno.TechnoClass::SetTarget(&soldier);
		Check("infantry: taken", techno.Target == &soldier);
		techno.Target = &hull;
		soldier.SequenceAnim = Sequence::Die1;
		techno.TechnoClass::SetTarget(&soldier);
		Check("dying infantry: no target", techno.Target == nullptr);
		soldier.SequenceAnim = Sequence::WetDie1;
		techno.Target = &hull;
		techno.TechnoClass::SetTarget(&soldier);
		Check("drowning infantry: no target", techno.Target == nullptr);
		soldier.SequenceAnim = Sequence::Ready;
		soldier.IsSinking = true;
		techno.Target = &hull;
		techno.TechnoClass::SetTarget(&soldier);
		Check("sinking infantry: no target", techno.Target == nullptr);
	}

	techno.SpawnManager = nullptr;
	techno.Target = nullptr;
	Game::IsActive = savedActive;
}

// Library Delta 4 (Phobos 0.4): a firer other than a vehicle that takes
// another target lets go of what its locomotor warhead holds; gamemd and
// a vehicle keep it (the vehicle's goes in UnitClass::EnterIdleMode).
void TestLocomotorLetGo()
{
	static UnitTypeClass shooterType;
	bool const savedActive = Game::IsActive;
	Game::IsActive = true;
	FakeTechno soldier(AbstractType::Infantry);
	soldier.TypePtr = &shooterType;
	FakeTechno vehicle(AbstractType::Unit);
	vehicle.TypePtr = &shooterType;
	FakeFoot victim(AbstractType::Unit);
	FakeObject other;
	Revive(other);
	auto const hold = [&](FakeTechno & firer) {
		firer.LocomotorTarget = &victim;
		firer.Target = &victim;
		victim.LocomotorSource = &firer;
		victim.IsAttackedByLocomotor = true;
		victim.IsLetGoByLocomotor = false;
	};
	hold(soldier);
	soldier.TechnoClass::SetTarget(&other);
	Check("locomotor hold, a soldier's new target: gamemd keeps it", soldier.LocomotorTarget == &victim);
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	hold(soldier);
	soldier.TechnoClass::SetTarget(&other);
	Check("delta4 locomotor hold, a soldier's new target: let go", soldier.LocomotorTarget == nullptr
		&& victim.LocomotorSource == nullptr && victim.IsLetGoByLocomotor && soldier.Target == &other);
	hold(soldier);
	soldier.TechnoClass::SetTarget(nullptr);
	Check("delta4 locomotor hold, a soldier's target dropped: let go", soldier.LocomotorTarget == nullptr
		&& soldier.Target == nullptr);
	hold(vehicle);
	vehicle.TechnoClass::SetTarget(&other);
	Check("delta4 locomotor hold, a vehicle's new target: kept", vehicle.LocomotorTarget == &victim);
	Library::Clear();
	vehicle.LocomotorTarget = nullptr;
	vehicle.Target = nullptr;
	soldier.LocomotorTarget = nullptr;
	soldier.Target = nullptr;
	victim.LocomotorSource = nullptr;
	Game::IsActive = savedActive;
}

void TestBunker()
{
	static UnitTypeClass shooterType;
	static WeaponTypeClass weapon;
	static WarheadTypeClass warhead;
	static int notATemporal = 0;
	bool const savedActive = Game::IsActive;
	Game::IsActive = true;

	FakeTechno techno;
	techno.TypePtr = &shooterType;
	FakeTechno inside(AbstractType::Unit);
	FakeTechno bunker(AbstractType::Building);
	Revive(inside);
	Revive(bunker);
	inside.BunkerLinkedItem = &bunker;
	bunker.BunkerLinkedItem = &inside;
	auto const aim = [&](AbstractClass * target) {
		techno.Target = nullptr;
		techno.TechnoClass::SetTarget(target);
		return techno.Target;
	};

	Check("bunker: no reason, the unit inside", aim(&inside) == &inside);

	// The temporal weapon at work (the pointer is only compared with null).
	techno.TemporalImUsing = reinterpret_cast<TemporalClass *>(&notATemporal);
	Check("bunker: temporal weapon, the bunker", aim(&inside) == &bunker);
	// The bunker itself is a building: never swapped for what it holds.
	Check("bunker: the building stays the building", aim(&bunker) == &bunker);
	// The swapped-in bunker is the one judged.
	bunker.IsAlive = false;
	Check("bunker: a dead bunker is no target", aim(&inside) == nullptr);
	bunker.IsAlive = true;
	techno.TemporalImUsing = nullptr;

	// Weapon 0 with a locomotor warhead.
	shooterType.Weapon[0].WeaponType = &weapon;
	Check("bunker: a weapon without warhead, the unit", aim(&inside) == &inside);
	weapon.Warhead = &warhead;
	Check("bunker: a plain warhead, the unit", aim(&inside) == &inside);
	warhead.IsLocomotor = true;
	Check("bunker: a locomotor warhead, the bunker", aim(&inside) == &bunker);
	// Only weapon 0 counts.
	shooterType.Weapon[0].WeaponType = nullptr;
	shooterType.Weapon[1].WeaponType = &weapon;
	Check("bunker: the second weapon does not count", aim(&inside) == &inside);
	shooterType.Weapon[1].WeaponType = nullptr;

	// An air strike of its own.
	{
		AirstrikeClass strike(&techno);
		techno.Airstrike = &strike;
		strike.unknown_bool_3D = true;
		Check("bunker: own air strike, the bunker", aim(&inside) == &bunker);
		Check("bunker: and the strike was called off first", !strike.unknown_bool_3D);
		techno.Airstrike = nullptr;
	}

	// A unit outside any bunker needs no weapon lookup: a techno without a
	// type takes it.
	{
		FakeTechno typeless;
		FakeTechno loose(AbstractType::Unit);
		Revive(loose);
		typeless.TechnoClass::SetTarget(&loose);
		Check("no bunker: taken without asking the type", typeless.Target == &loose);
		typeless.Target = nullptr;
	}

	techno.Target = nullptr;
	Game::IsActive = savedActive;
}

void TestAircraft()
{
	static AircraftTypeClass spawnType;
	spawnType.Spawned = true;
	spawnType.MissileSpawn = false;

	FakeTechno plane(AbstractType::Aircraft);
	plane.TypePtr = &spawnType;
	FakeObject target;
	FakeObject old;
	Revive(target);
	Revive(old);
	auto const reset = [&](int status) {
		plane.Target = &old;
		plane.Ammo = 2;
		plane.CurrentMission = Mission::Attack;
		plane.MissionStatus = status;
		spawnType.Spawned = true;
		spawnType.MissileSpawn = false;
	};

	reset(5);
	plane.TechnoClass::SetTarget(&target);
	Check("spawn at status 5: gives up", plane.Target == nullptr && plane.Ammo == 0);
	reset(9);
	plane.TechnoClass::SetTarget(&target);
	Check("spawn at status 9: gives up", plane.Target == nullptr && plane.Ammo == 0);
	reset(4);
	plane.TechnoClass::SetTarget(&target);
	Check("spawn at status 4: takes the target", plane.Target == &target && plane.Ammo == 2);
	reset(10);
	plane.TechnoClass::SetTarget(&target);
	Check("spawn at status 10: takes the target", plane.Target == &target && plane.Ammo == 2);

	reset(7);
	spawnType.MissileSpawn = true;
	plane.TechnoClass::SetTarget(&target);
	Check("missile: takes the target", plane.Target == &target && plane.Ammo == 2);
	reset(7);
	spawnType.Spawned = false;
	plane.TechnoClass::SetTarget(&target);
	Check("not a spawn: takes the target", plane.Target == &target && plane.Ammo == 2);
	reset(7);
	plane.Ammo = 0;
	plane.TechnoClass::SetTarget(&target);
	Check("out of ammunition: takes the target", plane.Target == &target && plane.Ammo == 0);
	reset(7);
	plane.CurrentMission = Mission::Move;
	plane.TechnoClass::SetTarget(&target);
	Check("not attacking: takes the target", plane.Target == &target && plane.Ammo == 2);

	// No target keeps the ammunition.
	reset(7);
	plane.TechnoClass::SetTarget(nullptr);
	Check("spawn told to drop its target: keeps its ammunition", plane.Target == nullptr && plane.Ammo == 2);

	// The same state on something that is not an aircraft.
	FakeTechno tank(AbstractType::Unit);
	tank.TypePtr = &spawnType;
	tank.Ammo = 2;
	tank.CurrentMission = Mission::Attack;
	tank.MissionStatus = 7;
	tank.TechnoClass::SetTarget(&target);
	Check("not an aircraft: takes the target", tank.Target == &target && tank.Ammo == 2);
	tank.Target = nullptr;
	plane.Target = nullptr;
	spawnType.Spawned = false;
}

void TestFireParticles()
{
	TestParticles particles;
	Picker techno;
	FakeObject target;
	FakeObject old;
	Revive(target);
	Revive(old);
	techno.Pick = 1;

	// Close enough: the fire goes on.
	techno.FireParticleSystem = &particles;
	techno.CloseEnough = true;
	techno.TechnoClass::SetTarget(&target);
	Check("fire: asked about the new target with the picked weapon", techno.CloseEnoughAsked == 1
		&& techno.LastCloseEnoughTarget == &target && techno.LastCloseEnoughWeapon == 1
		&& techno.LastSelectTarget == &target);
	Check("fire: close enough, kept", techno.FireParticleSystem == &particles && !particles.TimeToDie);

	// The same target again asks nothing.
	techno.CloseEnough = false;
	techno.TechnoClass::SetTarget(&target);
	Check("fire: same target, not asked", techno.CloseEnoughAsked == 1
		&& techno.FireParticleSystem == &particles && !particles.TimeToDie);

	// Too far: the system is told to die and forgotten.
	techno.TechnoClass::SetTarget(&old);
	Check("fire: too far, told to die", particles.TimeToDie && techno.FireParticleSystem == nullptr
		&& techno.CloseEnoughAsked == 2 && techno.LastCloseEnoughTarget == &old);
	Check("fire: the system is not removed", particles.IsAlive && particles.IsDead());

	// What is asked about is the target decided on, not the one given.
	particles.TimeToDie = false;
	techno.FireParticleSystem = &particles;
	techno.CloseEnough = true;
	target.IsAlive = false;
	techno.TechnoClass::SetTarget(&target);
	Check("fire: a dead target is asked about as null", techno.Target == nullptr
		&& techno.CloseEnoughAsked == 3 && techno.LastCloseEnoughTarget == nullptr
		&& techno.FireParticleSystem == &particles);
	techno.FireParticleSystem = nullptr;
	techno.Target = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	TheWorld();
	int const savedDestroyed = DestroyedObjects.Count;

	TestParticleSystem();
	TestCloseEnoughToAttack();
	TestPlainTargets();
	TestLocomotorLetGo();
	TestBunker();
	TestAircraft();
	TestFireParticles();

	DestroyedObjects.Count = savedDestroyed;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
