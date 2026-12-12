// VERIFIES 0x51C8B0
// Expected values by hand from the disassembly: why a soldier's weapon
// cannot fire (InfantryClass::GetFireError), one condition at a time from
// a soldier at (5, 5) that may fire weapon 0 at the next cell. TechnoClass's
// answer (0x6FC0B0, separately verified) is called by its qualified name
// where a case passes through to it. The soldier's locomotor is a test
// class whose class id, motion and Can_Fire answer the test sets.
#include "w10a_world.h"
#include "w12a_typerules.h"
#include "w24l_standinlocomotor.h"

#include "bullettype/bullettypeclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

World * world = nullptr;

struct Legs : FakeLocomotion
{
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override
	{
		*id = Class;
		return 0;
	}
	bool OPENYR_SYSTEM_CALL Is_Moving_Now() override { return Moving; }
	int OPENYR_SYSTEM_CALL Can_Fire() override { return Answer; }
	ClassID Class{0x51C8B0u, 1, 2, {3, 4, 5, 6, 7, 8, 9, 10}};
	bool Moving = false;
	int Answer = 0;
};

ClassID const JumpjetClass{0x92612C46u, 0xF71F, 0x11D1, {0xAC, 0x9F, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};

CoordStruct Centre(int x, int y)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

void Place(ObjectClass & object, CoordStruct const & where, unsigned char flags)
{
	object.Location = where;
	object.InLimbo = false;
	object.IsOnMap = true;
	object.IsAlive = true;
	object.Health = 100;
	object.AbstractFlags |= flags; // what the owner constructors set
}

unsigned char const TechnoFlags = 0x1 | 0x2 | 0x4; // techno, object, foot

void TestFireError()
{
	world->Reset();
	double const savedFraction = RulesClass::Instance->unknown_double_16F8;
	RulesClass::Instance->unknown_double_16F8 = 0.5;

	static HouseClass house;
	house.ArrayIndex = 0;
	house.IsHumanPlayer = false;
	static BulletTypeClass bullet;
	bullet.AG = true;
	bullet.AA = false;
	static WarheadTypeClass warhead;
	for (double & verse : warhead.Verses) {
		verse = 1.0;
	}
	static WeaponTypeClass weapon;
	weapon.Projectile = &bullet;
	weapon.Warhead = &warhead;
	weapon.Range = 1024;
	weapon.Damage = 50;
	weapon.Burst = 1;
	static InfantryTypeClass type;
	type.Weapon[0].WeaponType = &weapon;
	type.Weapon[1].WeaponType = nullptr;
	type.Strength = 100;

	FakeInfantry soldier;
	soldier.Type = &type;
	soldier.Owner = &house;
	soldier.Ammo = -1;
	Place(soldier, Centre(5, 5), TechnoFlags);
	CellClass * const next = &world->At(6, 5);
	CellClass * const own = &world->At(5, 5);
	// The executable asks the locomotor last (Can_Fire), a COM error
	// without one: the soldier stands on a test locomotor throughout.
	Legs * const legs = new Legs;
	legs->AddRef();
	soldier.Locomotor = legs;
	auto const error = [&](AbstractClass * target) { return soldier.GetFireError(target, 0, false); };
	auto const base = [&](AbstractClass * target) { return soldier.TechnoClass::GetFireError(target, 0, false); };

	Check("a soldier that may fire", base(next) == 0 && error(next) == 0);

	// Dying: CANT before anything else (also without a target).
	soldier.SequenceAnim = Sequence::Die1;
	Check("dying (Die1): CANT", error(next) == 6 && error(nullptr) == 6);
	soldier.SequenceAnim = Sequence::WetDie2;
	Check("dying (WetDie2): CANT", error(next) == 6);
	soldier.SequenceAnim = Sequence::AirDeathFinish;
	Check("dying (AirDeathFinish): CANT", error(next) == 6);
	soldier.SequenceAnim = Sequence::Down;
	Check("going down is not dying", error(next) == 0);
	soldier.SequenceAnim = Sequence::Ready;

	// A healer (negative damage): only infantry below the rules' fraction.
	static InfantryTypeClass patientType;
	patientType.Strength = 100;
	FakeInfantry patient;
	patient.Type = &patientType;
	patient.Owner = &house;
	Place(patient, Centre(6, 6), TechnoFlags);
	LentLocomotor patientLegs(patient); // the executable asks a target's layer
	weapon.Damage = -50;
	Check("healer: a cell is ILLEGAL", error(next) == 5 && base(next) == 0);
	Check("healer: no target is ILLEGAL", error(nullptr) == 5);
	patient.Health = 60;
	Check("healer: healthy infantry is ILLEGAL", error(&patient) == 5);
	patient.Health = 50;
	Check("healer: exactly the fraction is ILLEGAL", error(&patient) == 5);
	patient.Health = 40;
	Check("healer: wounded infantry: TechnoClass's answer", error(&patient) == base(&patient));
	weapon.Damage = 50;

	// Pushy: a vehicle another one rocks is ILLEGAL; the soldier's own
	// rocking passes.
	static UnitTypeClass carType;
	carType.Strength = 100;
	FakeUnit car;
	car.Type = &carType;
	car.Owner = &house;
	Place(car, Centre(6, 4), TechnoFlags);
	FakeUnit other;
	LentLocomotor carLegs(car, other);
	type.Pushy = true;
	car.DirectRockerLinkedUnit = &other;
	Check("pushy: a vehicle another one rocks is ILLEGAL", error(&car) == 5);
	car.DirectRockerLinkedUnit = &soldier;
	Check("pushy: the soldier's own rocking: TechnoClass's answer", error(&car) == base(&car));
	type.Pushy = false;
	car.DirectRockerLinkedUnit = &other;
	Check("not pushy: TechnoClass's answer", error(&car) == base(&car));
	car.DirectRockerLinkedUnit = nullptr;

	// TechnoClass's answer first (here: no target).
	Check("TechnoClass's own error passes through", error(nullptr) == 5);

	// Moving: above a tenth of its speed.
	soldier.SpeedPercentage = 0.2;
	Check("moving: MOVING", error(next) == 7);
	soldier.SpeedPercentage = 0.1;
	Check("a tenth of its speed is not moving", error(next) == 0);
	soldier.SpeedPercentage = 0.0;

	// On the way with a sequence that may not be interrupted.
	soldier.Destination = own;
	soldier.SequenceAnim = Sequence::Down;
	Check("on the way, going down: MOVING", error(next) == 7);
	soldier.SequenceAnim = Sequence::Walk;
	Check("on the way, walking: fine", error(next) == 0);
	soldier.SequenceAnim = Sequence::Nothing;
	Check("on the way, no sequence: fine", error(next) == 0);
	soldier.Destination = nullptr;
	soldier.SequenceAnim = Sequence::Down;
	Check("going down, not on the way: fine", error(next) == 0);
	soldier.SequenceAnim = Sequence::Ready;

	// A jumpjet soldier that turns to fire, on a jumpjet locomotor.
	type.JumpJet = true;
	type.JumpJetTurn = true;
	legs->Class = JumpjetClass;
	legs->Moving = true;
	Check("jumpjet, turning, moving: MOVING", error(next) == 7);
	legs->Moving = false;
	Check("jumpjet, still: fine", error(next) == 0);
	legs->Moving = true;
	type.JumpJetTurn = false;
	Check("jumpjet, not turning: fine", error(next) == 0);
	type.JumpJetTurn = true;
	legs->Class = ClassID{0x51C8B0u, 1, 2, {3, 4, 5, 6, 7, 8, 9, 10}};
	Check("another locomotor: fine", error(next) == 0);
	legs->Class = JumpjetClass;
	type.JumpJet = false;
	Check("not a jumpjet type: fine", error(next) == 0);
	Check("the locomotor reference released", legs->RefCount == 1);
	legs->Moving = false;

	// The locomotor's own answer comes last.
	legs->Answer = 4;
	Check("the locomotor's answer", error(next) == 4);
	legs->Answer = 0;
	Check("the locomotor's 0: TechnoClass's answer", error(next) == 0);
	// Without a locomotor the executable raises E_POINTER; FIX
	// InfantryNullLocomotor lets TechnoClass's answer stand, and a jumpjet
	// soldier's class is no jumpjet's.
	if constexpr (Fixes::Enabled) {
		soldier.Locomotor = nullptr;
		Check("no locomotor: TechnoClass's answer (fix)", error(next) == 0);
		type.JumpJet = true;
		Check("jumpjet, no locomotor: fine (fix)", error(next) == 0);
		type.JumpJet = false;
		soldier.Locomotor = legs;
	}

	// Fire particles on the way.
	weapon.UseFireParticles = true;
	soldier.Destination = own;
	Check("fire particles on the way: MOVING", error(next) == 7);
	soldier.Destination = nullptr;
	Check("fire particles standing: fine", error(next) == 0);
	weapon.UseFireParticles = false;

	// Area fire only at its own cell.
	weapon.AreaFire = true;
	Check("area fire at another cell: ILLEGAL", error(next) == 5 && base(next) == 0);
	Check("area fire at its own cell: fine", error(own) == 0);
	weapon.AreaFire = false;

	// An Ivan bomb at an object (not a techno, which TechnoClass turns
	// away itself) that carries a bomb.
	FakeTerrain tree;
	Place(tree, Centre(6, 5), 0x2);
	alignas(8) static unsigned char bombBytes[0x40] = {};
	warhead.IvanBomb = true;
	Check("Ivan bomb at an object without a bomb: fine", error(&tree) == 0);
	tree.AttachedBomb = reinterpret_cast<BombClass *>(bombBytes);
	Check("Ivan bomb at an object with a bomb: ILLEGAL", error(&tree) == 5 && base(&tree) == 0);
	Check("Ivan bomb at a cell: fine", error(next) == 0);
	tree.AttachedBomb = nullptr;
	warhead.IvanBomb = false;
	Check("no Ivan bomb: an object with a bomb is fine", error(&tree) == 0);
	soldier.Locomotor = nullptr;
	legs->Release(); // the last reference: deleted

	RulesClass::Instance->unknown_double_16F8 = savedFraction;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	world = new World;
	TestFireError();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
