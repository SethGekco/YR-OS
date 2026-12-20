// VERIFIES 0x6FC0B0
// VERIFIES 0x6FC090
// VERIFIES 0x740FD0
// VERIFIES 0x70B280
// Expected values by hand from the pseudocode and the disassembly: why a
// weapon cannot fire (TechnoClass::GetFireError 0x6FC0B0, slot 239
// 0x6FC090, UnitClass's override 0x740FD0), one condition at a time from a
// unit that may fire, and a blast rocking a voxel vehicle (slot 246
// 0x70B280) with inputs whose arithmetic is exact (facing 0x3FFF: angle 0).
#include "w10a_world.h"
#include "w24l_standinlocomotor.h"

#include "bullettype/bullettypeclass.h"
#include "graphics/voxlib.h"
#include "house/houseclass.h"
#include "library/library.h"
#include "spawn/spawnmanagerclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cmath>

using namespace W10a;

namespace {

World * worldPointer = nullptr;

// A unit whose air, iron curtain, sight, paralysis and naval targeting
// the test sets.
struct Shooter : FakeUnit
{
	bool IsInAir() const override { return Flying; }
	bool IsIronCurtained() const override { return Curtained; }
	int VisualCharacter(short, HouseClass *) const override { return Visual; }
	bool IsParalyzed() const override { return Paralyzed; }
	int SelectNavalTargeting(AbstractClass *) const override { return Naval; }
	bool Flying = false;
	bool Curtained = false;
	bool Paralyzed = false;
	int Visual = 0;
	int Naval = 0;
};

struct Things
{
	HouseClass House;
	HouseClass Enemy;
	UnitTypeClass Type;
	UnitTypeClass TargetType;
	WeaponTypeClass Weapon;
	WeaponTypeClass Other;
	WarheadTypeClass Warhead;
	BulletTypeClass Bullet;
	Shooter Unit;
	Shooter Target;
	LentLocomotor Lent{Unit, Target}; // the executable asks their layers
};

CoordStruct Centre(int x, int y, int z = 0)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, z};
}

void Place(ObjectClass & object, CoordStruct const & where)
{
	object.Location = where;
	object.InLimbo = false;
	object.IsOnMap = true;
	object.IsAlive = true;
	object.Health = 100;
}

// A unit at (5, 5) that may fire weapon 0 at a vehicle at (6, 5), facing
// it.
void Arm(Things & t)
{
	t.House.ArrayIndex = 0;
	t.Enemy.ArrayIndex = 1;
	t.House.IsHumanPlayer = false;
	t.Bullet.AG = true;
	t.Bullet.AA = false;
	t.Weapon = WeaponTypeClass{};
	t.Weapon.Projectile = &t.Bullet;
	t.Weapon.Warhead = &t.Warhead;
	t.Weapon.Range = 1024;
	t.Weapon.Damage = 50;
	t.Weapon.Burst = 1;
	for (double & verse : t.Warhead.Verses) {
		verse = 1.0;
	}
	t.Type.Weapon[0].WeaponType = &t.Weapon;
	t.Type.Weapon[1].WeaponType = nullptr;
	t.Type.Strength = 100;
	t.TargetType.Strength = 100;

	t.Unit.Type = &t.Type;
	t.Unit.Owner = &t.House;
	t.Unit.Ammo = -1;
	Place(t.Unit, Centre(5, 5));
	t.Target.Type = &t.TargetType;
	t.Target.Owner = &t.Enemy;
	Place(t.Target, Centre(6, 5));
	DirStruct toward;
	t.Unit.GetTargetDirection(&toward, &t.Target);
	t.Unit.PrimaryFacing.SetCurrent(toward);
	t.Unit.SecondaryFacing.SetCurrent(toward);
}

int Base(Things & t, AbstractClass * target, int weapon = 0, bool range = false)
{
	return t.Unit.TechnoClass::GetFireError(target, weapon, range);
}

