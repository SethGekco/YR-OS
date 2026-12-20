// TechnoClass slots 90, 92, 96, 199, 233 and 259 and UnitClass slot 92
// (wave 13b, upper range): the weapon range (an open-topped transport's
// shortest passenger turret range, the walk stopping at a non-foot), the
// capture manager let go and the unit's death blast, the points (passengers
// counted only under ContentScan), the guard range's modes and clamps, the
// cell-inset reach of an area-fire deploy weapon, and the repair's end
// (full health; a building's damaged animations off). Expected values by
// hand from the disassembly. The bodies are called on the wave 10a world's
// fake units and building; the threat value (slot 176) is the converted
// body, asked once more by the test for the sum.
// VERIFIES 0x7012C0
// VERIFIES 0x710460
// VERIFIES 0x746D60
// VERIFIES 0x707DD0
// VERIFIES 0x707E60
// VERIFIES 0x6F7660
// VERIFIES 0x701410
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "display/displayclass.h"
#include "house/houseclass.h"
#include "library/library.h"
#include "particle/particlesystemclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "trigger/destroyedobjects.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

using namespace W12n;

namespace {

World * world = nullptr;

// A unit whose engineer answer (slot 204) is scripted.
struct Engineer : FakeUnit
{
	bool IsEngineer() const override { return EngineerAnswer; }
	bool EngineerAnswer = false;
};

struct Rig
{
	HouseClass House;
	UnitTypeClass Type;
	UnitTypeClass PassengerType;
	UnitTypeClass LongType;
	WeaponTypeClass Gun;
	WeaponTypeClass Short;
	WeaponTypeClass Long;
	Engineer Unit;
	FakeUnit First;
	FakeUnit Second;
	FakeUnit Third;
	FakeTerrain Stone; // not a foot
};

void Arm(Rig & r)
{
	r.Type.Weapon[0].WeaponType = &r.Gun;
	r.Type.Weapon[1].WeaponType = nullptr;
	r.Type.OpenTopped = false;
	r.Type.GuardRange = 0;
	r.Type.Points = 40;
	r.Gun.Range = 0x500;
	r.Short.Range = 0x300;
	r.Long.Range = 0x900;
	r.PassengerType.Weapon[0].WeaponType = &r.Short;
	r.PassengerType.Points = 7;
	r.LongType.Weapon[0].WeaponType = &r.Long;
	r.LongType.Points = 11;
	r.Unit.Type = &r.Type;
	r.Unit.Owner = &r.House;
	r.Unit.Passengers.FirstPassenger = nullptr;
	r.Unit.Passengers.NumPassengers = 0;
	r.Unit.EngineerAnswer = false;
	for (FakeUnit * p : {&r.First, &r.Second, &r.Third}) {
		p->Type = &r.PassengerType;
		p->Owner = &r.House;
		p->NextObject = nullptr;
	}
	r.Stone.NextObject = nullptr;
}

void TestWeaponRange(Rig & r)
{
	Arm(r);
	Check("range: weapon 0", r.Unit.GetWeaponRange(0) == 0x500);
	Check("range: no weapon 1", r.Unit.GetWeaponRange(1) == 0);
	if constexpr (Fixes::Enabled) {
		// The executable reads the weapon through the null slot (a fault).
		Check("range: weapon -1 (null slot) is none (fix)", r.Unit.GetWeaponRange(-1) == 0);
	}
	// Open-topped: the shorter of its own and the passengers' shortest.
	r.Type.OpenTopped = true;
	Check("range: open-topped, empty", r.Unit.GetWeaponRange(0) == 0x500);
	r.Unit.Passengers.FirstPassenger = &r.First;
	r.First.Type = &r.LongType;
	r.First.NextObject = &r.Second;
	Check("range: open-topped, a shorter passenger", r.Unit.GetWeaponRange(0) == 0x300);
	r.Second.Type = &r.LongType;
	Check("range: open-topped, longer passengers", r.Unit.GetWeaponRange(0) == 0x500);
	// The walk stops at an object that is not a foot: the short third one
	// behind the stone does not count.
	r.Second.NextObject = &r.Stone;
	r.Stone.NextObject = &r.Third;
	Check("range: the walk stops at a non-foot", r.Unit.GetWeaponRange(0) == 0x500);
	r.Second.Type = &r.PassengerType;
	Check("range: ... after a short one before it", r.Unit.GetWeaponRange(0) == 0x300);
	Arm(r);
}

void TestDestroy(Rig & r)
{
	Arm(r);
	// Without a capture manager nothing happens; with one it lets go of
	// what it controls (here: nothing, and it stays).
	r.Unit.CaptureManager = nullptr;
	r.Unit.TechnoClass::Destroy();
	CaptureManagerClass manager(&r.Unit, 1, false);
	r.Unit.CaptureManager = &manager;
	r.Unit.TechnoClass::Destroy();
	Check("destroy: the manager stays", r.Unit.CaptureManager == &manager);
	r.Unit.CaptureManager = nullptr;

	// The unit's own: the death blast first (one Explosion animation).
	static AnimTypeClass blast;
	r.Type.Explosion.AddItem(&blast);
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;
	Place(r.Unit, Centre(4, 4));
	r.Unit.UnitClass::Destroy();
	Check("unit destroy: one blast", AnimClass::Array.Count == anims + 1);
	if (AnimClass::Array.Count > anims) {
		Check("unit destroy: the Explosion type", AnimClass::Array.Items[AnimClass::Array.Count - 1]->Type == &blast);
	}
	while (AnimClass::Array.Count > anims) {
		AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
		--AnimClass::Array.Count;
		if (anim->LastLayer != Layer::None) {
			DisplayClass::Instance.Remove(anim);
		}
		delete anim;
	}
	DestroyedObjects.Count = destroyed;
	r.Type.Explosion.Clear();
	r.Unit.Limbo();
}

void TestPoints(Rig & r)
{
	Arm(r);
	RulesClass & rules = *RulesClass::Instance;
	r.House.AIDifficulty = 1;
	r.House.IQLevel2 = 0;
	rules.IQContentScan = 3;
	rules.Difficulties[1].ContentScan = false;
	r.Unit.Passengers.FirstPassenger = &r.First;
	r.First.NextObject = &r.Second;
	r.Second.Type = &r.LongType;
	int const threat = r.Unit.GetThreatValue();
	// Without ContentScan or the IQ the passengers do not count.
	Check("points: the type's and the threat", r.Unit.GetPointsValue() == static_cast<unsigned>(40 + threat));
	rules.Difficulties[1].ContentScan = true;
	int const passengers = static_cast<int>(r.First.GetPointsValue() + r.Second.GetPointsValue());
	Check("points: passengers by the difficulty",
		r.Unit.GetPointsValue() == static_cast<unsigned>(40 + threat + passengers));
	rules.Difficulties[1].ContentScan = false;
	r.House.IQLevel2 = 3;
	Check("points: passengers by the IQ", r.Unit.GetPointsValue() == static_cast<unsigned>(40 + threat + passengers));
	r.House.IQLevel2 = 2;
	Check("points: IQ below ContentScan", r.Unit.GetPointsValue() == static_cast<unsigned>(40 + threat));
	Arm(r);
}

void TestGuardRange(Rig & r)
{
	Arm(r);
	Check("guard: mode -1", r.Unit.GetGuardRange(-1) == -1);
	Check("guard: mode 0 without GuardRange", r.Unit.GetGuardRange(0) == 0);
	r.Type.GuardRange = 0x280;
	Check("guard: mode 0, GuardRange", r.Unit.GetGuardRange(0) == 0x280);
	r.Unit.EngineerAnswer = true;
	Check("guard: mode 0, an engineer", r.Unit.GetGuardRange(0) == 0);
	r.Unit.EngineerAnswer = false;
	// Twice the GuardRange, clamped.
	Check("guard: mode 1, twice", r.Unit.GetGuardRange(1) == 0x500);
	Check("guard: mode 2, twice", r.Unit.GetGuardRange(2) == 0x700); // 0x500 raised to 0x700
	r.Type.GuardRange = 0x900;
	Check("guard: mode 1, at most 0x1000", r.Unit.GetGuardRange(1) == 0x1000);
	Check("guard: mode 2, at most 0x1000", r.Unit.GetGuardRange(2) == 0x1000);
	r.Type.GuardRange = 0x600;
	Check("guard: mode 2 inside", r.Unit.GetGuardRange(2) == 0xC00);
	// Without GuardRange: the longer weapon range, doubled.
	r.Type.GuardRange = 0;
	Check("guard: weapon 0 doubled", r.Unit.GetGuardRange(1) == 0xA00);
	r.Type.Weapon[1].WeaponType = &r.Long;
	Check("guard: weapon 1 longer, doubled, clamped", r.Unit.GetGuardRange(3) == 0x1000);
	r.Long.Range = 0x200;
	Check("guard: weapon 0 longer", r.Unit.GetGuardRange(3) == 0xA00);
	r.Long.Range = 0x900;
	// A negative range answers 0 (mode 1), 0x700 (mode 2).
	r.Type.Weapon[1].WeaponType = nullptr;
	r.Gun.Range = -0x200;
	Check("guard: negative, mode 1", r.Unit.GetGuardRange(1) == 0);
	Check("guard: negative, mode 2", r.Unit.GetGuardRange(2) == 0x700);
	Arm(r);
}

void TestCellInset(Rig & r)
{
	Arm(r);
	static WarheadTypeClass warhead;
	WeaponTypeClass deploy;
	deploy.Warhead = &warhead;
	deploy.AreaFire = true;
	warhead.CellSpread = 3.0f;
	warhead.CellInset = 1.0f;
	r.Type.Weapon[1].WeaponType = &deploy; // the deploy weapon: slot 1 (no SprayAttack)
	r.Unit.Location = Centre(5, 5);
	r.First.Location = Centre(7, 5);
	Check("inset: 2 cells, reach 2", r.Unit.TriggersCellInset(&r.First));
	r.First.Location = Centre(8, 5);
	Check("inset: 3 cells, too far", !r.Unit.TriggersCellInset(&r.First));
	r.First.Location = Centre(7, 6); // sqrt 5, truncated to 2
	Check("inset: diagonal truncated", r.Unit.TriggersCellInset(&r.First));
	r.First.Location = Centre(3, 3); // sqrt 8: 2
	Check("inset: the other way", r.Unit.TriggersCellInset(&r.First));
	warhead.CellInset = 1.5f;
	Check("inset: reach 1.5", !r.Unit.TriggersCellInset(&r.First));
	// Not area fire, no weapon, no warhead: false.
	warhead.CellInset = 1.0f;
	deploy.AreaFire = false;
	Check("inset: not area fire", !r.Unit.TriggersCellInset(&r.First));
	deploy.AreaFire = true;
	deploy.Warhead = nullptr;
	Check("inset: no warhead", !r.Unit.TriggersCellInset(&r.First));
	r.Type.Weapon[1].WeaponType = nullptr;
	Check("inset: no deploy weapon", !r.Unit.TriggersCellInset(&r.First));
	Arm(r);
}

void TestFinishRepair(Rig & r)
{
	Arm(r);
	r.Type.Strength = 300;
	r.Unit.Health = 120;
	r.Unit.EstimatedHealth = 90;
	r.Unit.Marks = 0;
	r.Unit.OnFinishRepair();
	Check("repair: full health", r.Unit.Health == 300 && r.Unit.EstimatedHealth == 300);
	Check("repair: marked changed", r.Unit.Marks == 1 && r.Unit.LastMark == MarkType::Change);

	// A building: its damaged animations follow the health (none here,
	// the flag shows it).
	static BuildingTypeClass type;
	type.Strength = 200;
	FakeBuilding building;
	building.Type = &type;
	building.Owner = &r.House;
	building.Health = 50;
	building.IsDamaged = true;
	RulesClass::Instance->ConditionYellow = 0.5;
	RulesClass::Instance->BuildingRepairedSound = -1;
	building.OnFinishRepair();
	Check("repair building: full health", building.Health == 200 && building.EstimatedHealth == 200);
	Check("repair building: not damaged", !building.IsDamaged);
	// At ConditionYellow 1.0 a full building still counts as damaged.
	building.IsDamaged = false;
	RulesClass::Instance->ConditionYellow = 1.0;
	building.OnFinishRepair();
	Check("repair building: at yellow, damaged", building.IsDamaged);
	RulesClass::Instance->ConditionYellow = 0.5;
	// The damage smoke: gamemd leaves it; LIBRARY Delta6 (Phobos 0.5's
	// fix) lets it go above ConditionYellow.
	static ParticleSystemClass * const smoke = new ParticleSystemClass; // never deleted
	building.DamageParticleSystem = smoke;
	building.Health = 50;
	smoke->TimeToDie = false;
	building.OnFinishRepair();
	Check("repair building: the smoke left (gamemd)", !smoke->TimeToDie);
	Library::Select(Library::Id::Delta6);
	building.Health = 50;
	building.OnFinishRepair();
	Check("repair building, delta6: the smoke goes", smoke->TimeToDie);
	smoke->TimeToDie = false;
	RulesClass::Instance->ConditionYellow = 1.0;
	building.Health = 50;
	building.OnFinishRepair();
	Check("repair building, delta6, at yellow: the smoke stays", !smoke->TimeToDie);
	Library::Clear();
	RulesClass::Instance->ConditionYellow = 0.5;
	building.DamageParticleSystem = nullptr;
	building.IsDamaged = false;
	Retire(building);
	Arm(r);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	world = new World;
	Rig & rig = *new Rig;
	TestWeaponRange(rig);
	TestDestroy(rig);
	TestPoints(rig);
	TestGuardRange(rig);
	TestCellInset(rig);
	TestFinishRepair(rig);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
