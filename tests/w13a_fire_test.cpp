// VERIFIES 0x6FDD50
// VERIFIES 0x6FCFA0
// VERIFIES 0x6FD460
// VERIFIES 0x6FD570
// VERIFIES 0x6FD620
// VERIFIES 0x6FD800
// VERIFIES 0x70C690
// VERIFIES 0x70BCB0
// VERIFIES 0x70D590
// VERIFIES 0x70FD70
// VERIFIES 0x51DF60
// VERIFIES 0x773070
// VERIFIES 0x4CB3D0
// VERIFIES 0x4A71A0
// VERIFIES 0x4C2A60
// VERIFIES 0x6593F0
// VERIFIES 0x659110
// VERIFIES 0x659470
// VERIFIES 0x659490
// VERIFIES 0x6594A0
// VERIFIES 0x6594C0
// VERIFIES 0x6594E0
// VERIFIES 0x6594F0
// VERIFIES 0x659510
// VERIFIES 0x659530
// VERIFIES 0x659540
// VERIFIES 0x659550
// VERIFIES 0x48A9D0
// VERIFIES 0x48A8D0
// TechnoClass's shot (Fire 0x6FDD50) and what it starts: the rate of fire
// (GetROF 0x6FCFA0), tesla bolts (CreateEBolt 0x6FD460, FireEBolt
// 0x6FD570, EBolt::Fire 0x4C2A60), radiation beams (FireRadBeam 0x6FD620,
// FireRadEruption 0x6FD800, RadBeam's constructor, Allocate and setters),
// the railgun (0x70C690), the lead on a moving target (0x70BCB0), the lob
// (UseHighArc 0x70D590, Ballistics::FindAngle 0x48A9D0 and FindDirection
// 0x48A8D0), draining (0x70FD70), the disk laser (DiskLaserClass::Fire
// 0x4A71A0), the weapon's speed (0x773070), atan2f (0x4CB3D0) and the
// soldier's shot (InfantryClass::Fire 0x51DF60).
//
// Expected values by hand from the disassembly, except where a line says
// "model": the scenario's and the game-wide random draws are predicted with
// a copy of the generator, EstimateDamage (converted, tested elsewhere)
// gives the expected-health drop, and Math::atan2 (0x4CAE30) the atan2f
// table value. The ballistic angles are checked against hand values within
// the trig tables' resolution. Projectiles come from a recorded class
// factory (BulletTypeClass::CreateBullet 0x46B050) and their launch (slot
// 124) is recorded. Each bolt makes a spark system of DefaultSparkSystem
// at its far end (0x62DC50, for nobody, aimed nowhere; in limbo, the game
// not running), deleted again.
#include "w12n_common.h"
#include "w12a_typerules.h"
#include "w27c2_systems.h"

#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "disklaser/disklaserclass.h"
#include "ebolt/ebolt.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "laserdraw/laserdrawclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "particle/particlesystemclass.h"
#include "platform/com.h"
#include "radbeam/radbeam.h"
#include "runtime/fixes.h"
#include "runtime/gamenew.h"
#include "runtime/math.h"
#include "trajectory/ballistics.h"
#include "trigger/destroyedobjects.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cmath>
#include <cstring>

using namespace W12n;