void TestTechno(Things & t)
{
	Arm(t);
	Check("fire error: a unit that may fire", Base(t, &t.Target) == 0);
	Check("fire error: no target is ILLEGAL", Base(t, nullptr) == 5);

	t.Unit.SlaveOwner = &t.Target;
	Check("fire error: a slave", Base(t, &t.Target) == 5);
	t.Unit.SlaveOwner = nullptr;
	t.Unit.LocomotorTarget = &t.Target;
	Check("fire error: the magnetron's own victim is REARM", Base(t, &t.Target) == 3);
	t.Unit.LocomotorTarget = nullptr;
	t.Unit.Deactivated = true;
	Check("fire error: deactivated", Base(t, &t.Target) == 5);
	t.Unit.Deactivated = false;
	t.Unit.IsSinking = true;
	Check("fire error: sinking", Base(t, &t.Target) == 5);
	t.Unit.IsSinking = false;
	t.Unit.DrainTarget = &t.Target;
	Check("fire error: the drained target", Base(t, &t.Target) == 5);
	t.Unit.DrainTarget = nullptr;
	t.Unit.Transporter = &t.Target;
	Check("fire error: the transport", Base(t, &t.Target) == 5);
	t.Unit.Transporter = nullptr;
	t.Unit.IsAttackedByLocomotor = true;
	Check("fire error: held by a magnetron", Base(t, &t.Target) == 5);
	t.Unit.IsAttackedByLocomotor = false;

	t.Target.InLimbo = true;
	Check("fire error: a target in limbo", Base(t, &t.Target) == 5);
	t.Target.InLimbo = false;
	t.Unit.Berzerk = true;
	t.TargetType.BerserkFriendly = true;
	Check("fire error: berserk against a berserk-friendly type", Base(t, &t.Target) == 5);
	t.Unit.Berzerk = false;
	Check("fire error: berserk-friendly alone", Base(t, &t.Target) == 0);
	t.TargetType.BerserkFriendly = false;
	t.Type.Natural = true;
	t.TargetType.Unnatural = true;
	Check("fire error: natural against unnatural", Base(t, &t.Target) == 5);
	t.Type.Natural = false;
	t.TargetType.Unnatural = false;
	t.Target.IsImmobilized = true;
	Check("fire error: an immobilized target", Base(t, &t.Target) == 5);
	t.Target.IsImmobilized = false;
	t.Target.Curtained = true;
	Check("fire error: the computer and an iron curtain", Base(t, &t.Target) == 5);
	t.House.IsHumanPlayer = true;
	Check("fire error: a human player fires at it", Base(t, &t.Target) == 0);
	t.House.IsHumanPlayer = false;
	t.Target.Curtained = false;
	t.Target.Visual = 5;
	Check("fire error: a hidden target with damage to deal is CANT", Base(t, &t.Target) == 6);
	// LIBRARY Delta6 (Phobos 0.5's fix): a hidden ally's may be attacked by
	// any weapon; an enemy's stays CANT.
	t.Target.Owner = &t.House;
	Check("fire error: a hidden ally's with damage to deal is CANT (gamemd's)", Base(t, &t.Target) == 6);
	Library::Clear();
	Library::Select(Library::Id::Delta6);
	Check("delta6 fire error: a hidden ally's, any weapon", Base(t, &t.Target) == 0);
	t.Target.Owner = &t.Enemy;
	Check("delta6 fire error: a hidden enemy's is CANT", Base(t, &t.Target) == 6);
	Library::Clear();
	t.Target.Visual = 0;
	t.Target.IsTether = true;
	t.TargetType.BalloonHover = true;
	Check("fire error: a tethered balloon on the ground", Base(t, &t.Target) == 5);
	t.Target.Flying = true;
	t.Bullet.AA = true;
	Check("fire error: a tethered balloon in the air", Base(t, &t.Target) == 0);
	t.Bullet.AA = false;
	t.Target.Flying = false;
	t.Target.IsTether = false;
	t.TargetType.BalloonHover = false;

	t.Unit.IsFallingDown = true;
	Check("fire error: falling", Base(t, &t.Target) == 5);
	t.Unit.IsFallingDown = false;
	t.Unit.EMPLockRemaining = 10;
	Check("fire error: under EMP", Base(t, &t.Target) == 6);
	t.Type.LargeVisceroid = true;
	Check("fire error: a visceroid under EMP", Base(t, &t.Target) == 0);
	t.Type.LargeVisceroid = false;
	t.Unit.EMPLockRemaining = 0;
	Check("fire error: no weapon in the slot", Base(t, &t.Target, 1) == 6);

	t.Weapon.DrainWeapon = true;
	t.Target.DrainingMe = &t.Unit;
	Check("fire error: a drain weapon at a drained target", Base(t, &t.Target) == 5);
	t.Target.DrainingMe = nullptr;
	Check("fire error: a drain weapon at a type not Drainable", Base(t, &t.Target) == 5);
	t.TargetType.Drainable = true;
	Check("fire error: a drain weapon at a Drainable type", Base(t, &t.Target) == 0);
	t.Weapon.DrainWeapon = false;
	t.Target.BunkerLinkedItem = &t.Unit;
	t.Weapon.Range = 300;
	Check("fire error: a bunkered vehicle out of a short weapon's reach", Base(t, &t.Target) == 5);
	t.Weapon.Range = 384;
	Check("fire error: a bunkered vehicle in reach of 384", Base(t, &t.Target) == 0);
	t.Weapon.Range = 1024;
	t.Target.BunkerLinkedItem = nullptr;
	t.Warhead.Psychedelic = true;
	t.TargetType.ImmuneToPsionics = true;
	Check("fire error: psionics at an immune type", Base(t, &t.Target) == 5);
	t.Warhead.Psychedelic = false;
	t.TargetType.ImmuneToPsionics = false;
	t.Warhead.IsLocomotor = true;
	t.TargetType.Organic = true;
	Check("fire error: a magnetron at an organic type", Base(t, &t.Target) == 5);
	t.TargetType.Organic = false;
	// LIBRARY Delta6 (Phobos 0.5's fix): not at a vehicle in a tank bunker.
	t.Target.BunkerLinkedItem = &t.Unit;
	Check("fire error: a magnetron at a bunkered vehicle (gamemd's)", Base(t, &t.Target) == 0);
	Library::Clear();
	Library::Select(Library::Id::Delta6);
	Check("delta6 fire error: a magnetron at a bunkered vehicle, ILLEGAL", Base(t, &t.Target) == 5);
	t.Target.BunkerLinkedItem = nullptr;
	Check("delta6 fire error: a magnetron at a vehicle", Base(t, &t.Target) == 0);
	Library::Clear();
	t.Warhead.IsLocomotor = false;
	t.Unit.InOpenToppedTransport = true;
	Check("fire error: in an open-topped transport", Base(t, &t.Target) == 5);
	t.Weapon.FireInTransport = true;
	Check("fire error: FireInTransport", Base(t, &t.Target) == 0);
	t.Weapon.FireInTransport = false;
	t.Unit.InOpenToppedTransport = false;
	t.Weapon.Spawner = true;
	t.Unit.Paralyzed = true;
	Check("fire error: a paralyzed spawner", Base(t, &t.Target) == 6);
	t.Unit.Paralyzed = false;
	// LIBRARY Delta4 (Phobos 0.4): a carrier at a bridge head (its own
	// cell one, not on the deck). gamemd: CANT, in the air too. From
	// Delta 4 one in the air goes on to its spawns (none: REARM); on the
	// ground still CANT.
	{
		SpawnManagerClass manager{};
		t.Unit.SpawnManager = &manager;
		worldPointer->At(5, 5).Flags |= 0x100u;
		Library::Clear();
		Check("fire error: a carrier at a bridge head: gamemd, CANT", Base(t, &t.Target) == 6);
		t.Unit.Flying = true;
		Check("fire error: a carrier in the air at a bridge head: gamemd, CANT", Base(t, &t.Target) == 6);
		Library::Select(Library::Id::Delta4);
		Check("fire error: a carrier in the air at a bridge head: Delta4, its spawns (REARM)",
			Base(t, &t.Target) == 3);
		t.Unit.Flying = false;
		Check("fire error: a carrier on the ground at a bridge head: Delta4, CANT", Base(t, &t.Target) == 6);
		Library::Clear();
		worldPointer->At(5, 5).Flags &= ~0x100u;
		t.Unit.SpawnManager = nullptr;
	}
	t.Weapon.Spawner = false;

	// The other weapon's wave and the weapon's own.
	t.Type.Weapon[1].WeaponType = &t.Other;
	t.Other.IsSonic = true;
	t.Unit.Wave = reinterpret_cast<WaveClass *>(&t.Other); // only tested against null
	Check("fire error: the other weapon's wave is CANT", Base(t, &t.Target) == 6);
	t.Other.IsSonic = false;
	t.Weapon.IsSonic = true;
	Check("fire error: the weapon's own wave is REARM", Base(t, &t.Target) == 3);
	t.Weapon.IsSonic = false;
	t.Unit.Wave = nullptr;
	t.Type.Weapon[1].WeaponType = nullptr;

	t.Target.Flying = true;
	Check("fire error: a flier and no AA", Base(t, &t.Target) == 5);
	t.Bullet.AA = true;
	Check("fire error: a flier and AA", Base(t, &t.Target) == 0);
	// From a bridge at a flier over it (not on the bridge, both cells
	// bridge heads): gamemd refuses (as at one under it); Library Delta 4
	// (Phobos 0.4) fires.
	worldPointer->At(5, 5).Flags |= 0x100;
	worldPointer->At(6, 5).Flags |= 0x100;
	t.Unit.OnBridge = true;
	Check("fire error: AA from a bridge at a flier over it", Base(t, &t.Target) == 5);
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	Check("delta4 fire error: AA from a bridge at a flier over it", Base(t, &t.Target) == 0);
	t.Bullet.AA = false;
	Check("delta4 fire error: no AA, a flier", Base(t, &t.Target) == 5);
	t.Bullet.AA = true;
	t.Target.Flying = false;
	Check("delta4 fire error: AA from a bridge at one under it", Base(t, &t.Target) == 5);
	t.Target.Flying = true;
	Library::Clear();
	t.Unit.OnBridge = false;
	worldPointer->At(5, 5).Flags &= ~0x100u;
	worldPointer->At(6, 5).Flags &= ~0x100u;
	t.Target.Flying = false;
	t.Bullet.AA = false;

	// LIBRARY Delta6 AirstrikeTargets= (Phobos 0.5): an Airstrike= warhead
	// in any slot refuses a target it may not strike (buildings by
	// default); a cell is not asked.
	t.Warhead.Airstrike = true;
	Library::Clear();
	Library::Select(Library::Id::Delta5);
	Check("delta5 fire error: an airstrike primary at a vehicle (gamemd's)", Base(t, &t.Target) == 0);
	Library::Clear();
	Library::Select(Library::Id::Delta6);
	Check("delta6 fire error: an airstrike primary at a vehicle, ILLEGAL", Base(t, &t.Target) == 5);
	Check("delta6 fire error: an airstrike primary at a cell", Base(t, &worldPointer->At(7, 5)) == 0);
	Library::Clear();
	t.Warhead.Airstrike = false;

	// A cell: AG, then its land against LandTargeting.
	CellClass & cell = worldPointer->At(7, 5);
	t.Bullet.AG = false;
	Check("fire error: the ground without AG", Base(t, &cell) == 5);
	t.Bullet.AG = true;
	Check("fire error: the ground with AG", Base(t, &cell) == 0);
	t.Type.LandTargeting = 1;
	Check("fire error: land a type may not target", Base(t, &cell) == 5);
	Check("fire error: a vehicle on land a type may not target", Base(t, &t.Target) == 5);
	cell.Land = LandType::Water;
	Check("fire error: water is not land", Base(t, &cell) == 0);
	cell.Land = LandType::Clear;
	t.Type.LandTargeting = 0;
	CellClass & water = worldPointer->At(6, 5);
	water.Land = LandType::Water;
	t.Unit.Naval = -1;
	Check("fire error: a target on water no weapon reaches", Base(t, &t.Target) == 5);
	t.Unit.Naval = 0;
	Check("fire error: a target on water", Base(t, &t.Target) == 0);
	water.Land = LandType::Clear;

	// Firing frames, then the rearm timer.
	t.Type.FiringSyncFrame[0] = 3;
	t.Unit.CurrentFiringFrame = 2;
	Check("fire error: not the firing frame", Base(t, &t.Target) == 3);
	t.Unit.CurrentFiringFrame = 3;
	t.Unit.RearmTimer.Start(20);
	Check("fire error: the firing frame passes the rearm timer", Base(t, &t.Target) == 0);
	t.Type.FiringSyncFrame[0] = -1;
	Check("fire error: the rearm timer", Base(t, &t.Target) == 3);
	t.Unit.RearmTimer.StartTime = -1;
	t.Unit.RearmTimer.TimeLeft = 0;
	t.Unit.CurrentFiringFrame = -1;
	t.Unit.Ammo = 0;
	Check("fire error: no ammunition", Base(t, &t.Target) == 1);
	t.Unit.Ammo = -1;
	t.Weapon.DecloakToFire = true;
	t.Unit.CloakState = 1;
	Check("fire error: cloaked", Base(t, &t.Target) == 9);
	t.Weapon.DecloakToFire = false;
	Check("fire error: cloaked without DecloakToFire", Base(t, &t.Target) == 0);
	t.Unit.CloakState = 0;
	t.Type.HunterSeeker = true;
	Check("fire error: a hunter seeker", Base(t, &t.Target) == 8);
	t.Type.HunterSeeker = false;
	t.Warhead.Verses[static_cast<int>(t.TargetType.Armor)] = 0.0;
	Check("fire error: an armor the warhead does nothing to", Base(t, &t.Target) == 5);
	t.Warhead.Verses[static_cast<int>(t.TargetType.Armor)] = 1.0;
	t.Warhead.BombDisarm = true;
	Check("fire error: nothing to disarm", Base(t, &t.Target) == 5);
	t.Warhead.BombDisarm = false;
	t.Target.IsSinking = true;
	Check("fire error: a sinking target", Base(t, &t.Target) == 5);
	t.Target.IsSinking = false;
	t.Type.Organic = true;
	t.Unit.Paralyzed = true;
	Check("fire error: a paralyzed organic", Base(t, &t.Target) == 5);
	t.Type.Organic = false;
	t.Unit.Paralyzed = false;

	t.Unit.CloseEnough = false;
	Check("fire error: out of range", Base(t, &t.Target, 0, true) == 8);
	Check("fire error: range not asked", Base(t, &t.Target, 0, false) == 0);
	Check("fire error without range: slot 240 without the range", t.Unit.GetFireErrorWithoutRange(&t.Target, 0) == 0);
	t.Unit.CloseEnough = true;
	Check("fire error: in range", Base(t, &t.Target, 0, true) == 0);
}

