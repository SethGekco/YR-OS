// VERIFIES 0x736990
// VERIFIES 0x736CA0
// VERIFIES 0x736D50
// VERIFIES 0x736DF0
// VERIFIES 0x737180
// VERIFIES 0x738680
// VERIFIES 0x741340
// Expected values by hand from the pseudocode and the disassembly: a
// vehicle's turret and body turning (UpdateRotation 0x736990), the reload
// held while moving (slot 265, 0x736CA0), may-deploy-now (slot 313,
// 0x736D50), the firing step per fire error (UpdateFiring 0x736DF0, the
// error scripted through slot 240), the visceroid's frames, merging and
// wandering (0x737180, the cell question of slot 107 scripted), the death
// blast's animations (Explode 0x738680) and the vehicle's shot (slot 243,
// 0x741340, around TechnoClass::Fire 0x6FDD50, whose projectile comes
// from a recorded class factory and launches at once). Random draws are
// predicted with a copy of the scenario's generator. Directions: east of a
// unit is 0x3FFF (GetTargetDirection, converted: angle 0 chopped).
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ground/groundtype.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "platform/com.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cstring>

using namespace W12n;

namespace {

World * world = nullptr;

// The projectiles TechnoClass::Fire makes: BulletTypeClass::CreateBullet
// asks the class factory (0x46B050), which answers `nextShot` (a failure
// while it is null); the launch (slot 124) is recorded and always taken.
struct Shot : FakeBullet
{
	bool MoveTo(CoordStruct const &, Vector3D<double> const &) override
	{
		++Launches;
		return true;
	}
	int Launches = 0;
};

ClassID const BulletClassId{0x0E272DC9, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
Shot * nextShot = nullptr;
int shotsMade = 0;

long MakeShot(ClassID const &, void ** out)
{
	++shotsMade; // asked for, made or not
	if (nextShot == nullptr) {
		*out = nullptr;
		return static_cast<long>(0x80004005u); // E_FAIL
	}
	*out = static_cast<BulletClass *>(nextShot);
	return 0;
}

struct Things
{
	HouseClass House;
	HouseClass Enemy;
	HouseTypeClass Country; // the target's country (armor 1), for the shot's damage estimate
	UnitTypeClass Type;
	UnitTypeClass TargetType;
	WeaponTypeClass Weapon;
	WarheadTypeClass Warhead;
	BulletTypeClass Bullet;
	Vehicle Unit;
	Vehicle Target;
	Motor Loco;
};

// A unit at (5, 5) with a turret type and a weapon, a vehicle at (6, 5)
// as its target, facings at 0 that turn 4 steps a frame.
void Arm(Things & t)
{
	t.House.ArrayIndex = 0;
	t.Enemy.ArrayIndex = 1;
	t.Weapon = WeaponTypeClass{};
	t.Weapon.Projectile = &t.Bullet;
	t.Weapon.Warhead = &t.Warhead;
	t.Weapon.Range = 1024;
	t.Weapon.Damage = 50;
	t.Weapon.Burst = 1;
	t.Type.Weapon[0].WeaponType = &t.Weapon;
	t.Type.Weapon[0].TurretLocked = false;
	t.Type.Weapon[1].WeaponType = nullptr;
	t.Type.Strength = 100;
	t.Type.Turret = true;
	t.Type.TurretSpins = false;
	t.Type.SpeedType = 2;
	t.TargetType.Strength = 100;
	t.Unit.Type = &t.Type;
	t.Unit.Owner = &t.House;
	t.Unit.Locomotor = &t.Loco;
	t.Unit.Ammo = -1;
	Place(t.Unit, Centre(5, 5));
	t.Target.Type = &t.TargetType;
	t.Target.Owner = &t.Enemy;
	Place(t.Target, Centre(6, 5));
	t.Unit.Target = &t.Target;
	t.Unit.Destination = nullptr;
	t.Unit.unknown_bool_6AF = false;
	t.Unit.PrimaryFacing = FacingClass(4);
	t.Unit.SecondaryFacing = FacingClass(4);
	t.Unit.LastFireBulletFrame = 0;
	t.Unit.BunkerLinkedItem = nullptr;
	t.Loco.Moving = false;
}

void TestRotation(Things & t)
{
	Arm(t);
	t.Unit.UpdateRotation();
	CheckIs("rotation: turret toward the target", Desired(t.Unit.SecondaryFacing), 0x3FFF);
	CheckIs("rotation: body left alone", Desired(t.Unit.PrimaryFacing), 0);
	Check("rotation: the turret turns", t.Unit.unknown_bool_6AF && t.Unit.TurretIsRotating == 1);

	Arm(t);
	t.Type.Weapon[0].TurretLocked = true;
	t.Unit.PrimaryFacing.SetCurrent(Dir(0x1000));
	t.Unit.UpdateRotation();
	CheckIs("rotation: a locked turret follows the body", Desired(t.Unit.SecondaryFacing), 0x1000);
	t.Type.Weapon[0].TurretLocked = false;

	Arm(t);
	t.Weapon.OmniFire = true;
	t.Unit.UpdateRotation();
	CheckIs("rotation: an OmniFire weapon leaves the turret", Desired(t.Unit.SecondaryFacing), 0);
	Check("rotation: not turning", !t.Unit.unknown_bool_6AF && t.Unit.TurretIsRotating == 0);
	t.Weapon.OmniFire = false;

	Arm(t);
	t.Unit.unknown_bool_6AF = true;
	t.Unit.LastFireBulletFrame = Unsorted::CurrentFrame;
	t.Unit.UpdateRotation();
	CheckIs("rotation: flag at +0x6AF skips the target", Desired(t.Unit.SecondaryFacing), 0);
	Check("rotation: the flag clears", !t.Unit.unknown_bool_6AF);

	// LIBRARY Delta6 (Phobos 0.6): a turret turning back to the body turns
	// to a new target at once; gamemd's finishes the turn first.
	// A vehicle that moves (Delta 6 keeps a Speed=0 one's turret still).
	int const savedDelay = world->Rules.GuardAreaTargetingDelay;
	int const savedSpeed = t.Type.Speed;
	world->Rules.GuardAreaTargetingDelay = 0;
	t.Type.Speed = 6;
	for (bool const delta6 : {false, true}) {
		if (delta6) {
			Library::Select(Library::Id::Delta6);
		}
		Arm(t);
		t.Unit.Target = nullptr;
		t.Unit.PrimaryFacing.SetCurrent(Dir(0x3000));
		t.Unit.LastFireBulletFrame = Unsorted::CurrentFrame - 5;
		t.Unit.UpdateRotation();
		// The next frame, still turning: the flag at +0x6AF is up.
		t.Unit.UpdateRotation();
		Check(delta6 ? "delta6 rotation: turning back" : "rotation: turning back",
			Desired(t.Unit.SecondaryFacing) == 0x3000 && t.Unit.unknown_bool_6AF);
		t.Unit.Target = &t.Target;
		t.Unit.UpdateRotation();
		if (delta6) {
			CheckIs("delta6 rotation: a new target at once", Desired(t.Unit.SecondaryFacing), 0x3FFF);
			// A turn toward a target is still finished first.
			Place(t.Target, Centre(5, 7));
			t.Unit.UpdateRotation();
			CheckIs("delta6 rotation: turning to a target, finished first", Desired(t.Unit.SecondaryFacing), 0x3FFF);
			Place(t.Target, Centre(6, 5));
		} else {
			CheckIs("rotation: turning back, the new target waits", Desired(t.Unit.SecondaryFacing), 0x3000);
		}
	}
	Library::Clear();
	world->Rules.GuardAreaTargetingDelay = savedDelay;
	t.Type.Speed = savedSpeed;
	t.Unit.TurretIsRotating = 0;

	// No turret, Track speed: the body is told only what it already does.
	Arm(t);
	t.Type.Turret = false;
	t.Type.SpeedType = 1;
	t.Unit.PrimaryFacing.SetCurrent(Dir(0x3FFF));
	t.Unit.PrimaryFacing.SetDesired(Dir(0x3FFF));
	t.Unit.UpdateRotation();
	CheckIs("rotation: tracked, facing it already", Desired(t.Unit.PrimaryFacing), 0x3FFF);
	Arm(t);
	t.Type.Turret = false;
	t.Type.SpeedType = 1;
	t.Unit.PrimaryFacing.SetCurrent(Dir(0x2000));
	t.Unit.UpdateRotation();
	CheckIs("rotation: tracked, facing elsewhere: no turn", Desired(t.Unit.PrimaryFacing), 0x2000);
	Check("rotation: no turret, TurretIsRotating untouched", t.Unit.TurretIsRotating == 0);
	t.Type.Turret = true;
	t.Type.SpeedType = 2;

	// TurretSpins: one eighth on from where the turret points.
	Arm(t);
	t.Type.TurretSpins = true;
	t.Unit.SecondaryFacing.SetCurrent(Dir(0x1234));
	t.Unit.UpdateRotation();
	// ((0x1234 >> 7) + 1) >> 1 = 0x12; + 8 = 0x1A; << 8.
	CheckIs("rotation: spinning turret", Desired(t.Unit.SecondaryFacing), 0x1A00);
	t.Type.TurretSpins = false;

	// An idle turret: back toward the destination, else the body.
	// [General] GuardAreaTargetingDelay 0 (the constructor's is 36): idle
	// 5 frames after the shot.
	world->Rules.GuardAreaTargetingDelay = 0;
	Arm(t);
	t.Unit.Target = nullptr;
	t.Unit.Destination = &t.Target;
	t.Unit.LastFireBulletFrame = Unsorted::CurrentFrame - 5;
	t.Unit.UpdateRotation();
	CheckIs("rotation: idle turret toward the destination", Desired(t.Unit.SecondaryFacing), 0x3FFF);
	Arm(t);
	t.Unit.Target = nullptr;
	t.Unit.PrimaryFacing.SetCurrent(Dir(0x3000));
	t.Unit.LastFireBulletFrame = Unsorted::CurrentFrame - 5;
	t.Unit.UpdateRotation();
	CheckIs("rotation: idle turret toward the body", Desired(t.Unit.SecondaryFacing), 0x3000);
	Arm(t);
	t.Unit.Target = nullptr;
	t.Unit.PrimaryFacing.SetCurrent(Dir(0x3000));
	t.Unit.LastFireBulletFrame = Unsorted::CurrentFrame - 4;
	t.Unit.UpdateRotation();
	CheckIs("rotation: shot too recently", Desired(t.Unit.SecondaryFacing), 0);
	// [General] GuardAreaTargetingDelay 10: idle 15 frames after the shot,
	// not 14.
	world->Rules.GuardAreaTargetingDelay = 10;
	Arm(t);
	t.Unit.Target = nullptr;
	t.Unit.PrimaryFacing.SetCurrent(Dir(0x3000));
	t.Unit.LastFireBulletFrame = Unsorted::CurrentFrame - 15;
	t.Unit.UpdateRotation();
	CheckIs("rotation: delay 10, 15 frames on: idle", Desired(t.Unit.SecondaryFacing), 0x3000);
	Arm(t);
	t.Unit.Target = nullptr;
	t.Unit.PrimaryFacing.SetCurrent(Dir(0x3000));
	t.Unit.LastFireBulletFrame = Unsorted::CurrentFrame - 14;
	t.Unit.UpdateRotation();
	CheckIs("rotation: delay 10, 14 frames on: too recent", Desired(t.Unit.SecondaryFacing), 0);
	world->Rules.GuardAreaTargetingDelay = 0;
	Arm(t);
	t.Unit.Target = nullptr;
	t.Unit.Destination = &t.Target;
	t.Unit.IsAttackedByLocomotor = true;
	t.Unit.UpdateRotation();
	CheckIs("rotation: held by a magnetron", Desired(t.Unit.SecondaryFacing), 0);
	t.Unit.IsAttackedByLocomotor = false;
	Arm(t);
	t.Unit.Target = nullptr;
	t.Unit.PrimaryFacing.SetCurrent(Dir(0x3000));
	t.Type.IsSimpleDeployer = true;
	t.Unit.Deployed = true;
	t.Unit.UpdateRotation();
	CheckIs("rotation: a deployed simple deployer", Desired(t.Unit.SecondaryFacing), 0);
	t.Type.IsSimpleDeployer = false;
	t.Unit.Deployed = false;

	// LIBRARY Delta6 TurretResponse= (Phobos 0.5): no keeps the idle
	// turret where it is; unset, a vehicle that moves turns it back and one
	// with Speed=0 does not; yes turns a Speed=0 one's back too.
	{
		char savedId[sizeof(t.Type.ID)];
		std::memcpy(savedId, t.Type.ID, sizeof(savedId));
		int const savedSpeed = t.Type.Speed;
		struct TurretCase
		{
			char const * Key;
			int Speed;
			int Desired;
			char const * What;
		};
		for (TurretCase const c : {TurretCase{"no", 4, 0, "delta6 TurretResponse=no: stays"},
				 TurretCase{nullptr, 4, 0x3000, "delta6 TurretResponse unset, moves: back to the body"},
				 TurretCase{nullptr, 0, 0, "delta6 TurretResponse unset, Speed=0: stays"},
				 TurretCase{"yes", 0, 0x3000, "delta6 TurretResponse=yes, Speed=0: back to the body"}}) {
			CCINIClass rules;
			std::strcpy(t.Type.ID, "W12NTURRET");
			if (c.Key != nullptr) {
				rules.WriteString("W12NTURRET", "TurretResponse", c.Key);
			}
			t.Type.Speed = c.Speed;
			Library::Clear();
			Library::Select(Library::Id::Delta6);
			Library::Read_Techno_Type(&t.Type, &rules);
			t.Type.Speed = c.Speed;
			Arm(t);
			t.Unit.Target = nullptr;
			t.Unit.PrimaryFacing.SetCurrent(Dir(0x3000));
			t.Unit.LastFireBulletFrame = Unsorted::CurrentFrame - 5;
			t.Unit.UpdateRotation();
			CheckIs(c.What, Desired(t.Unit.SecondaryFacing), c.Desired);
		}
		Library::Clear();
		std::memcpy(t.Type.ID, savedId, sizeof(savedId));
		t.Type.Speed = savedSpeed;
	}
}

void TestReload(Things & t)
{
	Arm(t);
	t.Type.Ammo = -1;
	t.Loco.Moving = true;
	t.Unit.ReloadTimer.StartTime = Unsorted::CurrentFrame - 10;
	t.Unit.ReloadTimer.TimeLeft = 20;
	t.Unit.Reload();
	Check("reload: moving holds one frame", t.Unit.ReloadTimer.StartTime == Unsorted::CurrentFrame
		&& t.Unit.ReloadTimer.TimeLeft == 11);
	t.Unit.ReloadTimer.StartTime = -1;
	t.Unit.ReloadTimer.TimeLeft = 7;
	t.Unit.Reload();
	Check("reload: a stopped timer starts", t.Unit.ReloadTimer.StartTime == Unsorted::CurrentFrame
		&& t.Unit.ReloadTimer.TimeLeft == 8);
	t.Unit.ReloadTimer.StartTime = Unsorted::CurrentFrame - 50;
	t.Unit.ReloadTimer.TimeLeft = 20;
	t.Unit.Reload();
	Check("reload: run out, left alone", t.Unit.ReloadTimer.StartTime == Unsorted::CurrentFrame - 50
		&& t.Unit.ReloadTimer.TimeLeft == 20);
	t.Type.MobileFire = true;
	t.Unit.ReloadTimer.StartTime = Unsorted::CurrentFrame - 10;
	t.Unit.Reload();
	CheckIs("reload: MobileFire", t.Unit.ReloadTimer.StartTime, Unsorted::CurrentFrame - 10);
	t.Type.MobileFire = false;
	t.Loco.Moving = false;
	t.Unit.Reload();
	CheckIs("reload: standing", t.Unit.ReloadTimer.StartTime, Unsorted::CurrentFrame - 10);
}

void TestCanDeploy(Things & t)
{
	Arm(t);
	static BuildingTypeClass tickTank;
	tickTank.TickTank = true;
	t.Type.DeployToFire = true;
	Check("deploy now: DeployToFire", t.Unit.CanDeployNow());
	t.Type.DeployToFire = false;
	Check("deploy now: nothing to deploy into", !t.Unit.CanDeployNow());
	t.Type.DeploysInto = &tickTank;
	t.House.IsHumanPlayer = false;
	bool const buildable = GroundType::Array[static_cast<int>(LandType::Clear)].Buildable;
	GroundType::Array[static_cast<int>(LandType::Clear)].Buildable = true;
	Check("deploy now: a computer's tick tank at a vehicle", t.Unit.CanDeployNow());
	world->At(5, 5).SlopeIndex = 2;
	Check("deploy now: not on a slope", !t.Unit.CanDeployNow());
	world->At(5, 5).SlopeIndex = 0;
	t.Unit.Target = world->Pointers[5 * 0x200 + 6];
	Check("deploy now: not at a cell", !t.Unit.CanDeployNow());
	t.Unit.Target = &t.Target;
	t.House.IsHumanPlayer = true;
	Check("deploy now: not a human's", !t.Unit.CanDeployNow());
	t.House.IsHumanPlayer = false;
	tickTank.TickTank = false;
	Check("deploy now: not a tick tank", !t.Unit.CanDeployNow());
	GroundType::Array[static_cast<int>(LandType::Clear)].Buildable = buildable;
	t.Type.DeploysInto = nullptr;
}

// The real shot (TechnoClass::Fire) estimates its damage against the
// target (EstimateDamage), which asks the target's country and the
// firer's ArmorMultiplier; both are given for the firing tests and taken
// away again after them.
// LIBRARY Delta4 (Phobos 0.4): a DeployToFire vehicle that deploys into a
// building asks the building's placement rules where it stands (a
// WaterBound one on water), gamemd buildable ground.
struct Placing : BuildingTypeClass
{
	bool CanPlaceHere(CellStruct * cell, HouseClass *) const override
	{
		++Asked;
		Last = *cell;
		return cell->X == Accept.X && cell->Y == Accept.Y;
	}
	mutable int Asked = 0;
	mutable CellStruct Last{};
	CellStruct Accept{};
};

void TestDeployHere(Things & t)
{
	Arm(t);
	static Placing yard;
	t.Type.DeployToFire = true;
	t.Type.DeploysInto = &yard;
	bool const buildable = GroundType::Array[static_cast<int>(LandType::Clear)].Buildable;
	GroundType::Array[static_cast<int>(LandType::Clear)].Buildable = true;
	CoordStruct const here = Centre(5, 5);
	yard.Accept = CellStruct{9, 9};
	t.Bullet.AG = true;
	for (double & verse : t.Warhead.Verses) {
		verse = 1.0;
	}
	// The target answers its layer, the ground, through a locomotor
	// (without one the executable raises E_POINTER: the build without
	// fixes).
	struct OnGround : FakeLocomotion
	{
		Layer OPENYR_SYSTEM_CALL In_Which_Layer() override { return Layer::Ground; }
	};
	static OnGround targetLegs;
	t.Target.Locomotor = &targetLegs;

	Library::Clear();
	Library::Select(Library::Id::Delta3);
	Check("delta3: buildable ground", Library::Delta4::Deploy_Here(&t.Unit, here) && yard.Asked == 0);
	Check("delta3: no MUST_DEPLOY on buildable ground", t.Unit.UnitClass::GetFireError(&t.Target, 0, false) != 11);
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	Check("delta4: the building's rules refuse", !Library::Delta4::Deploy_Here(&t.Unit, here) && yard.Asked == 1
		&& yard.Last.X == 5 && yard.Last.Y == 5);
	Check("delta4: MUST_DEPLOY where it cannot", t.Unit.UnitClass::GetFireError(&t.Target, 0, false) == 11);
	yard.Accept = CellStruct{5, 5};
	Check("delta4: the building's rules allow", Library::Delta4::Deploy_Here(&t.Unit, here));
	Check("delta4: no MUST_DEPLOY where it can", t.Unit.UnitClass::GetFireError(&t.Target, 0, false) != 11);
	GroundType::Array[static_cast<int>(LandType::Clear)].Buildable = false;
	Check("delta4: not buildable ground, the building allows", Library::Delta4::Deploy_Here(&t.Unit, here));
	t.Type.DeploysInto = nullptr;
	Check("delta4: nothing to deploy into, gamemd's ground", !Library::Delta4::Deploy_Here(&t.Unit, here));
	Library::Clear();
	GroundType::Array[static_cast<int>(LandType::Clear)].Buildable = buildable;
	t.Type.DeployToFire = false;
	t.Target.Locomotor = nullptr;
}

void GiveArmor(Things & t)
{
	t.Enemy.Type = &t.Country;
	t.Unit.ArmorMultiplier = 1.0;
}

void TakeArmor(Things & t)
{
	t.Enemy.Type = nullptr;
	t.Unit.ArmorMultiplier = 0.0;
}

void TestFiring(Things & t)
{
	GiveArmor(t);
	static Shot shot;
	nextShot = &shot;
	shotsMade = 0;
	Platform_RegisterComClass(BulletClassId, MakeShot);
	int & fired = shotsMade;

	Arm(t);
	t.Unit.ErrorScripted = true;
	t.Unit.FireError = 0;
	t.Unit.TurretAnimFrame = 0;
	t.Unit.IsFiring = true;
	t.Unit.UpdateFiring();
	CheckIs("firing: OK fires once", fired, 1);
	Check("firing: OK clears IsFiring", !t.Unit.IsFiring);
	CheckIs("firing: OK steps the turret frame", t.Unit.TurretAnimFrame, 1);

	t.Type.unknown_E10 = true;
	t.Unit.IsFiring = true;
	t.Unit.UpdateFiring();
	Check("firing: flag at +0xE10 keeps IsFiring", t.Unit.IsFiring);
	t.Type.unknown_E10 = false;

	// A visceroid shows its attack frame for the eighth it faces.
	t.Type.SmallVisceroid = true;
	t.Unit.UpdateFiring();
	CheckIs("firing: visceroid frame east", t.Unit.Animation.Value, 110);
	Check("firing: visceroid frame timing", t.Unit.Animation.Rate == 5 && t.Unit.Animation.Timer.TimeLeft == 5
		&& t.Unit.Animation.Timer.StartTime == Unsorted::CurrentFrame);
	t.Type.SmallVisceroid = false;

	// May deploy to fire: Unload is queued instead.
	t.Type.DeployToFire = true;
	fired = 0;
	t.Unit.QueuedMission = Mission::None;
	t.Unit.TurretAnimFrame = 0;
	t.Unit.UpdateFiring();
	Check("firing: deploy instead", t.Unit.QueuedMission == Mission::Unload && fired == 0 && t.Unit.TurretAnimFrame == 0);
	t.Unit.FireError = 2;
	t.Unit.QueuedMission = Mission::None;
	t.Unit.UpdateFiring();
	Check("firing: FACING deploys too", t.Unit.QueuedMission == Mission::Unload);
	t.Type.DeployToFire = false;

	// FACING: the turret turns; without a turret the body (standing).
	Arm(t);
	t.Unit.ErrorScripted = true;
	t.Unit.FireError = 2;
	t.Unit.UpdateFiring();
	CheckIs("firing: FACING turns the turret", Desired(t.Unit.SecondaryFacing), 0x3FFF);
	CheckIs("firing: FACING no turret frame", t.Unit.TurretAnimFrame, 0);
	Arm(t);
	t.Unit.ErrorScripted = true;
	t.Unit.FireError = 2;
	t.Type.HasTurret = true;
	t.Unit.UpdateFiring();
	Check("firing: FACING, body and turret", Desired(t.Unit.PrimaryFacing) == 0x3FFF
		&& Desired(t.Unit.SecondaryFacing) == 0x3FFF);
	Arm(t);
	t.Unit.ErrorScripted = true;
	t.Unit.FireError = 2;
	t.Loco.Moving = true;
	t.Unit.UpdateFiring();
	CheckIs("firing: FACING while moving", Desired(t.Unit.PrimaryFacing), 0);
	t.Type.HasTurret = false;

	// ILLEGAL for a healer: a healed vehicle is let go.
	Arm(t);
	t.Unit.ErrorScripted = true;
	t.Unit.FireError = 5;
	t.Weapon.Damage = -50;
	world->Rules.unknown_double_16F8 = 0.75;
	t.Target.Health = 50;
	t.Unit.TargetsSet = 0;
	t.Unit.UpdateFiring();
	CheckIs("firing: healer keeps a wounded vehicle", t.Unit.TargetsSet, 0);
	t.Target.Health = 75;
	t.Unit.UpdateFiring();
	Check("firing: healer drops a healed vehicle", t.Unit.TargetsSet == 1 && t.Unit.LastTargetSet == nullptr);
	t.Weapon.Damage = 50;
	t.Unit.TargetsSet = 0;
	t.Unit.UpdateFiring();
	CheckIs("firing: ILLEGAL, not a healer", t.Unit.TargetsSet, 0);

	// RANGE: uncloaks when close enough (TechnoClass's own test).
	Arm(t);
	t.Unit.ErrorScripted = true;
	t.Unit.FireError = 9;
	t.Unit.IsFiring = true;
	t.Unit.Uncloaks = 0;
	t.Unit.UpdateFiring();
	Check("firing: RANGE near", !t.Unit.IsFiring && t.Unit.Uncloaks == 1);
	Place(t.Target, Centre(12, 5));
	t.Unit.UpdateFiring();
	CheckIs("firing: RANGE far", t.Unit.Uncloaks, 1);
	t.Unit.FireError = 11;
	t.Unit.IsFiring = true;
	t.Unit.UpdateFiring();
	Check("firing: MUST_DEPLOY clears IsFiring", !t.Unit.IsFiring);
	t.Unit.FireError = 3;
	t.Unit.TurretAnimFrame = 0;
	t.Unit.UpdateFiring();
	CheckIs("firing: REARM steps the turret frame", t.Unit.TurretAnimFrame, 1);
	t.Unit.FireError = 4;
	t.Unit.UpdateFiring();
	CheckIs("firing: ROTATING does not", t.Unit.TurretAnimFrame, 1);

	// Gattling: up while it may fire, down otherwise; the frame steps
	// while the value is above zero.
	Arm(t);
	t.Unit.ErrorScripted = true;
	t.Type.IsGattling = true;
	t.Type.WeaponStages = 1;
	t.Type.WeaponStage[0] = 100;
	t.Type.RateUp = 5;
	t.Type.RateDown = 2;
	t.Unit.GattlingValue = 0;
	t.Unit.TurretAnimFrame = 0;
	t.Unit.FireError = 4;
	t.Unit.UpdateFiring();
	Check("firing: gattling up", t.Unit.GattlingValue == 5 && t.Unit.TurretAnimFrame == 1);
	t.Unit.FireError = 7;
	t.Unit.UpdateFiring();
	Check("firing: gattling down", t.Unit.GattlingValue == 3 && t.Unit.TurretAnimFrame == 2);
	t.Unit.Target = nullptr;
	t.Unit.UpdateFiring();
	t.Unit.UpdateFiring();
	Check("firing: no target, down to zero", t.Unit.GattlingValue == 0 && t.Unit.TurretAnimFrame == 3);
	t.Type.IsGattling = false;
	t.Unit.TurretAnimFrame = 0;
	t.Unit.UpdateFiring();
	CheckIs("firing: no target, nothing", t.Unit.TurretAnimFrame, 0);

	// LIBRARY Delta6 Burst.NoDelay= (Phobos 0.5): a burst of three in one
	// step, no delay within it (GetROF 0); Delta 5 one shot.
	{
		CCINIClass rules;
		rules.WriteString("W12NBURST", "Burst.NoDelay", "yes");
		for (Library::Id const id : {Library::Id::Delta5, Library::Id::Delta6}) {
			bool const six = id == Library::Id::Delta6;
			Arm(t);
			std::strcpy(t.Weapon.ID, "W12NBURST");
			t.Weapon.Burst = 3;
			t.Weapon.ROF = 40;
			Library::Clear();
			Library::Select(id);
			Library::Read_Weapon_Type(&t.Weapon, &rules);
			t.Unit.ErrorScripted = true;
			t.Unit.FireError = 0;
			t.Unit.CurrentBurstIndex = 0;
			fired = 0;
			t.Unit.UpdateFiring();
			CheckIs(six ? "delta6 Burst.NoDelay: three shots in one step" : "delta5 Burst.NoDelay: one shot", fired,
				six ? 3 : 1);
			CheckIs(six ? "delta6 Burst.NoDelay: the burst done" : "delta5 Burst.NoDelay: the burst under way",
				t.Unit.CurrentBurstIndex, six ? 0 : 1);
			t.Unit.CurrentBurstIndex = 1;
			int const savedDelay = t.Type.BurstDelay[0];
			t.Type.BurstDelay[0] = 7;
			CheckIs(six ? "delta6 Burst.NoDelay: no delay within the burst" : "delta5: BurstDelay0 within the burst",
				t.Unit.GetROF(0), six ? 0 : 7);
			t.Type.BurstDelay[0] = savedDelay;
			t.Unit.CurrentBurstIndex = 0;
		}
		Library::Clear();
		t.Weapon.ID[0] = '\0';
		t.Weapon.Burst = 1;
	}
	t.Unit.ErrorScripted = false;	TakeArmor(t);
}

void TestVisceroid(Things & t)
{
	Arm(t);
	t.Unit.Target = nullptr;
	t.Type.Turret = false;
	t.Unit.Animation.Value = 92;
	t.Unit.Animation.Timer.StartTime = 3;
	t.Unit.UpdateVisceroid();
	Check("visceroid: attack frames run on", t.Unit.Animation.Value == 92 && t.Unit.Animation.Timer.StartTime == 3);

	Randomizer copy = world->Scenario.Random;
	int const cycle = copy.RandomRanged(0, 2) * 30;
	t.Unit.Animation.Value = 94;
	t.Unit.UpdateVisceroid();
	Check("visceroid: back to an idle cycle", t.Unit.Animation.Value == cycle && t.Unit.Animation.Rate == 1
		&& t.Unit.Animation.Timer.TimeLeft == 1 && t.Unit.Animation.Timer.StartTime == Unsorted::CurrentFrame);

	// Idle frames: frame 29 of a cycle draws a new cycle; then a moving
	// visceroid stops there.
	t.Loco.Moving = true;
	copy = world->Scenario.Random;
	int const next = copy.RandomRanged(0, 2) * 30;
	t.Unit.Animation.Value = 29;
	t.Unit.DestinationsSet = 0;
	t.Unit.UpdateVisceroid();
	Check("visceroid: a new cycle", t.Unit.Animation.Value == next && t.Unit.DestinationsSet == 0);
	t.Unit.Animation.Value = 10;
	t.Unit.UpdateVisceroid();
	CheckIs("visceroid: mid-cycle kept", t.Unit.Animation.Value, 10);
	t.Loco.Moving = false;

	// A small one next to another small one: the other comes over.
	static Vehicle other;
	other.Type = &t.Type;
	other.Destination = nullptr;
	other.Target = nullptr;
	t.Type.SmallVisceroid = true;
	CellClass & east = world->At(5 + Unsorted::AdjacentCell[2].X, 5 + Unsorted::AdjacentCell[2].Y);
	east.FirstObject = &other;
	t.Unit.unknown_int_6D4 = 3;
	t.Unit.UpdateVisceroid();
	Check("visceroid: the other merges", other.DestinationsSet == 1 && other.LastDestinationSet == &t.Unit
		&& t.Unit.unknown_int_6D4 == -1 && t.Unit.DestinationsSet == 0);
	other.Target = &t.Target;
	other.DestinationsSet = 0;
	t.Unit.unknown_int_6D4 = 3;
	t.Unit.UpdateVisceroid();
	Check("visceroid: a busy other: nothing", other.DestinationsSet == 0 && t.Unit.unknown_int_6D4 == 3
		&& t.Unit.DestinationsSet == 0);
	east.FirstObject = nullptr;
	t.Type.SmallVisceroid = false;

	// Wandering: a new direction drawn; a free cell is headed for.
	t.Unit.OccupiedScripted = true;
	t.Unit.Occupied = 0;
	t.Unit.unknown_int_6D4 = -1;
	copy = world->Scenario.Random;
	int const direction = copy.RandomRanged(0, 7);
	t.Unit.UpdateVisceroid();
	CellClass * const to = &world->At(5 + Unsorted::AdjacentCell[direction].X, 5 + Unsorted::AdjacentCell[direction].Y);
	Check("visceroid: wanders", t.Unit.unknown_int_6D4 == direction && t.Unit.DestinationsSet == 1
		&& t.Unit.LastDestinationSet == to);
	Check("visceroid: asked about that cell", t.Unit.LastOccupiedCell == to && t.Unit.LastOccupiedFacing == direction
		&& t.Unit.LastOccupiedSource == &world->At(5, 5) && t.Unit.LastOccupiedAlt);
	// The kept direction: RandomRanged(0, 2) not 0 keeps it.
	// (TechnoClass::SetDestination, the fake's base, keeps no destination.)
	copy = world->Scenario.Random;
	int const keep = copy.RandomRanged(0, 2);
	int const expected = keep == 0 ? copy.RandomRanged(0, 7) : direction;
	t.Unit.Occupied = 1;
	t.Unit.DestinationsSet = 0;
	t.Unit.UpdateVisceroid();
	Check("visceroid: blocked: nothing, direction forgotten", t.Unit.DestinationsSet == 0 && t.Unit.unknown_int_6D4 == -1
		&& t.Unit.LastOccupiedFacing == expected);
	t.Unit.Destination = &t.Target;
	t.Unit.OccupiedAsked = 0;
	t.Unit.UpdateVisceroid();
	CheckIs("visceroid: busy: no wandering", t.Unit.OccupiedAsked, 0);
	t.Unit.OccupiedScripted = false;
	t.Type.Turret = true;
}

void TestExplode(Things & t)
{
	Arm(t);
	static AnimTypeClass blasts[3];
	static AnimTypeClass wrecks[2];
	for (AnimTypeClass & type : blasts) {
		type.End = 10;
		type.Rate = 1;
	}
	for (AnimTypeClass & type : wrecks) {
		type.End = 10;
		type.Rate = 1;
	}
	AnimTypeClass * blastItems[3] = {&blasts[0], &blasts[1], &blasts[2]};
	AnimTypeClass * wreckItems[2] = {&wrecks[0], &wrecks[1]};
	LentArray<AnimTypeClass *> lentBlasts(t.Type.Explosion, blastItems, 3);
	LentArray<AnimTypeClass *> lentWrecks(t.Type.DestroyAnim, wreckItems, 2);
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;

	Randomizer copy = world->Scenario.Random;
	AnimTypeClass * const blast = blastItems[static_cast<unsigned>(copy.Random()) % 3u];
	AnimTypeClass * const wreck = wreckItems[static_cast<unsigned>(copy.Random()) % 2u];
	// An animation takes its place (and Location) only in a running game
	// (ObjectClass::Unlimbo).
	Game::IsActive = true;
	t.Unit.Explode();
	Game::IsActive = false;
	Check("explode: two animations", AnimClass::Array.Count == anims + 2);
	Check("explode: the drawn blast, then wreck", AnimClass::Array.Count == anims + 2
		&& AnimClass::Array.Items[anims]->Type == blast && AnimClass::Array.Items[anims + 1]->Type == wreck);
	Check("explode: at the unit", AnimClass::Array.Count == anims + 2
		&& AnimClass::Array.Items[anims]->Location.X == t.Unit.Location.X
		&& AnimClass::Array.Items[anims]->Location.Y == t.Unit.Location.Y);
	DropAnims(anims, destroyed);

	// An Explodes type with ammunition: always the last blast.
	t.Type.Explodes = true;
	t.Type.Ammo = 3;
	t.Unit.Ammo = 1;
	t.Unit.Explode();
	Check("explode: the last blast", AnimClass::Array.Count == anims + 2 && AnimClass::Array.Items[anims]->Type == &blasts[2]);
	DropAnims(anims, destroyed);
	t.Unit.Ammo = 0;
	copy = world->Scenario.Random;
	AnimTypeClass * const drawn = blastItems[static_cast<unsigned>(copy.Random()) % 3u];
	t.Unit.Explode();
	Check("explode: out of ammunition: drawn", AnimClass::Array.Count == anims + 2 && AnimClass::Array.Items[anims]->Type == drawn);
	DropAnims(anims, destroyed);
	t.Type.Explodes = false;
	t.Type.Ammo = -1;

	t.Type.Explosion.Count = 0;
	t.Type.DestroyAnim.Count = 0;
	t.Unit.Explode();
	CheckIs("explode: no lists, nothing", AnimClass::Array.Count, anims);
	DropAnims(anims, destroyed);
}

void TestFire(Things & t)
{
	Arm(t);
	GiveArmor(t);
	static Shot bullet;
	nextShot = &bullet;
	shotsMade = 0;
	Platform_RegisterComClass(BulletClassId, MakeShot);
	int & fired = shotsMade;
	t.Unit.ErrorScripted = true;
	t.Unit.FireError = 0;
	t.Type.FiringFrames = 3;
	t.Unit.CurrentFiringFrame = -1;
	Check("fire: the bullet", t.Unit.Fire(&t.Target, 0) == &bullet);
	Check("fire: TechnoClass's shot made and launched", fired == 1 && bullet.Owner == &t.Unit
		&& bullet.Target == &t.Target && bullet.Type == &t.Bullet && bullet.WeaponType == &t.Weapon
		&& bullet.Launches == 1);
	CheckIs("fire: firing frames start", t.Unit.CurrentFiringFrame, 5);

	// A sync frame due for the burst: the firing frame stays.
	t.Type.FiringSyncFrame[0] = 2;
	t.Unit.CurrentFiringFrame = 4;
	t.Unit.CurrentBurstIndex = 0;
	t.Unit.Fire(&t.Target, 0);
	CheckIs("fire: sync frame due", t.Unit.CurrentFiringFrame, 4);
	t.Unit.CurrentBurstIndex = 3;
	t.Type.FiringSyncFrame[1] = -1; // the loading-path type leaves 0
	t.Weapon.Burst = 2; // index 1: FiringSyncFrame[1] is -1
	t.Unit.Fire(&t.Target, 0);
	CheckIs("fire: no sync frame for that shot", t.Unit.CurrentFiringFrame, 5);
	t.Type.FiringSyncFrame[0] = -1;
	t.Weapon.Burst = 1;

	// A magazine starts reloading; DisguiseWhenStill restarts the blink.
	t.Type.Ammo = 4;
	t.Unit.Ammo = 2;
	t.Type.Reload = 30;
	t.Unit.ReloadTimer.StartTime = -1;
	t.Type.DisguiseWhenStill = true;
	t.Unit.DisguiseBlinkTimer.StartTime = -1;
	t.Unit.DisguiseBlinkTimer.TimeLeft = 9;
	t.Weapon.DisguiseFakeBlinkTime = 33;
	t.Unit.Fire(&t.Target, 0);
	t.Weapon.DisguiseFakeBlinkTime = 0;
	CheckIs("fire: reload starts", t.Unit.ReloadTimer.StartTime, Unsorted::CurrentFrame);
	Check("fire: blink restarts for the weapon's DisguiseFakeBlinkTime", t.Unit.DisguiseBlinkTimer.StartTime == Unsorted::CurrentFrame
		&& t.Unit.DisguiseBlinkTimer.TimeLeft == 33);
	t.Type.ManualReload = true;
	t.Unit.ReloadTimer.StartTime = -1;
	t.Unit.Fire(&t.Target, 0);
	CheckIs("fire: manual reload", t.Unit.ReloadTimer.StartTime, -1);
	t.Type.ManualReload = false;
	t.Type.DisguiseWhenStill = false;
	t.Type.Ammo = -1;

	// A Scalable projectile is scaled (BulletClass::InitScalable lists it).
	BulletClass::ScalableBullets.Clear();
	t.Bullet.Scalable = true;
	t.Unit.Fire(&t.Target, 0);
	Check("fire: a Scalable bullet is listed", BulletClass::ScalableBullets.Count == 1
		&& BulletClass::ScalableBullets.Items[0] == &bullet);
	t.Bullet.Scalable = false;
	t.Unit.Fire(&t.Target, 0);
	CheckIs("fire: another is not", BulletClass::ScalableBullets.Count, 1);
	BulletClass::ScalableBullets.Clear();

	fired = 0;
	nextShot = nullptr;
	t.Unit.CurrentFiringFrame = -1;
	Check("fire: no bullet", t.Unit.Fire(&t.Target, 0) == nullptr && fired == 1 && t.Unit.CurrentFiringFrame == -1);
	t.Unit.FireError = 5;
	fired = 0;
	Check("fire: an error: no shot", t.Unit.Fire(&t.Target, 0) == nullptr && fired == 0);
	t.Unit.FireError = 0;
	Check("fire: no weapon: no shot", t.Unit.Fire(&t.Target, 1) == nullptr && fired == 0);
	t.Unit.ErrorScripted = false;
	TakeArmor(t);
	Platform_ClearComClasses();
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	world = new World;
	Things * const things = new Things;
	TestRotation(*things);
	TestReload(*things);
	TestCanDeploy(*things);
	TestDeployHere(*things);
	TestFiring(*things);
	TestVisceroid(*things);
	TestExplode(*things);
	TestFire(*things);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
