// Projectiles: made by their type, starting a flight (wave 11b, lower
// range).
// VERIFIES 0x46B050 (BulletTypeClass::CreateBullet)
// VERIFIES 0x4E1130 (BulletData::Set (?))
// VERIFIES 0x468670 (BulletClass::MoveTo)
//
// Expected values by hand from the disassembly (the distances are whole
// numbers or their truncation, worked out by hand).
#include "w10a_world.h"

#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "display/displayclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "platform/com.h"
#include "runtime/fixes.h"
#include "types/weapontypeclass.h"

#include <cmath>

using namespace W10a;

namespace {

ClassID const BulletClassId{0x0E272DC9, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};

FakeBullet * nextBullet = nullptr;
int created = 0;
bool askedForUnknown = false;

long CreateFake(ClassID const & interfaceId, void ** out)
{
	++created;
	askedForUnknown = Platform_SameId(interfaceId, LocomotionClass::IID_IUnknown);
	*out = static_cast<BulletClass *>(nextBullet);
	return 0;
}

long CreateNothing(ClassID const &, void ** out)
{
	*out = nullptr;
	return static_cast<long>(0x80004005u); // E_FAIL
}

void Test_CreateBullet()
{
	static BulletTypeClass type;
	type.AnimRate = 3;
	FakeTechno firer(AbstractType::Unit);
	FakeTechno target(AbstractType::Unit);
	FakeBullet bullet;
	nextBullet = &bullet;
	Platform_RegisterComClass(BulletClassId, CreateFake);
	BulletClass * const made = type.CreateBullet(&target, &firer, 75, nullptr, 40, true);
	Check("create: the bullet the class makes, asked for IUnknown", made == &bullet && created == 1 && askedForUnknown);
	Check("create: filled in", bullet.Type == &type && bullet.Target == &target && bullet.Owner == &firer
		&& bullet.Health == 75 && bullet.Speed == 40 && bullet.Bright && bullet.AnimRateCounter == 3
		&& bullet.DamageMultiplier == 0x100 && bullet.InheritedColor == -1);
	Platform_RegisterComClass(BulletClassId, CreateNothing);
	Check("create: a failure answers null", type.CreateBullet(&target, &firer, 75, nullptr, 40, true) == nullptr);
	Platform_ClearComClasses();
	Check("create: no class registered, null", type.CreateBullet(&target, &firer, 75, nullptr, 40, true) == nullptr);
}

void Test_DataSet()
{
	BulletData data;
	Unsorted::CurrentFrame = 250;
	CoordStruct const from{1000, 2000, 30};
	CoordStruct const to{1300, 2400, 30};
	data.Set(&from, &to, 5, 3);
	Check("data: both timers start now", data.UnknownTimer.StartTime == 250 && data.ArmTimer.StartTime == 250);
	Check("data: the limit is at least the arming time", data.UnknownTimer.TimeLeft == 5 && data.ArmTimer.TimeLeft == 5);
	Check("data: headed for the target", data.Location.X == 1300 && data.Location.Y == 2400 && data.Location.Z == 30);
	CheckIs("data: 300 by 400, 500 away", data.Distance, 500);
	CoordStruct const high{1000, 2000, 130};
	data.Set(&high, &from, 2, 90);
	Check("data: a later limit is kept", data.UnknownTimer.TimeLeft == 90 && data.ArmTimer.TimeLeft == 2);
	CheckIs("data: straight down", data.Distance, 100);
	CoordStruct const odd{1001, 2001, 31};
	data.Set(&odd, &from, 0, 0);
	CheckIs("data: the square root of 3, truncated", data.Distance, 1);
	Unsorted::CurrentFrame = 100;
}

void Test_MoveTo()
{
	static BulletTypeClass type;
	type.Arm = 7;
	FakeTechno target(AbstractType::Unit);
	target.Location = CoordStruct{7 * 256 + 128, 5 * 256 + 128, 0};
	CoordStruct centre;
	target.GetCenterCoords(&centre);
	CoordStruct const start{5 * 256 + 10, 5 * 256 + 20, 500};
	Vector3D<double> const velocity{3.0, 4.0, 0.0};
	bool const active = Game::IsActive;
	Game::IsActive = true;

	// Not in limbo: nothing happens.
	{
		FakeBullet bullet;
		bullet.Type = &type;
		bullet.Target = &target;
		bullet.InLimbo = false;
		Check("move: not from outside limbo", !bullet.MoveTo(start, velocity) && bullet.Velocity.X == 0.0);
	}
	// A plain projectile: placed, aimed at the target's centre, armed after
	// the type's Arm.
	{
		FakeBullet bullet;
		bullet.Type = &type;
		bullet.Target = &target;
		bullet.IsAlive = true;
		Check("move: placed", bullet.MoveTo(start, velocity) && !bullet.InLimbo);
		Check("move: the velocity kept", bullet.Velocity.X == 3.0 && bullet.Velocity.Y == 4.0 && bullet.Velocity.Z == 0.0);
		Check("move: the start noted with its cell", bullet.SourceCoords.X == start.X && bullet.SourceCoords.Y == start.Y
			&& bullet.SourceCoords.Z == start.Z && bullet.LastMapCoords.X == 5 && bullet.LastMapCoords.Y == 5);
		Check("move: the target's centre", bullet.TargetCoords.X == centre.X && bullet.TargetCoords.Y == centre.Y
			&& bullet.TargetCoords.Z == centre.Z && bullet.Data.Location.X == centre.X && bullet.Data.Location.Y == centre.Y);
		CheckIs("move: armed after the type's Arm", bullet.Data.ArmTimer.TimeLeft, 7);
		CheckIs("move: no limit", bullet.Data.UnknownTimer.TimeLeft, 0x7FFFFFFF);
		// (-630, -108, 500): the square root of 658,564 is 811.5...
		CheckIs("move: the distance", bullet.Data.Distance, 811);
		DisplayClass::Instance.Remove(&bullet);
	}
	// Against an aircraft armed at once; a homing type's velocity comes out
	// at length one.
	{
		FakeTechno plane(AbstractType::Aircraft);
		plane.Location = target.Location;
		FakeBullet bullet;
		bullet.Type = &type;
		bullet.Target = &plane;
		type.ROT = 5;
		bullet.MoveTo(start, velocity);
		CheckIs("move, an aircraft: armed at once", bullet.Data.ArmTimer.TimeLeft, 0);
		Check("move, homing: length one", std::fabs(bullet.Velocity.X - 0.6) < 1e-12 && std::fabs(bullet.Velocity.Y - 0.8) < 1e-12
			&& bullet.Velocity.Z == 0.0);
		type.ROT = 0;
		DisplayClass::Instance.Remove(&bullet);
	}
	// An invisible projectile is at the aim at once, without speed.
	{
		FakeBullet bullet;
		bullet.Type = &type;
		bullet.Target = &target;
		bullet.Speed = 30;
		type.Inviso = true;
		bullet.MoveTo(start, velocity);
		Check("move, inviso: at the aim", bullet.Location.X == centre.X && bullet.Location.Y == centre.Y);
		Check("move, inviso: stopped", bullet.Speed == 0 && bullet.Velocity.X == 0.0 && bullet.Velocity.Y == 0.0
			&& bullet.Velocity.Z == 0.0);
		CheckIs("move, inviso: no way left", bullet.Data.Distance, 0);
		DisplayClass::Instance.Remove(&bullet);
	}
	// FlakScatter: two numbers drawn, the first in 0..BallisticScatter * 2
	// (+0x1734). The scatter itself is 0: with the fixes for a bullet
	// without a weapon type; in the default build (the executable reads the
	// Range unchecked) through a weapon whose Range is too long for any.
	{
		FakeBullet bullet;
		bullet.Type = &type;
		bullet.Target = &target;
		if constexpr (!Fixes::Enabled) {
			static WeaponTypeClass * const far = new WeaponTypeClass; // never deleted
			far->Range = 0x7FFFFFFF;
			bullet.WeaponType = far;
		}
		type.FlakScatter = true;
		RulesClass::Instance->BallisticScatter = 256;
		Randomizer mirror = ScenarioClass::Instance->Random;
		mirror.RandomRanged(0, 512);
		mirror.RandomRanged(0, 0x7FFFFFFE);
		bullet.MoveTo(start, velocity);
		Check("move, flak: two numbers drawn, the first up to 512", ScenarioClass::Instance->Random.Random() == mirror.Random());
		Check("move, flak, no scatter: at the aim", bullet.Location.X == centre.X && bullet.Location.Y == centre.Y);
		RulesClass::Instance->BallisticScatter = 0;
		type.FlakScatter = false;
		DisplayClass::Instance.Remove(&bullet);
	}
	type.Inviso = false;
	Game::IsActive = active;
}

// LIBRARY Delta4 ReturnWeapon= (Phobos 0.4): a projectile sent back from
// the detonation at a living firer.
struct Returner : FakeBullet
{
	bool MoveTo(CoordStruct const & where, Vector3D<double> const & velocity) override
	{
		++Moves;
		From = where;
		Heading = velocity;
		return true;
	}
	int Moves = 0;
	CoordStruct From{};
	Vector3D<double> Heading{};
};

Returner * nextReturner = nullptr;

long CreateReturner(ClassID const &, void ** out)
{
	*out = static_cast<BulletClass *>(nextReturner);
	return 0;
}

void Test_ReturnWeapon()
{
	BulletTypeClass & shell = *new BulletTypeClass("W11LRETSHELL"); // kept
	BulletTypeClass & back = *new BulletTypeClass("W11LRETBACK");   // kept
	WeaponTypeClass & weapon = *new WeaponTypeClass("W11LRETGUN");  // kept
	weapon.Projectile = &back;
	weapon.Damage = 30;
	weapon.Speed = 50;
	CCINIClass ini;
	ini.WriteString("W11LRETSHELL", "ReturnWeapon", "W11LRETGUN");
	FakeTechno firer(AbstractType::Unit);
	firer.IsAlive = true;
	firer.Location = CoordStruct{1000, 1000, 0};
	FakeBullet shot;
	shot.Type = &shell;
	shot.Owner = &firer;
	Returner returned;
	nextReturner = &returned;
	Platform_RegisterComClass(BulletClassId, CreateReturner);
	CoordStruct const from{1300, 1400, 0};
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_Bullet_Type(&shell, &ini);
	};
	read(Library::Id::Delta3);
	Check("return, delta3: none", !Library::Delta4::Return_Weapon(&shot, from) && returned.Moves == 0);
	read(Library::Id::Delta4);
	Check("return, delta4: sent", Library::Delta4::Return_Weapon(&shot, from));
	Check("return: the weapon's projectile at the firer", returned.Type == &back && returned.Target == &firer
		&& returned.Owner == &firer && returned.Health == 30 && returned.Speed == 50 && returned.WeaponType == &weapon);
	Check("return: from the detonation straight back at its Speed", returned.Moves == 1 && returned.From.X == 1300
		&& returned.From.Y == 1400 && returned.Heading.X == -30.0 && returned.Heading.Y == -40.0
		&& returned.Heading.Z == 0.0);
	firer.IsAlive = false;
	Check("return: a dead firer, none", !Library::Delta4::Return_Weapon(&shot, from) && returned.Moves == 1);
	firer.IsAlive = true;
	shot.Owner = nullptr;
	Check("return: no firer, none", !Library::Delta4::Return_Weapon(&shot, from) && returned.Moves == 1);
	Platform_ClearComClasses();
	Library::Clear();
	nextReturner = nullptr;
}

} // namespace

int main()
{
	static World world;
	Test_CreateBullet();
	Test_DataSet();
	Test_MoveTo();
	Test_ReturnWeapon();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