int Unit(Things & t)
{
	return t.Unit.UnitClass::GetFireError(&t.Target, 0, false);
}

void Turn(FacingClass & facing, int by)
{
	DirStruct now = facing.Current();
	now.Raw = static_cast<unsigned short>(now.Raw + by);
	facing.SetCurrent(now);
}

void TestUnit(Things & t)
{
	Arm(t);
	Check("unit fire error: may fire", Unit(t) == 0);
	t.Unit.DeathFrameCounter = 5;
	Check("unit fire error: dying", Unit(t) == 6);
	t.Unit.DeathFrameCounter = -1;
	t.Unit.DirectRockerLinkedUnit = &t.Target;
	Check("unit fire error: rocked", Unit(t) == 5);
	t.Unit.DirectRockerLinkedUnit = nullptr;
	t.Unit.Ammo = 0;
	Check("unit fire error: TechnoClass's answer", Unit(t) == 1);
	t.Unit.Ammo = -1;

	t.Unit.Destination = &t.Target;
	Check("unit fire error: moving", Unit(t) == 7);
	t.Type.MobileFire = true;
	Check("unit fire error: MobileFire, a weapon not FireWhileMoving", Unit(t) == 7);
	t.Weapon.FireWhileMoving = true;
	Check("unit fire error: MobileFire and FireWhileMoving", Unit(t) == 0);
	t.Weapon.UseFireParticles = true;
	Check("unit fire error: fire particles while moving", Unit(t) == 7);
	t.Weapon.UseFireParticles = false;
	t.Unit.TemporalImUsing = reinterpret_cast<TemporalClass *>(&t.Other); // only tested against null
	Check("unit fire error: a temporal weapon at work while moving", Unit(t) == 7);
	t.Unit.TemporalImUsing = nullptr;
	t.Unit.Destination = nullptr;
	t.Weapon.FireWhileMoving = false;
	t.Type.MobileFire = false;

	t.Unit.unknown_bool_6AF = true;
	Check("unit fire error: rotating", Unit(t) == 4);
	t.Unit.IsFiring = true;
	Check("unit fire error: rotating while firing", Unit(t) == 0);
	t.Unit.IsFiring = false;
	t.Unit.unknown_bool_6AF = false;

	Turn(t.Unit.PrimaryFacing, 0x900);
	Check("unit fire error: facing 0x900 away", Unit(t) == 2);
	t.Bullet.ROT = 5;
	Check("unit fire error: a homing projectile 0x900 away", Unit(t) == 0);
	Turn(t.Unit.PrimaryFacing, 0x800);
	Check("unit fire error: a homing projectile 0x1100 away", Unit(t) == 2);
	t.Weapon.OmniFire = true;
	Check("unit fire error: OmniFire", Unit(t) == 0);
	t.Weapon.OmniFire = false;
	t.Bullet.ROT = 0;
	Turn(t.Unit.PrimaryFacing, -0x1100 + 0x700);
	Check("unit fire error: facing 0x700 away", Unit(t) == 0);
	Turn(t.Unit.PrimaryFacing, -0x700);
	t.Type.Turret = true;
	Turn(t.Unit.SecondaryFacing, -0x900);
	Check("unit fire error: the turret 0x900 away", Unit(t) == 2);
	Turn(t.Unit.SecondaryFacing, 0x900);
	Check("unit fire error: the turret toward it", Unit(t) == 0);
	t.Type.Turret = false;

	// A healer: only something strange below the rules' health.
	t.Weapon.Damage = -50;
	worldPointer->Rules.unknown_double_16F8 = 1.0;
	t.Target.Health = 50;
	Check("unit fire error: a healer at a hurt vehicle", Unit(t) == 0);
	t.Target.Health = 100;
	Check("unit fire error: a healer at a healthy vehicle", Unit(t) == 5);
	t.TargetType.NonVehicle = true;
	t.Target.Health = 50;
	Check("unit fire error: a healer at a non-vehicle", Unit(t) == 5);
	t.TargetType.NonVehicle = false;
	t.Target.Health = 100;
	t.Weapon.Damage = 50;
}