namespace {

World * world = nullptr;

// The projectiles the shot makes: the class factory answers `nextShot` (a
// failure while it is null); the launch is recorded and always taken.
struct Shot : FakeBullet
{
	bool MoveTo(CoordStruct const & from, Vector3D<double> const & velocity) override
	{
		++Launches;
		LastFrom = from;
		LastVelocity = velocity;
		return true;
	}
	int Launches = 0;
	CoordStruct LastFrom{};
	Vector3D<double> LastVelocity{0.0, 0.0, 0.0};
};

ClassID const BulletClassId{0x0E272DC9, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
Shot * nextShot = nullptr;
int shotsMade = 0;

long MakeShot(ClassID const &, void ** out)
{
	++shotsMade;
	if (nextShot == nullptr) {
		*out = nullptr;
		return static_cast<long>(0x80004005u); // E_FAIL
	}
	*out = static_cast<BulletClass *>(nextShot);
	return 0;
}

// A fresh projectile for the next shot (kept: the tests never free them).
Shot * Load()
{
	nextShot = new Shot;
	return nextShot;
}

// A vehicle whose speed (slot 334) and firing position (slot 44) the test
// sets.
struct Gun : FakeUnit
{
	int GetCurrentSpeed() const override { return CurrentSpeed; }
	CoordStruct * GetFLH(CoordStruct * result, int weaponIndex, CoordStruct base) const override
	{
		if (!FlhScripted) {
			return FakeUnit::GetFLH(result, weaponIndex, base);
		}
		*result = Flh;
		// The second shot of a pair from the other side (a mirrored FLH).
		if (FlhSided && CurrentBurstIndex % 2 != 0) {
			result->Y += 100;
		}
		return result;
	}
	int CurrentSpeed = 0;
	bool FlhScripted = false;
	bool FlhSided = false;
	CoordStruct Flh{};
};

struct Rig
{
	HouseClass House;
	HouseClass Enemy;
	HouseTypeClass Country; // armor 1 for the damage estimate (EstimateDamage)
	UnitTypeClass Type;
	UnitTypeClass TargetType;
	WeaponTypeClass Weapon;
	WarheadTypeClass Warhead;
	BulletTypeClass Bullet;
	Gun Unit;
	Gun Target;
	Motor Loco;
	Motor TargetLoco;
};

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

bool Same(ColorStruct const & a, ColorStruct const & b)
{
	return a.R == b.R && a.G == b.G && a.B == b.B;
}

bool Near(double got, double expected, double tolerance)
{
	return std::fabs(got - expected) <= tolerance;
}

// A vehicle at (5, 5) with one weapon (50 damage, 30 frames, one shot a
// salvo, a straight projectile), its own firepower doubled; a vehicle at
// (7, 5), standing still, as its target.
void Arm(Rig & r)
{
	r.House.ArrayIndex = 0;
	r.Enemy.ArrayIndex = 1;
	r.Enemy.Type = &r.Country;
	r.House.IsHumanPlayer = false;
	r.Weapon = WeaponTypeClass{};
	r.Weapon.Projectile = &r.Bullet;
	r.Weapon.Warhead = &r.Warhead;
	r.Weapon.Range = 1024;
	r.Weapon.Damage = 50;
	r.Weapon.Burst = 1;
	r.Weapon.ROF = 30;
	r.Bullet.ROT = 0;
	r.Bullet.Arcing = false;
	r.Bullet.Vertical = false;
	r.Bullet.Floater = false;
	r.Warhead.Parasite = false;
	r.Warhead.Temporal = false;
	r.Type.Weapon[0].WeaponType = &r.Weapon;
	r.Type.Weapon[1].WeaponType = nullptr;
	r.Type.Strength = 100;
	r.Type.SprayAttack = false;
	r.Type.DistributedFire = false;
	r.Type.TargetLaser = false;
	r.Type.VeteranAbilities = AbilitiesStruct{};
	for (int & delay : r.Type.BurstDelay) {
		delay = -1;
	}
	r.TargetType.Strength = 100;
	r.TargetType.Drainable = false;
	r.Unit.Type = &r.Type;
	r.Unit.Owner = &r.House;
	r.Unit.Locomotor = &r.Loco;
	r.Unit.Ammo = -1;
	r.Unit.FirepowerMultiplier = 2.0;
	r.Unit.ArmorMultiplier = 1.0;
	r.Unit.Veterancy.Veterancy = 0.0f;
	r.Unit.CurrentBurstIndex = 0;
	r.Unit.ChargeTurretDelay = 0;
	r.Unit.RearmTimer = CDTimerClass{};
	r.Unit.TargetLaserTimer = CDTimerClass{};
	r.Unit.LastFireBulletFrame = 0;
	r.Unit.BunkerLinkedItem = nullptr;
	r.Unit.FireParticleSystem = nullptr;
	r.Unit.ElectricBolt = nullptr;
	r.Unit.FlhScripted = false;
	r.Unit.FlhSided = false;
	r.Unit.TargetsSet = 0;
	r.Unit.LastTargetSet = nullptr;
	r.Unit.Marks = 0;
	r.Unit.Limbos = 0;
	r.Unit.DamagesReceived = 0;
	r.Unit.NextObject = nullptr;
	Place(r.Unit, Centre(5, 5));
	r.Target.Type = &r.TargetType;
	r.Target.Owner = &r.Enemy;
	r.Target.Locomotor = &r.TargetLoco;
	r.Target.CurrentSpeed = 0;
	r.Target.EstimatedHealth = 500;
	r.Target.DamagesReceived = 0;
	r.Target.FiringRadBeam = nullptr;
	r.Target.LastBeParasitedStartFrame = 0;
	r.Target.NextObject = nullptr;
	Place(r.Target, Centre(7, 5));
	r.Unit.Target = &r.Target;
	r.Loco.Moving = false;
	r.TargetLoco.Moving = false;
	world->Rules.Gravity = 6;
	nextShot = nullptr;
	shotsMade = 0;
}

void TestShot(Rig & r)
{
	Arm(r);
	Shot * const shot = Load();
	int const estimate = r.Unit.EstimateDamage(&r.Target, &r.Weapon); // model
	Randomizer copy = world->Scenario.Random;
	int const extra = copy.RandomRanged(0, 2); // model
	BulletClass * const bullet = r.Unit.TechnoClass::Fire(&r.Target, 0);
	Check("shot: the projectile", bullet == shot && shotsMade == 1);
	CheckIs("shot: damage 50 times the firepower 2", shot->Health, 100);
	// SpeedForRange(512, 6): sqrt(512 * 6 * 1.2) = 60.7, truncated.
	CheckIs("shot: the speed for 512 leptons", shot->Speed, 60);
	Check("shot: aimed at the target by the firer", shot->Target == &r.Target && shot->Owner == &r.Unit
		&& shot->WH == &r.Warhead && shot->Type == &r.Bullet && shot->WeaponType == &r.Weapon);
	CheckIs("shot: taken off the map before the launch", shot->Limbos, 1);
	CheckIs("shot: launched once", shot->Launches, 1);
	Check("shot: from the firer's FLH", Same(shot->LastFrom, Centre(5, 5)));
	// Changed for Math::sqrt's chopped narrowing (2e6d666): the launch
	// velocity is 60 / sqrt(10000) * 100 = 59.999999999999993 (chopped),
	// whose square 3599.9999999999991 sqrt now chops to the float under
	// 3600 (0x1.c1fffep+11) instead of rounding up to 3600.0f; the table
	// gives 59.997913360595703 (0x1.dffbbap+5) for the flat speed (it was
	// 60 exactly).
	Check("shot: 59.998 leptons a frame east", Near(shot->LastVelocity.X, 0x1.dffbbap+5, 1e-9)
		&& Near(shot->LastVelocity.Y, 0.0, 1e-9)
		&& Near(shot->LastVelocity.Z, 0.0, 1e-9));
	CheckIs("shot: the target's expected health drops (model)", r.Target.EstimatedHealth, 500 - estimate);
	CheckIs("shot: the next salvo in ROF plus 0 to 2 frames (model)", r.Unit.ChargeTurretDelay, 30 + extra);
	Check("shot: the rearm timer starts", r.Unit.RearmTimer.StartTime == 100 && r.Unit.RearmTimer.TimeLeft == 30 + extra);
	CheckIs("shot: the salvo starts again", r.Unit.CurrentBurstIndex, 0);
	CheckIs("shot: the frame is kept", r.Unit.LastFireBulletFrame, 100);
	Check("shot: the firer is redrawn", r.Unit.Marks == 1 && r.Unit.LastMark == MarkType::Change);
	Check("shot: no target laser", r.Unit.TargetLaserTimer.StartTime == -1);
	CheckIs("shot: the scenario generator drew once (model)", world->Scenario.Random.Random(), copy.Random());

	// A veteran with the FIREPOWER ability; then a bunkered vehicle.
	Arm(r);
	Shot * const veteran = Load();
	r.Unit.Veterancy.Veterancy = 1.0f;
	r.Type.VeteranAbilities.Flags[2] = true;
	world->Rules.VeteranCombat = 1.5;
	r.Unit.TechnoClass::Fire(&r.Target, 0);
	CheckIs("shot: a veteran's damage times VeteranCombat", veteran->Health, 150);
	Arm(r);
	Shot * const bunkered = Load();
	r.Unit.BunkerLinkedItem = &r.Target;
	world->Rules.BunkerDamageMultiplier = 0.5f;
	world->Rules.BunkerROFMultiplier = 0.0f;
	r.Unit.TechnoClass::Fire(&r.Target, 0);
	CheckIs("shot: a bunkered vehicle's damage times BunkerDamageMultiplier", bunkered->Health, 50);
	r.Unit.BunkerLinkedItem = nullptr;

	// The target laser of a type that has one, for the player's house.
	Arm(r);
	Load();
	r.Type.TargetLaser = true;
	r.House.IsHumanPlayer = true;
	r.Unit.TechnoClass::Fire(&r.Target, 0);
	Check("shot: the target laser runs 15 frames", r.Unit.TargetLaserTimer.StartTime == 100
		&& r.Unit.TargetLaserTimer.TimeLeft == 15);
	r.Type.TargetLaser = false;
	r.House.IsHumanPlayer = false;

	// The factory makes nothing: no shot, no rearming.
	Arm(r);
	Check("shot: no projectile", r.Unit.TechnoClass::Fire(&r.Target, 0) == nullptr);
	Check("shot: the factory was asked, nothing more", shotsMade == 1 && r.Unit.ChargeTurretDelay == 0
		&& r.Unit.LastFireBulletFrame == 0 && r.Unit.Marks == 0);
}

void TestArc(Rig & r)
{
	// An arcing projectile goes up at the flatter solution's angle (about
	// 0.511 radians for 60 leptons a frame, 512 leptons, gravity 6).
	Arm(r);
	Shot * const shot = Load();
	r.Bullet.Arcing = true;
	r.Unit.TechnoClass::Fire(&r.Target, 0);
	CheckIs("arc: launched", shot->Launches, 1);
	Check("arc: cos(0.511) * 60 forward", shot->LastVelocity.X > 51.0 && shot->LastVelocity.X < 53.5);
	Check("arc: sin(0.511) * 60 up", shot->LastVelocity.Z > 28.0 && shot->LastVelocity.Z < 30.5);

	// A Vertical projectile starts at 1 lepton a frame, which no lob
	// reaches the target at: the projectile is released.
	Arm(r);
	Shot * const dud = Load();
	r.Bullet.Arcing = true;
	r.Bullet.Vertical = true;
	dud->RefCount = 5;
	Check("arc: no projectile", r.Unit.TechnoClass::Fire(&r.Target, 0) == nullptr);
	Check("arc: released, not launched", dud->RefCount == 4 && dud->Launches == 0);
	Check("arc: no rearming", r.Unit.ChargeTurretDelay == 0 && r.Unit.LastFireBulletFrame == 0);
	r.Bullet.Arcing = false;
	r.Bullet.Vertical = false;
}

void TestEarlyOuts(Rig & r)
{
	Arm(r);
	Load();
	Check("early: no weapon in the slot", r.Unit.TechnoClass::Fire(&r.Target, 1) == nullptr && shotsMade == 0);
	Check("early: no target", r.Unit.TechnoClass::Fire(nullptr, 0) == nullptr && shotsMade == 0);
	Unsorted::ArmageddonMode = true;
	Check("early: Armageddon", r.Unit.TechnoClass::Fire(&r.Target, 0) == nullptr && shotsMade == 0);
	Unsorted::ArmageddonMode = false;
	r.Target.InLimbo = true;
	Check("early: a target in limbo", r.Unit.TechnoClass::Fire(&r.Target, 0) == nullptr && shotsMade == 0);
	r.Target.InLimbo = false;

	// A suicide weapon blows the firer up with the C4 warhead.
	WarheadTypeClass c4;
	world->Rules.C4Warhead = &c4;
	r.Weapon.Suicide = true;
	Check("suicide: no projectile", r.Unit.TechnoClass::Fire(&r.Target, 0) == nullptr && shotsMade == 0);
	Check("suicide: the firer takes its Strength from C4", r.Unit.DamagesReceived == 1 && r.Unit.LastDamage == 100
		&& r.Unit.LastDamageWarhead == &c4 && r.Unit.LastDamageAttacker == nullptr && r.Unit.LastDamageIgnoredDefenses
		&& !r.Unit.LastDamagePreventedEscape && r.Unit.LastDamageHouse == nullptr);
	// Library Delta 4 (Phobos 0.4): a firer with more health than its
	// type's Strength takes its health; Delta 3 its Strength still.
	int const savedHealth = r.Unit.Health;
	r.Unit.Health = 150;
	Library::Clear();
	Library::Select(Library::Id::Delta3);
	r.Unit.DamagesReceived = 0;
	r.Unit.TechnoClass::Fire(&r.Target, 0);
	Check("delta3 suicide: Strength", r.Unit.DamagesReceived == 1 && r.Unit.LastDamage == 100);
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	r.Unit.DamagesReceived = 0;
	r.Unit.TechnoClass::Fire(&r.Target, 0);
	Check("delta4 suicide: the health", r.Unit.DamagesReceived == 1 && r.Unit.LastDamage == 150);
	r.Unit.Health = 40;
	r.Unit.DamagesReceived = 0;
	r.Unit.TechnoClass::Fire(&r.Target, 0);
	Check("delta4 suicide: Strength when more", r.Unit.DamagesReceived == 1 && r.Unit.LastDamage == 100);
	Library::Clear();
	r.Unit.Health = savedHealth;
	r.Weapon.Suicide = false;
	world->Rules.C4Warhead = nullptr;

	// A fire-particle weapon whose system still burns.
	alignas(8) static unsigned char burning[16];
	r.Weapon.UseFireParticles = true;
	r.Unit.FireParticleSystem = reinterpret_cast<ParticleSystemClass *>(burning);
	Check("early: the fire system burns still", r.Unit.TechnoClass::Fire(&r.Target, 0) == nullptr && shotsMade == 0);
	r.Unit.FireParticleSystem = nullptr;
	r.Weapon.UseFireParticles = false;

	// A spawner weapon launches spawns, not projectiles (no manager here);
	// at a cell nothing else happens. The executable calls through the
	// missing manager (a fault), so only the fix is asked.
	if constexpr (Fixes::Enabled) {
		r.Weapon.Spawner = true;
		r.Unit.SpawnManager = nullptr;
		Check("spawner: no projectile (fix)", r.Unit.TechnoClass::Fire(&world->At(7, 5), 0) == nullptr && shotsMade == 0);
		r.Weapon.Spawner = false;
	}

	// A drain weapon: a cell and a type that cannot be drained are
	// ignored; a drainable vehicle (not in the firer's cell) is let go.
	r.Weapon.DrainWeapon = true;
	Check("drain: not a cell", r.Unit.TechnoClass::Fire(&world->At(7, 5), 0) == nullptr && r.Unit.TargetsSet == 0);
	Check("drain: not drainable", r.Unit.TechnoClass::Fire(&r.Target, 0) == nullptr && r.Unit.TargetsSet == 0);
	r.TargetType.Drainable = true;
	Check("drain: drainable, no projectile", r.Unit.TechnoClass::Fire(&r.Target, 0) == nullptr && shotsMade == 0);
	Check("drain: the target is dropped", r.Unit.TargetsSet == 1 && r.Unit.LastTargetSet == nullptr);
	Check("drain: nothing drained", r.Unit.DrainTarget == nullptr && r.Target.DrainingMe == nullptr);
	r.TargetType.Drainable = false;
	r.Weapon.DrainWeapon = false;
}

// The spray offsets by hand: east and clockwise, 256 leptons (180 on the
// diagonals), from (1408, 1408): the cell each lands in.
CellStruct SprayCell(unsigned index)
{
	static int const dx[8] = {256, 180, 0, -180, -256, -180, 0, 180};
	static int const dy[8] = {0, 180, 256, 180, 0, -180, -256, -180};
	return CellStruct{static_cast<short>((1408 + dx[index]) / 256), static_cast<short>((1408 + dy[index]) / 256)};
}

void TestSprayAndArea(Rig & r)
{
	Arm(r);
	r.Type.SprayAttack = true;
	r.Weapon.Burst = 2;
	r.Type.BurstDelay[0] = 4;
	Shot * const first = Load();
	Randomizer copy = world->Scenario.Random;
	unsigned const start = static_cast<unsigned>(copy.RandomRanged(0, 7)); // model
	r.Unit.TechnoClass::Fire(&r.Target, 0);
	CheckIs("spray: the first offset is drawn (model)", r.Unit.SprayOffsetIndex, start);
	CellStruct const cell = SprayCell(start);
	Check("spray: at the cell of the offset", first->Target == &world->At(cell.X, cell.Y));
	CheckIs("spray: the second shot of the salvo waits BurstDelay0", r.Unit.ChargeTurretDelay, 4);
	CheckIs("spray: one shot of two", r.Unit.CurrentBurstIndex, 1);
	Shot * const second = Load();
	r.Unit.TechnoClass::Fire(&r.Target, 0);
	unsigned const next = (start + 4) % 8;
	CheckIs("spray: 8 / Burst offsets on", r.Unit.SprayOffsetIndex, next);
	CellStruct const cell2 = SprayCell(next);
	Check("spray: at the next cell", second->Target == &world->At(cell2.X, cell2.Y));
	r.Type.SprayAttack = false;

	Arm(r);
	r.Weapon.AreaFire = true;
	Shot * const area = Load();
	r.Unit.TechnoClass::Fire(&r.Target, 0);
	Check("area: at the firer's own cell", area->Target == &world->At(5, 5));
	r.Weapon.AreaFire = false;
}

void TestRof(Rig & r)
{
	Arm(r);
	CheckIs("rof: no weapon", r.Unit.GetROF(1), 1);
	r.Weapon.IsSonic = true;
	CheckIs("rof: a sonic weapon's own ROF", r.Unit.GetROF(0), 30);
	r.Weapon.IsSonic = false;

	// Within a salvo: BurstDelay for shots 1 to 4 of a vehicle, else 3 to 5.
	r.Weapon.Burst = 3;
	r.Unit.CurrentBurstIndex = 1;
	r.Type.BurstDelay[0] = 7;
	CheckIs("rof: BurstDelay0 for the second shot", r.Unit.GetROF(0), 7);
	r.Type.BurstDelay[0] = -1;
	Randomizer copy = world->Scenario.Random;
	CheckIs("rof: -1 falls back to 3 to 5 frames (model)", r.Unit.GetROF(0), copy.RandomRanged(3, 5));
	r.Unit.CurrentBurstIndex = 0;
	CheckIs("rof: the first shot of a salvo, 3 to 5 frames (model)", r.Unit.GetROF(0), copy.RandomRanged(3, 5));
	r.Weapon.Burst = 1;

	// Between salvos (the shot counts itself first: one of one fired):
	// ROF times the house's multiplier, plus 0 to 2.
	r.Unit.CurrentBurstIndex = 1;
	r.House.ROFMultiplier = 2.0;
	int extra = copy.RandomRanged(0, 2);
	CheckIs("rof: ROF times the house's multiplier plus 0 to 2 (model)", r.Unit.GetROF(0), 60 + extra);
	r.House.ROFMultiplier = 1.0;
	r.Unit.Veterancy.Veterancy = 1.0f;
	r.Type.VeteranAbilities.Flags[4] = true;
	world->Rules.VeteranROF = 0.5;
	extra = copy.RandomRanged(0, 2);
	CheckIs("rof: a veteran's ROF times VeteranROF (model)", r.Unit.GetROF(0), (30 + extra) / 2);
	r.Unit.Veterancy.Veterancy = 0.0f;

	// A bunkered vehicle divides by BunkerROFMultiplier unless it is 0 or
	// not a number.
	r.Unit.BunkerLinkedItem = &r.Target;
	world->Rules.BunkerROFMultiplier = 2.0f;
	extra = copy.RandomRanged(0, 2);
	CheckIs("rof: bunkered, divided by 2 (model)", r.Unit.GetROF(0), (30 + extra) / 2);
	world->Rules.BunkerROFMultiplier = 0.0f;
	extra = copy.RandomRanged(0, 2);
	CheckIs("rof: bunkered, a multiplier of 0 is skipped (model)", r.Unit.GetROF(0), 30 + extra);
	world->Rules.BunkerROFMultiplier = std::nanf("");
	extra = copy.RandomRanged(0, 2);
	CheckIs("rof: bunkered, NaN is skipped (model)", r.Unit.GetROF(0), 30 + extra);
	world->Rules.BunkerROFMultiplier = 0.0f;
	r.Unit.BunkerLinkedItem = nullptr;

	// A building with more than one shot loaded fires every frame.
	FakeBuilding building;
	building.Ammo = 2;
	CheckIs("rof: a loaded building", building.GetROF(0), 1);
	Retire(building);
}

void TestDiskLaser(Rig & r)
{
	Arm(r);
	Load();
	r.Weapon.DiskLaser = true;
	int const before = DiskLaserClass::Array.Count;
	Randomizer copy = world->Scenario.Random;
	int const extra = copy.RandomRanged(0, 2); // model
	Check("disk: no projectile", r.Unit.TechnoClass::Fire(&r.Target, 0) == nullptr && shotsMade == 0);
	CheckIs("disk: one laser made", DiskLaserClass::Array.Count, before + 1);
	if (DiskLaserClass::Array.Count == before + 1) {
		DiskLaserClass * const disk = DiskLaserClass::Array.Items[before];
		Check("disk: fired by the vehicle at the target", disk->Owner == &r.Unit && disk->Target == &r.Target
			&& disk->Weapon == &r.Weapon && disk->Damage == 100);
		// East: raw 0x3FFF, 16 directions 4, turned half round.
		CheckIs("disk: the facing to the east, turned", disk->Facing, 12);
		CheckIs("disk: from frame 0", disk->Progress, 0);
		--DiskLaserClass::Array.Count;
		delete disk;
	}
	Check("disk: the rearm timer starts", r.Unit.ChargeTurretDelay == 30 + extra && r.Unit.RearmTimer.TimeLeft == 30 + extra);
	CheckIs("disk: the salvo starts again", r.Unit.CurrentBurstIndex, 0);
	r.Weapon.DiskLaser = false;

	// Directly: north (atan2 of +y over 0 is pi/2 as a float, a hair over:
	// raw 0) turned half round is 8; nothing to fire at marks it done.
	DiskLaserClass * const disk = new DiskLaserClass;
	r.Target.Location = Centre(5, 2);
	disk->Fire(&r.Unit, &r.Target, &r.Weapon, 9);
	CheckIs("disk: the facing to the north, turned", disk->Facing, 8);
	CheckIs("disk: the damage", disk->Damage, 9);
	int const destroyed = DestroyedObjects.Count;
	disk->Fire(nullptr, &r.Target, &r.Weapon, 9);
	Check("disk: no firer, done", disk->Progress == -1 && DestroyedObjects.Count == destroyed + 1
		&& DestroyedObjects.Items[destroyed] == disk);
	DestroyedObjects.Count = destroyed;
	--DiskLaserClass::Array.Count;
	delete disk;
}

void TestLimboAndAfter(Rig & r)
{
	// LimboLaunch with a parasite warhead: the firer leaves the map, the
	// target is marked parasited 20 frames on, and the projectile is
	// launched again after it is made over.
	Arm(r);
	Shot * const shot = Load();
	r.Weapon.LimboLaunch = true;
	r.Warhead.Parasite = true;
	Check("limbo: the projectile", r.Unit.TechnoClass::Fire(&r.Target, 0) == shot);
	CheckIs("limbo: the firer leaves the map", r.Unit.Limbos, 1);
	CheckIs("limbo: the target is parasited from frame 120", r.Target.LastBeParasitedStartFrame, 120);
	Check("limbo: the projectile is taken up and launched again", shot->Limbos == 2 && shot->Launches == 2
		&& shot->Health == 100 && shot->Speed == 0);
	r.Weapon.LimboLaunch = false;
	r.Warhead.Parasite = false;

	// DistributedFire: the target is listed as attacked and dropped.
	Arm(r);
	Load();
	r.Type.DistributedFire = true;
	r.Unit.AttackedTargets.Clear();
	r.Unit.CurrentMission = Mission::Guard;
	r.Unit.TechnoClass::Fire(&r.Target, 0);
	Check("distributed: listed", r.Unit.AttackedTargets.Count == 1 && r.Unit.AttackedTargets.Items[0] == &r.Target);
	Check("distributed: dropped", r.Unit.TargetsSet == 1 && r.Unit.LastTargetSet == nullptr);
	r.Unit.AttackedTargets.Clear();
	r.Unit.CurrentMission = Mission::Attack;
	r.Unit.TechnoClass::Fire(&r.Target, 0);
	Check("distributed: not while attacking", r.Unit.AttackedTargets.Count == 0);
	r.Unit.CurrentMission = Mission::None;
	r.Type.DistributedFire = false;

	// FireOnce: the target is dropped after the shot.
	Arm(r);
	Load();
	r.Weapon.FireOnce = true;
	r.Unit.TechnoClass::Fire(&r.Target, 0);
	Check("fire once: dropped", r.Unit.TargetsSet == 1 && r.Unit.LastTargetSet == nullptr);
	r.Weapon.FireOnce = false;
}

void TestEffects(Rig & r)
{
	// A house-coloured laser is 2 thick.
	Arm(r);
	Load();
	r.Weapon.IsLaser = true;
	r.Weapon.IsHouseColor = true;
	int const lasers = LaserDrawClass::Array.Count;
	r.Unit.TechnoClass::Fire(&r.Target, 0);
	CheckIs("laser: drawn", LaserDrawClass::Array.Count, lasers + 1);
	if (LaserDrawClass::Array.Count == lasers + 1) {
		LaserDrawClass * const laser = LaserDrawClass::Array.Items[lasers];
		CheckIs("laser: 2 thick in the house colour", laser->Thickness, 2);
		delete laser;
	}
	r.Weapon.IsLaser = false;
	r.Weapon.IsHouseColor = false;

	// A tesla bolt from the shot.
	Arm(r);
	Load();
	r.Weapon.IsElectricBolt = true;
	ParticleSystemTypeClass * const sparks = W27c2::SystemType();
	world->Rules.DefaultSparkSystem = sparks;
	int const systems = ParticleSystemClass::Array.Count;
	int const bolts = InitialValues::EBolt_Array.Count;
	r.Unit.TechnoClass::Fire(&r.Target, 0);
	Check("bolt: the vehicle owns the bolt", r.Unit.ElectricBolt != nullptr && InitialValues::EBolt_Array.Count == bolts + 1);
	Check("bolt: a spark system of DefaultSparkSystem, for nobody",
		W27c2::MadeSystems(systems, 1, sparks, nullptr, nullptr, nullptr));
	W27c2::DropSystems(systems);
	if (r.Unit.ElectricBolt != nullptr) {
		--InitialValues::EBolt_Array.Count;
		delete r.Unit.ElectricBolt; // forgets the owner's pointer
	}
	r.Weapon.IsElectricBolt = false;

	// A rad beam fired: RadColor. With library Alpha 1 (RockPatch 1.03)
	// and the weapon's UseSpecialColor=1, [SpecialColors] 1; a number the
	// list does not have keeps RadColor.
	Arm(r);
	Load();
	world->Rules.RadColor = ColorStruct{0, 255, 0};
	r.Weapon.IsRadBeam = true;
	int const radBeams = RadBeam::Array.Count;
	r.Unit.TechnoClass::Fire(&r.Target, 0);
	Check("rad beam fired: RadColor", RadBeam::Array.Count == radBeams + 1
		&& Same(RadBeam::Array.Items[radBeams]->Color, ColorStruct{0, 255, 0}));
	{
		std::strcpy(r.Weapon.ID, "W13ARAD");
		CCINIClass ini;
		ini.WriteString("SpecialColors", "1", "255,0,0");
		ini.WriteString("W13ARAD", "UseSpecialColor", "1");
		Library::Select(Library::Id::Alpha1);
		Library::Read_General(&ini);
		Library::Read_Weapon_Type(&r.Weapon, &ini);
		Arm(r);
		Load();
		r.Weapon.IsRadBeam = true;
		std::strcpy(r.Weapon.ID, "W13ARAD");
		r.Unit.TechnoClass::Fire(&r.Target, 0);
		Check("alpha1 rad beam: the special colour", RadBeam::Array.Count == radBeams + 2
			&& Same(RadBeam::Array.Items[radBeams + 1]->Color, ColorStruct{255, 0, 0}));
		ini.WriteString("W13ARAD", "UseSpecialColor", "2");
		Library::Read_Weapon_Type(&r.Weapon, &ini);
		Arm(r);
		Load();
		r.Weapon.IsRadBeam = true;
		std::strcpy(r.Weapon.ID, "W13ARAD");
		r.Unit.TechnoClass::Fire(&r.Target, 0);
		Check("alpha1 rad beam, no such colour: RadColor", RadBeam::Array.Count == radBeams + 3
			&& Same(RadBeam::Array.Items[radBeams + 2]->Color, ColorStruct{0, 255, 0}));
		Library::Clear();
		r.Weapon.ID[0] = '\0';
	}
	r.Weapon.IsRadBeam = false;

	// FireEBolt by itself: the bolt from the FLH to the target, its random
	// number from the game-wide generator; a second bolt is not owned.
	Arm(r);
	r.Weapon.IsAlternateColor = true;
	Randomizer global = Randomizer::Global;
	EBolt * const bolt = r.Unit.FireEBolt(&r.Target);
	Check("bolt: made and listed", bolt != nullptr && InitialValues::EBolt_Array.Count == bolts + 1
		&& InitialValues::EBolt_Array.Items[bolts] == bolt);
	if (bolt != nullptr) {
		Check("bolt: FLH to target", Same(bolt->Point1, Centre(5, 5)) && Same(bolt->Point2, Centre(7, 5)));
		CheckIs("bolt: no lift for a vehicle", bolt->unknown_18, 0);
		CheckIs("bolt: 0 to 256 from the game-wide generator (model)", bolt->Random, global.RandomRanged(0, 0x100));
		Check("bolt: the other colours", bolt->AlternateColor);
		Check("bolt: owned by the vehicle, weapon 0", r.Unit.ElectricBolt == bolt && bolt->Owner == &r.Unit
			&& bolt->WeaponSlot == 0);
		Check("bolt: its spark system", W27c2::MadeSystems(systems, 1, sparks, nullptr, nullptr, nullptr));
		EBolt * const other = r.Unit.FireEBolt(&r.Target);
		Check("bolt: a second is not owned", other != nullptr && other->Owner == nullptr && r.Unit.ElectricBolt == bolt);
		Check("bolt: a second spark system", W27c2::MadeSystems(systems, 2, sparks, nullptr, nullptr, nullptr));
		W27c2::DropSystems(systems);
		InitialValues::EBolt_Array.Count = bolts;
		delete other;
		delete bolt;
	}
	Check("bolt: the owner forgets it", r.Unit.ElectricBolt == nullptr);
	CheckIs("bolt: the sparks deleted, Array as it was", ParticleSystemClass::Array.Count, systems);
	world->Rules.DefaultSparkSystem = nullptr;
	r.Weapon.IsAlternateColor = false;
}

// LIBRARY Delta3 (Phobos 0.3): a Burst weapon's laser from the side its
// projectile left; Delta 2 draws it from the next shot's side (the FLH asked
// again after the burst index stepped).
void TestBurstSide(Rig & r)
{
	CoordStruct const flh = Centre(5, 5, 100);
	for (Library::Id const id : {Library::Id::Delta3, Library::Id::Delta2}) {
		bool const delta3 = id == Library::Id::Delta3;
		Library::Clear();
		Library::Select(id);
		Arm(r);
		Shot * const shot = Load();
		r.Weapon.IsLaser = true;
		r.Weapon.Burst = 2;
		r.Unit.FlhScripted = true;
		r.Unit.FlhSided = true;
		r.Unit.Flh = flh;
		int const lasers = LaserDrawClass::Array.Count;
		r.Unit.TechnoClass::Fire(&r.Target, 0);
		Check(delta3 ? "delta3 burst: the projectile from the first side, the index stepped"
				: "delta2 burst: the projectile from the first side, the index stepped",
			shot->LastFrom.Y == flh.Y && r.Unit.CurrentBurstIndex == 1);
		Check(delta3 ? "delta3 burst: a laser" : "delta2 burst: a laser", LaserDrawClass::Array.Count == lasers + 1);
		if (LaserDrawClass::Array.Count == lasers + 1) {
			LaserDrawClass * const laser = LaserDrawClass::Array.Items[lasers];
			Check(delta3 ? "delta3 burst: the laser from the projectile's side"
					: "delta2 burst: the laser from the next shot's side",
				laser->Source.Y == flh.Y + (delta3 ? 0 : 100));
			delete laser;
		}
		r.Weapon.IsLaser = false;
	}
	r.Unit.FlhScripted = false;
	r.Unit.FlhSided = false;
	Library::Clear();
}

void TestRadBeams(Rig & r)
{
	Arm(r);
	world->Rules.RadColor = ColorStruct{0, 255, 0};
	world->Rules.ChronoBeamColor = ColorStruct{1, 2, 3};
	world->Rules.MagnaBeamColor = ColorStruct{4, 5, 6};
	int const beams = RadBeam::Array.Count;

	RadBeam * const beam = r.Unit.FireRadBeam(&r.Target, 0);
	Check("radbeam: listed", RadBeam::Array.Count == beams + 1 && RadBeam::Array.Items[beams] == beam);
	Check("radbeam: a RadBeam kind, step 10", beam->Type == RadBeamType::RadBeam && beam->unknown_18 == 10.0);
	Check("radbeam: FLH to target", Same(beam->SourceLocation, Centre(5, 5)) && Same(beam->TargetLocation, Centre(7, 5)));
	Check("radbeam: RadColor", Same(beam->Color, ColorStruct{0, 255, 0}));
	Check("radbeam: period 15, amplitude 40", beam->Period == 15 && beam->Amplitude == 40.0);
	Check("radbeam: no lift, no holder", beam->unknown_C == 0 && beam->Owner == nullptr && !beam->unknown_58);

	RadBeam * const chrono = r.Unit.FireRadBeam(&r.Target, 1);
	Check("radbeam: kind 1 in ChronoBeamColor", Same(chrono->Color, ColorStruct{1, 2, 3}));

	// Kind 2 (the magnetron's): MagnaBeamColor, the extras, the target
	// holds the beam; an FLH 256 leptons north is 15 pixels up the screen.
	r.Unit.FlhScripted = true;
	r.Unit.Flh = CoordStruct{1408, 1152, 0};
	RadBeam * const magna = r.Unit.FireRadBeam(&r.Target, 2);
	Check("radbeam: kind 2 in MagnaBeamColor", Same(magna->Color, ColorStruct{4, 5, 6}));
	Check("radbeam: kind 2's extras", magna->unknown_54 == 1 && magna->unknown_58);
	Check("radbeam: kind 2 held by the target", magna->Owner == &r.Target && r.Target.FiringRadBeam == magna);
	CheckIs("radbeam: the screen lift", magna->unknown_C, -15);
	r.Unit.FlhScripted = false;
	r.Target.FiringRadBeam = nullptr;

	// The rad eruption: eight beams 2 cells out, each end 0 to 128 leptons
	// off the cell's centre either way, in the order of the X offset then
	// the Y offset; the draws from the game-wide generator (model).
	int const before = RadBeam::Array.Count;
	Randomizer global = Randomizer::Global;
	r.Unit.FireRadEruption(2);
	CheckIs("eruption: eight beams", RadBeam::Array.Count, before + 8);
	static int const cells[8][2] = {{3, 3}, {3, 5}, {3, 7}, {5, 3}, {5, 7}, {7, 3}, {7, 5}, {7, 7}};
	bool all = RadBeam::Array.Count == before + 8;
	for (int k = 0; all && k < 8; ++k) {
		RadBeam const * const made = RadBeam::Array.Items[before + k];
		int const dx = global.RandomRanged(-128, 128);
		int const dy = global.RandomRanged(-128, 128);
		int const period = global.RandomRanged(5, 20);
		int const amplitude = global.RandomRanged(100, 500);
		int const extra = global.RandomRanged(0, 20);
		CoordStruct const end{cells[k][0] * 256 + 128 + dx, cells[k][1] * 256 + 128 + dy, 0};
		all = made->Type == RadBeamType::Eruption && made->unknown_18 == 20.0 && Same(made->SourceLocation, Centre(5, 5))
			&& Same(made->TargetLocation, end) && Same(made->Color, ColorStruct{0, 255, 0}) && made->Period == period
			&& made->Amplitude == static_cast<double>(amplitude) && made->unknown_48 == 0.0 && made->unknown_50 == extra;
		if (!all) {
			std::printf("eruption beam %d differs\n", k);
		}
	}
	Check("eruption: each beam's end, period, amplitude and extra (model)", all);

	// The constructor by itself.
	RadBeam plain(RadBeamType::Temporal);
	Check("radbeam: constructed", plain.Type == RadBeamType::Temporal && plain.unknown_9 && plain.unknown_54 == 1
		&& plain.unknown_0 == 0 && plain.Owner == nullptr && plain.unknown_C == 0 && plain.unknown_18 == 0.0
		&& plain.Period == 0 && plain.Amplitude == 0.0 && !plain.unknown_58 && !plain.unknown_C0);
	plain.SetUnknown48(2.5);
	plain.SetUnknown50(7);
	plain.SetUnknown54(3);
	plain.SetUnknown58(true);
	plain.SetZAdjust(-4);
	Check("radbeam: the setters", plain.unknown_48 == 2.5 && plain.unknown_50 == 7 && plain.unknown_54 == 3
		&& plain.unknown_58 && plain.unknown_C == -4);

	while (RadBeam::Array.Count > beams) {
		RadBeam * const last = RadBeam::Array.Items[--RadBeam::Array.Count];
		delete last;
	}
}

void TestRailgun(Rig & r)
{
	// From (5, 5) east to the target at (8, 5): a bystander 10 leptons off
	// the line in cell (6, 5) is hit, one 100 off in cell (7, 5) is not,
	// the firer (also listed in cell (6, 5)) never is; the target is hit
	// (its distance is 0 / 0, which counts as close).
	Arm(r);
	world->Rules.RailgunDamageRadius = 64;
	r.Weapon.AmbientDamage = 25;
	Gun near;
	Gun far;
	near.Location = CoordStruct{1664, 1418, 0};
	far.Location = CoordStruct{1920, 1508, 0};
	r.Target.Location = Centre(8, 5);
	world->At(6, 5).FirstObject = &near;
	near.NextObject = &r.Unit;
	r.Unit.NextObject = nullptr;
	world->At(7, 5).FirstObject = &far;
	far.NextObject = nullptr;
	world->At(8, 5).FirstObject = &r.Target;
	r.Target.NextObject = nullptr;
	CoordStruct end;
	r.Unit.FireRailgun(&end, Centre(5, 5), &r.Target, &r.Weapon);
	Check("railgun: ends at the target", Same(end, Centre(8, 5)));
	Check("railgun: the near bystander is hit", near.DamagesReceived == 1 && near.LastDamage == 25
		&& near.LastDamageWarhead == &r.Warhead && near.LastDamageAttacker == &r.Unit && !near.LastDamageIgnoredDefenses);
	CheckIs("railgun: the far one is not", far.DamagesReceived, 0);
	CheckIs("railgun: the firer is not", r.Unit.DamagesReceived, 0);
	Check("railgun: the target is hit once", r.Target.DamagesReceived == 1 && r.Target.LastDamage == 25);

	// Cell (7, 5) two levels up: the shot stops in it, and what it passed
	// is not damaged.
	near.DamagesReceived = 0;
	r.Target.DamagesReceived = 0;
	world->At(7, 5).Level = 2;
	r.Unit.FireRailgun(&end, Centre(5, 5), &r.Target, &r.Weapon);
	Check("railgun: stopped in cell (7, 5)", end.X / 256 == 7 && end.Y == 1408 && end.Z == 0);
	Check("railgun: nothing damaged", near.DamagesReceived == 0 && r.Target.DamagesReceived == 0 && far.DamagesReceived == 0);
	world->At(7, 5).Level = 0;
	world->At(6, 5).FirstObject = nullptr;
	world->At(7, 5).FirstObject = nullptr;
	world->At(8, 5).FirstObject = nullptr;
	r.Unit.NextObject = nullptr;
}

void TestLeadAndArc(Rig & r)
{
	// A target moving east at 10 leptons a frame, 768 leptons off, shot at
	// 40 leptons a frame (a homing projectile keeps the weapon's Speed):
	// 768 / (40 * 0.9) * 10 = 213 leptons ahead.
	Arm(r);
	r.Target.Location = Centre(8, 5);
	r.Bullet.ROT = 1;
	r.Weapon.Speed = 40;
	r.TargetLoco.Moving = true;
	r.Target.CurrentSpeed = 10;
	r.Target.PrimaryFacing.SetCurrent(Dir(0x3FFF));
	CoordStruct lead;
	r.Unit.GetLeadAimCoords(&lead);
	Check("lead: 213 leptons ahead", Same(lead, CoordStruct{2176 + 213, 1408, 0}));
	r.TargetLoco.Moving = false;
	r.Unit.GetLeadAimCoords(&lead);
	Check("lead: a still target's centre", Same(lead, Centre(8, 5)));
	r.Unit.Target = &world->At(3, 4);
	r.Unit.GetLeadAimCoords(&lead);
	Check("lead: a cell's centre", Same(lead, Centre(3, 4)));
	r.Unit.Target = nullptr;
	r.Unit.GetLeadAimCoords(&lead);
	Check("lead: no target, no position", Same(lead, CoordStruct{0, 0, 0}));
	r.Bullet.ROT = 0;

	// UseHighArc.
	Arm(r);
	Check("high arc: no weapon in the slot", r.Unit.UseHighArc(1));
	r.Weapon.Lobber = true;
	Check("high arc: a Lobber", r.Unit.UseHighArc(0));
	r.Weapon.Lobber = false;
	Check("high arc: level target", !r.Unit.UseHighArc(0));
	r.Target.Location = CoordStruct{1408 + 256, 1408, 300};
	Check("high arc: higher than it is far", r.Unit.UseHighArc(0));
	r.Target.Location = CoordStruct{1408 + 512, 1408, 300};
	Check("high arc: farther than it is high", !r.Unit.UseHighArc(0));
	r.Unit.Target = nullptr;
	Check("high arc: no target", !r.Unit.UseHighArc(0));

	// GetSpeed: a homing or missing projectile keeps Speed; a straight
	// one needs SpeedForRange; a floater's gravity is half.
	Arm(r);
	r.Weapon.Speed = 33;
	r.Bullet.ROT = 5;
	CheckIs("speed: homing", r.Weapon.GetSpeed(512), 33);
	r.Bullet.ROT = 0;
	CheckIs("speed: sqrt(512 * 6 * 1.2)", r.Weapon.GetSpeed(512), 60);
	r.Bullet.Floater = true;
	CheckIs("speed: a floater's sqrt(512 * 3 * 1.2)", r.Weapon.GetSpeed(512), 42);
	r.Bullet.Floater = false;
	r.Weapon.Projectile = nullptr;
	CheckIs("speed: no projectile", r.Weapon.GetSpeed(512), 33);
	r.Weapon.Projectile = &r.Bullet;

	// FindAngle and FindDirection: 60 leptons a frame, 512 out, gravity 6:
	// the roots of the ballistic equation give 0.5112 and 1.0596 radians
	// (by hand; the table acos is within 0.01).
	double angle = 0.0;
	Check("angle: the flatter solution", Ballistics::FindAngle(false, 60, 512, 0, 6.0, &angle) && Near(angle, 0.5112, 0.01));
	Check("angle: the steeper solution", Ballistics::FindAngle(true, 60, 512, 0, 6.0, &angle) && Near(angle, 1.0596, 0.01));
	Check("angle: a target above, the constant", Ballistics::FindAngle(false, 60, 512, 10, 6.0, &angle)
		&& angle == 0x1.921d9f4d37c12p-1);
	angle = 7.0;
	Check("angle: out of reach", !Ballistics::FindAngle(false, 10, 512, 0, 6.0, &angle) && angle == 7.0);
	DirStruct direction{0x1234, 0};
	Check("direction: out of reach, untouched", !Ballistics::FindDirection(false, 10, 512, 0, 6.0, &direction)
		&& direction.Raw == 0x1234);
	// (0.5112 - pi/2) * -65536 / (2 pi) = 11052; (1.0596 - pi/2) gives 5332.
	Check("direction: the flatter, as a pitch", Ballistics::FindDirection(false, 60, 512, 0, 6.0, &direction)
		&& std::abs(static_cast<int>(direction.Raw) - 11052) <= 110 && direction.Padding == 0);
	Check("direction: the steeper, as a pitch", Ballistics::FindDirection(true, 60, 512, 0, 6.0, &direction)
		&& std::abs(static_cast<int>(direction.Raw) - 5332) <= 110);
	Check("direction: the padding from the height's high word", Ballistics::FindDirection(false, 60, 512, -65536, 6.0,
		&direction) && direction.Padding == 0xFFFF);

	// atan2f: the axes by hand, the table value as atan2's (model), the
	// quadrants from it.
	Check("atan2f: origin", Math::atan2f(0.0f, 0.0f) == 0.0);
	Check("atan2f: up", Math::atan2f(1.0f, 0.0f) == static_cast<double>(1.5707963705062866f));
	Check("atan2f: down", Math::atan2f(-1.0f, 0.0f) == -static_cast<double>(1.5707963705062866f));
	double const first = Math::atan2f(1.0f, 1.0f);
	Check("atan2f: the table's atan(1), about pi / 4", first == Math::atan2(1.0, 1.0) && Near(first, 0.7854, 0.02));
	Check("atan2f: second quadrant", Math::atan2f(1.0f, -1.0f) == FPU::Chop_Subtract(0x1.921fb54442d18p+1, first));
	Check("atan2f: third quadrant", Math::atan2f(-1.0f, -1.0f) == -FPU::Chop_Subtract(0x1.921fb54442d18p+1, first));
	Check("atan2f: fourth quadrant", Math::atan2f(-1.0f, 1.0f) == -first);
}

void TestDraining(Rig & r)
{
	// A drainer in a building's cell drains it: the two are linked and the
	// building's house rechecks its power.
	Arm(r);
	FakeBuilding building;
	building.Owner = &r.Enemy;
	building.CaptureManager = nullptr;
	building.NextObject = nullptr;
	r.Enemy.RecheckPower = false;
	world->At(5, 5).FirstObject = &building;
	r.Unit.DrainTarget = nullptr;
	r.Unit.DrainAnim = nullptr;
	Game::IsActive = true;
	r.Unit.StartDraining(&building);
	Game::IsActive = false;
	Check("drain: linked", r.Unit.DrainTarget == &building && building.DrainingMe == &r.Unit);
	Check("drain: power rechecked", r.Enemy.RecheckPower);
	if constexpr (!GameNewWorks<AnimClass>) {
		Check("drain: no animation while AnimClass is abstract", r.Unit.DrainAnim == nullptr);
	}

	// Another building, or one outside a running game, is left alone.
	r.Unit.DrainTarget = nullptr;
	building.DrainingMe = nullptr;
	r.Unit.StartDraining(&building);
	Check("drain: not while the game is not running", r.Unit.DrainTarget == nullptr && building.DrainingMe == nullptr);
	r.Unit.StartDraining(nullptr);
	Check("drain: nothing", r.Unit.DrainTarget == nullptr);
	world->At(5, 5).FirstObject = nullptr;
	Retire(building);
}

struct Soldier : FakeInfantry
{
};

void TestInfantry(Rig & r)
{
	// A Fraidycat that fires its last shot while attacking panics for 300
	// frames and goes to guard.
	Arm(r);
	InfantryTypeClass type;
	type.Weapon[0].WeaponType = &r.Weapon;
	type.Fraidycat = true;
	Soldier soldier;
	soldier.Type = &type;
	soldier.Owner = &r.House;
	soldier.FirepowerMultiplier = 1.0;
	Place(soldier, Centre(5, 5));
	soldier.Target = &r.Target;
	soldier.Ammo = 1;
	soldier.IsFiring = true;
	soldier.CurrentMission = Mission::Attack;
	soldier.QueuedMission = Mission::None;
	Shot * const shot = Load();
	Check("soldier: the shot", soldier.Fire(&r.Target, 0) == shot && shot->Launches == 1 && shot->Health == 50);
	Check("soldier: no longer firing", !soldier.IsFiring);
	CheckIs("soldier: out of ammunition", soldier.Ammo, 0);
	CheckIs("soldier: panics", soldier.PanicDurationLeft, 300);
	Check("soldier: guards next", soldier.QueuedMission == Mission::Guard);

	// With shots left nothing more happens.
	soldier.Ammo = -1;
	soldier.PanicDurationLeft = 0;
	soldier.QueuedMission = Mission::None;
	Load();
	soldier.Fire(&r.Target, 0);
	Check("soldier: no panic with ammunition", soldier.PanicDurationLeft == 0 && soldier.QueuedMission == Mission::None);
	// No projectile: no panic either.
	soldier.Ammo = 0;
	nextShot = nullptr;
	Check("soldier: no projectile", soldier.Fire(&r.Target, 0) == nullptr && soldier.PanicDurationLeft == 0);
	soldier.InLimbo = true;
}

} // namespace

// LIBRARY Delta4 ChargeTurret.Delays= (Phobos 0.4): each burst shot's
// delay (Fire starts it, before the burst count goes on); the turret over
// it as Update asks (Charge_Turret), 0 or less keeping the running one, a
// weapon without the key back to the rearm timer.
void TestChargeDelays(Rig & r)
{
	CCINIClass rules;
	rules.WriteString("W13ACHARGE", "ChargeTurret.Delays", "20, 0, 10");
	int const savedCount = r.Type.TurretCount;
	int const savedFrame = Unsorted::CurrentFrame;
	auto fire = [&]() {
		Load();
		r.Unit.TechnoClass::Fire(&r.Target, 0);
	};
	auto turret = [&](int frame) {
		Unsorted::CurrentFrame = frame;
		return Library::Delta4::Charge_Turret(&r.Unit, 99);
	};

	Library::Clear();
	Library::Select(Library::Id::Delta3);
	Arm(r);
	std::strcpy(r.Weapon.ID, "W13ACHARGE");
	r.Weapon.Burst = 3;
	r.Type.TurretCount = 4;
	Library::Delta4::Read_Weapon(&r.Weapon, &rules);
	Unsorted::CurrentFrame = 100;
	fire();
	Check("delta3: ChargeTurret.Delays= not read, the rearm timer's", turret(100) == 99);

	Library::Clear();
	Library::Select(Library::Id::Delta4);
	Arm(r);
	std::strcpy(r.Weapon.ID, "W13ACHARGE");
	r.Weapon.Burst = 3;
	r.Type.TurretCount = 4;
	Library::Delta4::Read_Weapon(&r.Weapon, &rules);
	Unsorted::CurrentFrame = 100;
	fire();
	CheckIs("delta4: shot 0 of the burst stepped on", r.Unit.CurrentBurstIndex, 1);
	Check("delta4 shot 0 (20 frames): full at the start, held to the turrets", turret(100) == 3);
	Check("delta4 shot 0: half way, turret 2", turret(110) == 2);
	Check("delta4 shot 0: over, turret 0", turret(120) == 0);
	Unsorted::CurrentFrame = 110;
	fire();
	Check("delta4 shot 1 (0): the running delay kept", turret(110) == 2 && turret(115) == 1);
	Unsorted::CurrentFrame = 112;
	fire();
	Check("delta4 shot 2 (10): started again", turret(112) == 3 && turret(117) == 2 && turret(122) == 0);
	Check("delta4: the burst over", r.Unit.CurrentBurstIndex == 0);
	static WeaponTypeClass plain;
	Library::Delta4::Charge_Fired(&r.Unit, &plain);
	Check("delta4: a weapon without the key, the rearm timer's", turret(112) == 99);
	Library::Delta4::Charge_Fired(&r.Unit, &r.Weapon);
	Library::Delta4::Forget_Charge(&r.Unit);
	Check("delta4: forgotten with the techno", turret(112) == 99);

	r.Type.TurretCount = savedCount;
	r.Weapon.ID[0] = '\0';
	Unsorted::CurrentFrame = savedFrame;
	Library::Clear();
}

// LIBRARY Delta4 [Projectile] Arcing.AllowElevationInaccuracy=no (Phobos
// 0.4): the throw at a target above lands at its height.
void TestExactArc(Rig & r)
{
	Arm(r);
	std::strcpy(r.Bullet.ID, "W13AARC");
	CCINIClass ini;
	ini.WriteString("W13AARC", "Arcing.AllowElevationInaccuracy", "no");
	auto choose = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_Bullet_Type(&r.Bullet, &ini);
	};
	// The angle a facing stands for, and where a throw at it is at 512
	// out (by hand: y = d tan a - g d^2 / (2 v^2 cos^2 a)).
	auto angleOf = [](DirStruct const & dir) {
		return 0x1.921fb54442d18p+0 - static_cast<double>(dir.Raw) * (2.0 * 3.14159265358979323846 / 65536.0);
	};
	auto heightAt = [](double angle, double v, double d, double g) {
		return d * std::tan(angle) - g * d * d / (2.0 * v * v * std::cos(angle) * std::cos(angle));
	};
	DirStruct stock{};
	DirStruct dir{};
	Ballistics::FindDirection(false, 60, 512, 50, 6.0, &stock);
	choose(Library::Id::Delta3);
	Check("exact arc, delta3: gamemd's", Library::Delta4::Arc_Direction(&r.Bullet, false, 60, 512, 50, 6.0, &dir)
		&& dir.Raw == stock.Raw);
	choose(Library::Id::Delta4);
	Check("exact arc: the flatter throw lands 50 up (0.670 radians by hand)",
		Library::Delta4::Arc_Direction(&r.Bullet, false, 60, 512, 50, 6.0, &dir) && dir.Raw != stock.Raw
			&& Near(angleOf(dir), 0.670, 0.003) && Near(heightAt(angleOf(dir), 60.0, 512.0, 6.0), 50.0, 1.0));
	Check("exact arc: the steeper throw lands 50 up (0.998 radians by hand)",
		Library::Delta4::Arc_Direction(&r.Bullet, true, 60, 512, 50, 6.0, &dir)
			&& Near(angleOf(dir), 0.998, 0.003) && Near(heightAt(angleOf(dir), 60.0, 512.0, 6.0), 50.0, 1.0));
	Ballistics::FindDirection(false, 60, 512, 100, 6.0, &stock);
	Check("exact arc: out of reach, gamemd's", Library::Delta4::Arc_Direction(&r.Bullet, false, 60, 512, 100, 6.0, &dir)
		&& dir.Raw == stock.Raw);
	Ballistics::FindDirection(false, 60, 512, -50, 6.0, &stock);
	Check("exact arc: a target below, gamemd's", Library::Delta4::Arc_Direction(&r.Bullet, false, 60, 512, -50, 6.0, &dir)
		&& dir.Raw == stock.Raw);
	ini.WriteString("W13AARC", "Arcing.AllowElevationInaccuracy", "yes");
	choose(Library::Id::Delta4);
	Ballistics::FindDirection(false, 60, 512, 50, 6.0, &stock);
	Check("exact arc: AllowElevationInaccuracy=yes, gamemd's",
		Library::Delta4::Arc_Direction(&r.Bullet, false, 60, 512, 50, 6.0, &dir) && dir.Raw == stock.Raw);