void TestRock(Things & t)
{
	Arm(t);
	VoxLib body{};
	t.Type.MainVoxel.VXL = &body;
	t.Type.Weight = 1.0;
	t.Unit.PrimaryFacing.SetCurrent(DirStruct{0x3FFF, 0});
	CoordStruct const at = t.Unit.Location;

	// From behind along X: forward, halved without the flag, at most 0.05.
	CoordStruct from{at.X - 300, at.Y, 0};
	t.Unit.TechnoClass::vt_entry_3D8(&from, 2.0f, false);
	Check("rock: forward, halved", t.Unit.RockingForwardsPerFrame == 0.05f * 0.5f);
	Check("rock: nothing sideways", t.Unit.RockingSidewaysPerFrame == 0.0f);
	t.Unit.TechnoClass::vt_entry_3D8(&from, 2.0f, true);
	Check("rock: forward, whole", t.Unit.RockingForwardsPerFrame == 0.05f);

	// From the side: across, signed so that the parts rebuild it.
	from = CoordStruct{at.X, at.Y - 300, 0};
	t.Unit.TechnoClass::vt_entry_3D8(&from, 2.0f, true);
	Check("rock: sideways", t.Unit.RockingSidewaysPerFrame == 0.05f);
	Check("rock: nothing forward", t.Unit.RockingForwardsPerFrame == 0.0f);
	from = CoordStruct{at.X, at.Y + 300, 0};
	t.Unit.TechnoClass::vt_entry_3D8(&from, 2.0f, true);
	Check("rock: the other side", t.Unit.RockingSidewaysPerFrame == -0.05f);

	// Below the cap: (0.04 - 300 * 0.000025) * 0.5 / weight 1.
	from = CoordStruct{at.X - 300, at.Y, 0};
	t.Unit.TechnoClass::vt_entry_3D8(&from, 0.5f, true);
	Check("rock: the strength", std::fabs(t.Unit.RockingForwardsPerFrame - 0.01625f) < 1e-6f);
	t.Type.Weight = 2.0;
	t.Unit.RockingForwardsPerFrame = 7.0f;
	t.Unit.RockingSidewaysPerFrame = 7.0f;
	t.Unit.TechnoClass::vt_entry_3D8(&from, 0.5f, true);
	Check("rock: too weak (under 0.01) does nothing", t.Unit.RockingForwardsPerFrame == 7.0f
		&& t.Unit.RockingSidewaysPerFrame == 7.0f);
	t.Type.Weight = 1.0;
	from = at;
	t.Unit.TechnoClass::vt_entry_3D8(&from, 2.0f, true);
	Check("rock: a blast where the vehicle is does nothing", t.Unit.RockingForwardsPerFrame == 7.0f);
	from = CoordStruct{at.X - 300, at.Y, 0};
	body.Initialized = true;
	t.Unit.TechnoClass::vt_entry_3D8(&from, 2.0f, true);
	Check("rock: a voxel that did not load", t.Unit.RockingForwardsPerFrame == 7.0f);
	body.Initialized = false;
	t.Type.MainVoxel.VXL = nullptr;
	t.Unit.TechnoClass::vt_entry_3D8(&from, 2.0f, true);
	Check("rock: no voxel", t.Unit.RockingForwardsPerFrame == 7.0f);
}

} // namespace

int main()
{
	World world;
	worldPointer = &world;
	Things * const things = new Things;
	TestTechno(*things);
	TestUnit(*things);
	TestRock(*things);
	things->Unit.Limbo();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