	// Through TechnoClass::Fire: a target 50 leptons up.
	ini.WriteString("W13AARC", "Arcing.AllowElevationInaccuracy", "no");
	for (int pass = 0; pass < 2; ++pass) {
		choose(pass == 0 ? Library::Id::Delta3 : Library::Id::Delta4);
		Arm(r);
		r.Target.Location.Z += 50;
		Shot * const shot = Load();
		r.Bullet.Arcing = true;
		r.Unit.TechnoClass::Fire(&r.Target, 0);
		double const flat = std::sqrt(shot->LastVelocity.X * shot->LastVelocity.X + shot->LastVelocity.Y * shot->LastVelocity.Y);
		double const pitch = std::atan2(shot->LastVelocity.Z, flat);
		if (pass == 0) {
			Check("fire, delta3: gamemd's 45 degrees", shot->Launches == 1 && Near(pitch, 0.785, 0.01));
		} else {
			Check("fire, delta4: the exact throw", shot->Launches == 1 && pitch > 0.6 && pitch < 0.75);
		}
		r.Bullet.Arcing = false;
	}
	Library::Clear();
	r.Bullet.ID[0] = '\0';
}

// LIBRARY Delta6 VerticalInitialFacing= (Phobos 0.5): a Vertical= shot at
// a target 400 leptons below. gamemd (and Delta 3 to 5) aims it down at
// the target from the height, 1 lepton a frame long; Delta 6 points it
// straight down, as gamemd does a Voxel= image's.
void TestVerticalFacing(Rig & r)
{
	CCINIClass ini;
	auto choose = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_Bullet_Type(&r.Bullet, &ini);
	};
	auto fire = [&](bool vertical, bool voxel, int rise) {
		Arm(r);
		r.Target.Location.Z += rise;
		r.Bullet.Vertical = vertical;
		r.Bullet.Voxel = voxel;
		Shot * const shot = Load();
		r.Unit.TechnoClass::Fire(&r.Target, 0);
		r.Bullet.Vertical = false;
		r.Bullet.Voxel = false;
		return shot;
	};
	auto down = [](Shot const * shot) {
		return shot->Launches == 1 && Near(shot->LastVelocity.X, 0.0, 1e-6) && Near(shot->LastVelocity.Y, 0.0, 1e-6)
			&& shot->LastVelocity.Z < 0.0;
	};
	// By hand: atan2(400 - 20, 512) = 0.639 radians down, 1 long.
	auto aimed = [](Shot const * shot) {
		return shot->Launches == 1 && Near(shot->LastVelocity.X, 0.803, 0.01) && Near(shot->LastVelocity.Z, -0.596, 0.01);
	};
	std::strcpy(r.Bullet.ID, "W13AVERT");
	choose(Library::Id::Delta5);
	Check("vertical, delta5: aimed down at the target", aimed(fire(true, false, -400)));
	Check("vertical, delta5: a voxel one straight down", down(fire(false, true, -400)));
	choose(Library::Id::Delta6);
	Shot const * shot = fire(true, false, -400);
	Check("vertical, delta6: straight down", down(shot) && Near(shot->LastVelocity.Z, -1.0, 1e-3));
	shot = fire(true, false, 400);
	Check("vertical, delta6: level at a target above (gamemd's voxel rule)", shot->Launches == 1
		&& Near(shot->LastVelocity.X, 1.0, 1e-3) && Near(shot->LastVelocity.Z, 0.0, 1e-3));
	Check("vertical, delta6: a voxel one straight down", down(fire(false, true, -400)));
	Check("vertical, delta6: neither, aimed", !down(fire(false, false, -400)));
	ini.WriteString("W13AVERT", "VerticalInitialFacing", "no");
	choose(Library::Id::Delta6);
	Check("vertical, delta6, VerticalInitialFacing=no: aimed", aimed(fire(true, false, -400)));
	Check("vertical, delta6, VerticalInitialFacing=no: a voxel one aimed", !down(fire(false, true, -400)));
	choose(Library::Id::Delta5);
	Check("vertical, delta5: the key not read", down(fire(false, true, -400)));
	Library::Clear();
	r.Bullet.ID[0] = '\0';
}

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	world = new World;
	Platform_RegisterComClass(BulletClassId, MakeShot);
	Rig * const rig = new Rig;
	TestShot(*rig);
	TestArc(*rig);
	TestEarlyOuts(*rig);
	TestSprayAndArea(*rig);
	TestRof(*rig);
	TestDiskLaser(*rig);
	TestLimboAndAfter(*rig);
	TestEffects(*rig);
	TestBurstSide(*rig);
	TestRadBeams(*rig);
	TestRailgun(*rig);
	TestLeadAndArc(*rig);
	TestDraining(*rig);
	TestInfantry(*rig);
	TestChargeDelays(*rig);
	TestExactArc(*rig);
	TestVerticalFacing(*rig);
	Platform_ClearComClasses();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
