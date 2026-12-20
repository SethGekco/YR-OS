// Library Delta 3 (Phobos 0.3), batch d-5a: [Projectile] Gravity= (by
// itself and through WeaponTypeClass::GetSpeed), Shrapnel.AffectsGround=
// and Shrapnel.AffectsBuildings= (Shrapnel_Held), and 0.3's interception
// keys in Delta 2's interception: the weapon slot, the houses (a dead
// firer's projectile by the firer's house), the ranks' ranges, AA=/AG=,
// a busy interceptor, Strength= against Armor=, the override weapon,
// keeping intact and deletion. Delta 2 keeps 0.2's ways. The hooks
// (BulletClass::Update, ::Detonate, ::Shrapnel, the arcs) are checked by
// the code review. Trajectory=Straight and Bombard by their launch and
// steps (BulletClass::MoveTo and ::Update by the code review); from Delta 4
// a Trajectory= switching gamemd's Arcing=, ROT=, Vertical= and Inviso=
// off. Expected values by hand.
#include "w10a_world.h"
#include "fakes.h"

#include "bullettype/bullettypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/debuglog.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

using namespace W10a;

namespace {

void Series(Library::Id id)
{
	Library::Clear();
	Library::Select(id);
}

void TestGravity()
{
	BulletTypeClass & heavy = *new BulletTypeClass("D3PHEAVY"); // kept
	BulletTypeClass & plain = *new BulletTypeClass("D3PPLAIN"); // kept
	CCINIClass ini;
	ini.WriteString("D3PHEAVY", "Gravity", "12.5");
	Series(Library::Id::Delta3);
	Library::Read_Bullet_Type(&heavy, &ini);
	Library::Read_Bullet_Type(&plain, &ini);
	using Library::Delta3::Bullet_Gravity;
	CheckIs("delta3: Gravity=", Bullet_Gravity(&heavy, 6.0) == 12.5, true);
	CheckIs("delta3: none given, the stock", Bullet_Gravity(&plain, 6.0) == 6.0, true);
	CheckIs("delta3: no type, the stock", Bullet_Gravity(nullptr, 3.0) == 3.0, true);
	WeaponTypeClass & lob = *new WeaponTypeClass("D3PLOB"); // kept
	lob.Projectile = &heavy;
	int const speed = lob.GetSpeed(10 * 256);
	WeaponTypeClass & throwStock = *new WeaponTypeClass("D3PLOB2"); // kept
	throwStock.Projectile = &plain;
	int const stock = throwStock.GetSpeed(10 * 256);
	Check("delta3: a heavier projectile is thrown faster", speed > stock);
	Series(Library::Id::Delta2);
	CheckIs("delta2: the stock", Bullet_Gravity(&heavy, 6.0) == 6.0, true);
	CheckIs("delta2: GetSpeed as gamemd's", lob.GetSpeed(10 * 256), stock);
}

void TestShrapnel(World & world)
{
	world.Reset();
	BulletTypeClass & frag = *new BulletTypeClass("D3PFRAG"); // kept
	BulletTypeClass & dull = *new BulletTypeClass("D3PDULL"); // kept
	CCINIClass ini;
	ini.WriteString("D3PFRAG", "Shrapnel.AffectsGround", "yes");
	ini.WriteString("D3PFRAG", "Shrapnel.AffectsBuildings", "yes");
	Series(Library::Id::Delta3);
	Library::Read_Bullet_Type(&frag, &ini);
	Library::Read_Bullet_Type(&dull, &ini);
	TypedFakeBullet bullet;
	bullet.Type = &frag;
	bullet.Location = CoordStruct{10 * 256 + 128, 10 * 256 + 128, 0};
	CellClass * const cell = bullet.GetCell();
	cell->FirstObject = nullptr;
	using Library::Delta3::Shrapnel_Held;
	Check("delta3: AffectsGround, over an empty cell", !Shrapnel_Held(&bullet));
	BuildingTypeClass & hutType = *new BuildingTypeClass("D3PHUT"); // kept
	FakeBuilding hut;
	hut.Type = &hutType;
	cell->FirstObject = &hut;
	Check("delta3: AffectsBuildings, over a building", !Shrapnel_Held(&bullet));
	FakeUnit tank;
	cell->FirstObject = &tank;
	Check("delta3: over a unit, as ever", !Shrapnel_Held(&bullet));
	bullet.Type = &dull;
	Check("delta3: none given, a unit", !Shrapnel_Held(&bullet));
	cell->FirstObject = &hut;
	Check("delta3: none given, not over a building", Shrapnel_Held(&bullet));
	cell->FirstObject = nullptr;
	Check("delta3: none given, not over the ground", Shrapnel_Held(&bullet));
	bullet.Type = &frag;
	Series(Library::Id::Delta2);
	Check("delta2: not over the ground", Shrapnel_Held(&bullet));
	cell->FirstObject = &hut;
	Check("delta2: not over a building", Shrapnel_Held(&bullet));
	cell->FirstObject = nullptr;
	bullet.Type = nullptr;
}

void TestInterception(World & world)
{
	world.Reset();
	int const level = Unsorted::LevelHeight;
	Unsorted::LevelHeight = 104;
	HouseTypeClass & country = *new HouseTypeClass; // kept
	auto ours = std::make_unique<HouseClass>();
	ours->Type = &country;
	ours->ArrayIndex = 0;
	auto theirs = std::make_unique<HouseClass>();
	theirs->Type = &country;
	theirs->ArrayIndex = 1;
	UnitTypeClass & guardType = *new UnitTypeClass("D3PGUARD"); // kept
	UnitTypeClass & tank = *new UnitTypeClass("D3PTANK");        // kept
	WarheadTypeClass & flakHead = *new WarheadTypeClass("D3PFLAKWH"); // kept
	flakHead.Verses[3] = 0.5;
	flakHead.Verses[4] = 0.0;
	BulletTypeClass & flakShot = *new BulletTypeClass("D3PFLAKP"); // kept
	flakShot.AA = true;
	flakShot.AG = false;
	WeaponTypeClass & gun = *new WeaponTypeClass("D3PGUN");   // kept
	WeaponTypeClass & flak = *new WeaponTypeClass("D3PFLAK"); // kept
	gun.Range = 6 * 256;
	flak.Range = 6 * 256;
	flak.Warhead = &flakHead;
	flak.Projectile = &flakShot;
	guardType.Weapon[0].WeaponType = &gun;
	guardType.Weapon[1].WeaponType = &flak;
	WarheadTypeClass & dud = *new WarheadTypeClass("D3PDUD"); // kept
	WeaponTypeClass & fizzle = *new WeaponTypeClass("D3PFIZZLE"); // kept
	fizzle.Damage = 5;
	fizzle.Warhead = &dud;
	BulletTypeClass & glider = *new BulletTypeClass("D3PGLIDER"); // kept
	fizzle.Projectile = &glider;
	fizzle.Speed = 7;
	BulletTypeClass & shell = *new BulletTypeClass("D3PSHELL");   // kept
	BulletTypeClass & armored = *new BulletTypeClass("D3PARMOR"); // kept
	BulletTypeClass & tough = *new BulletTypeClass("D3PTOUGH");   // kept
	armored.Strength = 100;
	armored.Armor = 3;
	tough.Armor = 4;
	CCINIClass ini;
	ini.WriteString("D3PGUARD", "Interceptor", "yes");
	ini.WriteString("D3PGUARD", "Interceptor.Weapon", "1");
	ini.WriteString("D3PGUARD", "Interceptor.GuardRange", "8");
	ini.WriteString("D3PGUARD", "Interceptor.EliteGuardRange", "3");
	ini.WriteString("D3PGUARD", "Interceptor.MinimumGuardRange", "1");
	ini.WriteString("D3PGUARD", "Interceptor.CanTargetHouses", "enemies");
	ini.WriteString("D3PSHELL", "Interceptable", "yes");
	ini.WriteString("D3PSHELL", "Interceptable.WeaponOverride", "D3PFIZZLE");
	ini.WriteString("D3PARMOR", "Interceptable", "yes");
	ini.WriteString("D3PARMOR", "Armor", "light");
	ini.WriteString("D3PARMOR", "Interceptable.DeleteOnIntercept", "yes");
	ini.WriteString("D3PTOUGH", "Interceptable", "yes");
	ini.WriteString("D3PTOUGH", "Armor", "medium");

	FakeUnit guard;
	guard.Type = &guardType;
	guard.Owner = ours.get();
	guard.IsAlive = true;
	guard.IsOnMap = true;
	guard.InLimbo = false;
	// On the test map's diagonal from cell 6,6 (k cells: k x 362 leptons).
	guard.Location = CoordStruct{6 * 256, 6 * 256, 0};
	FakeUnit enemy;
	enemy.Type = &tank;
	enemy.Owner = theirs.get();
	FakeUnit friendly;
	friendly.Type = &tank;
	friendly.Owner = ours.get();
	auto bullet = [&](BulletTypeClass & type, TechnoClass * owner, int k, int z) {
		auto * const made = new TypedFakeBullet;
		made->Type = &type;
		made->Owner = owner;
		made->IsAlive = true;
		made->InLimbo = false;
		made->IsOnMap = true;
		made->Location = CoordStruct{6 * 256 + k * 256, 6 * 256 + k * 256, z};
		made->Height = z; // the fakes' GetHeight
		return made;
	};
	Series(Library::Id::Delta3);
	for (BulletTypeClass * type : {&shell, &armored, &tough, &flakShot, &glider}) {
		Library::Read_Bullet_Type(type, &ini);
	}
	Library::Read_Techno_Type(&guardType, &ini);
	using namespace Library::Delta2;

	// Height: the AA-only flak takes one in the air, not one on the ground.
	TypedFakeBullet * const low = bullet(shell, &enemy, 2, 0);
	Check("delta3: AA only, not a projectile on the ground", Intercept_Target(&guard) == nullptr);
	TypedFakeBullet * const high = bullet(shell, &enemy, 3, 600);
	Check("delta3: AA, one in the air", Intercept_Target(&guard) == high);
	// LIBRARY Delta5 (Phobos 0.4.0.2): AG= not asked; the nearer one on
	// the ground is taken.
	auto readAll = [&](Library::Id id) {
		Series(id);
		for (BulletTypeClass * type : {&shell, &armored, &tough, &flakShot, &glider}) {
			Library::Read_Bullet_Type(type, &ini);
		}
		Library::Read_Techno_Type(&guardType, &ini);
	};
	readAll(Library::Id::Delta5);
	Check("delta5: AA only, the one on the ground too", Intercept_Target(&guard) == low);
	readAll(Library::Id::Delta4);
	Check("delta4: AA only, still the one in the air", Intercept_Target(&guard) == high);
	readAll(Library::Id::Delta3);
	// Houses: a friendly one whose firer died, by the firer's house.
	TypedFakeBullet * const orphan = bullet(shell, &friendly, 2, 600);
	Library::Delta3::Firer_Gone(orphan);
	orphan->Owner = nullptr;
	Check("delta3: a dead friend's projectile passed over", Intercept_Target(&guard) == high);
	// A busy interceptor does not scan.
	guard.Target = &enemy;
	Check("delta3: busy, none", Intercept_Target(&guard) == nullptr);
	guard.Target = nullptr;
	// Ranks: the elite's own range (3 cells, 768) leaves the one at 1,240 out.
	guard.Veterancy = VeterancyStruct(2.0f);
	Check("delta3: elite range", Intercept_Target(&guard) == nullptr);
	guard.Veterancy = VeterancyStruct(0.0f);

	// The override weapon (the projectile's): warhead and damage.
	TypedFakeBullet shot;
	shot.Type = &flakShot;
	shot.WH = &flakHead;
	shot.Health = 60;
	high->WH = &flakHead;
	high->Health = 40;
	Interceptor_Hit(&guard, high, &shot);
	Check("delta3: hit, goes off", Intercepted(high) && Intercept_Fate(high) == Fate_Detonates);
	Check("delta3: the projectile's override", high->WH == &dud && high->Health == 5 && high->Type == &shell);

	// Strength against armor: 60 x 50% = 30 a hit from 100; deleted at last.
	TypedFakeBullet * const plated = bullet(armored, &enemy, 3, 600);
	for (int hit = 1; hit <= 3; ++hit) {
		Interceptor_Hit(&guard, plated, &shot);
		Check("delta3: armored, holds", !Intercepted(plated));
	}
	Interceptor_Hit(&guard, plated, &shot);
	Check("delta3: armored, down on the fourth", Intercepted(plated) && Intercept_Fate(plated) == Fate_Deleted);
	// A warhead that does nothing to the armor: not tried.
	TypedFakeBullet * const hard = bullet(tough, &enemy, 3, 600);
	high->IsAlive = false;
	plated->IsAlive = false;
	Check("delta3: a warhead with 0% passes it over", Intercept_Target(&guard) == nullptr);

	// The interceptor's own: kept intact, the cumulative override with the
	// type replaced; not aimed at again.
	CCINIClass more;
	more.WriteString("D3PGUARD", "Interceptor.KeepIntact", "yes");
	more.WriteString("D3PGUARD", "Interceptor.WeaponOverride", "D3PFIZZLE");
	more.WriteString("D3PGUARD", "Interceptor.WeaponReplaceProjectile", "yes");
	more.WriteString("D3PGUARD", "Interceptor.WeaponCumulativeDamage", "yes");
	Library::Read_Techno_Type(&guardType, &more);
	TypedFakeBullet * const kept = bullet(shell, &enemy, 3, 600);
	kept->Health = 40;
	kept->Speed = 50;
	Check("delta3: aimed at", Intercept_Target(&guard) == kept);
	Interceptor_Hit(&guard, kept, &shot);
	Check("delta3: kept intact, flies on", Intercepted(kept) && Intercept_Fate(kept) == Fate_Flies);
	Check("delta3: cumulative, replaced", kept->Health == 45 && kept->WH == &dud && kept->Type == &glider
		&& kept->Speed == 7);
	kept->Type = &shell;
	Check("delta3: not aimed at again", Intercept_Target(&guard) == nullptr);

	// Delta 2: 0.2's ways (the primary, no height or armor).
	Series(Library::Id::Delta2);
	Library::Read_Techno_Type(&guardType, &ini);
	Library::Read_Bullet_Type(&shell, &ini);
	TypedFakeBullet * const ground = bullet(shell, &enemy, 2, 0);
	kept->IsAlive = false;
	orphan->IsAlive = false;
	low->IsAlive = false;
	Check("delta2: a projectile on the ground", Intercept_Target(&guard) == ground);
	Interceptor_Hit(&guard, ground, nullptr);
	Check("delta2: always goes off", Intercepted(ground) && Intercept_Fate(ground) == Fate_Detonates && ground->Type == &shell);
	for (TypedFakeBullet * each : {low, high, orphan, plated, hard, kept, ground}) {
		delete each;
	}
	Unsorted::LevelHeight = level;
	Library::Clear();
}

void TestTrajectories(World & world)
{
	world.Reset();
	BulletTypeClass & bolt = *new BulletTypeClass("D3PBOLT");  // kept
	BulletTypeClass & lob = *new BulletTypeClass("D3PBOMB");   // kept
	BulletTypeClass & homer = *new BulletTypeClass("D3PHOMER"); // kept
	homer.ROT = 10;
	CCINIClass ini;
	ini.WriteString("D3PBOLT", "Trajectory", "Straight");
	ini.WriteString("D3PBOMB", "Trajectory", "Bombard");
	ini.WriteString("D3PBOMB", "Trajectory.Bombard.Height", "300");
	ini.WriteString("D3PBOMB", "Gravity", "50");
	ini.WriteString("D3PHOMER", "Trajectory", "Straight");
	Series(Library::Id::Delta3);
	for (BulletTypeClass * type : {&bolt, &lob, &homer}) {
		Library::Read_Bullet_Type(type, &ini);
	}
	CoordStruct const start{10 * 256 + 128, 10 * 256 + 128, 0};
	CoordStruct const goal{12 * 256 + 128, 10 * 256 + 128, 0};
	auto launch = [&](BulletTypeClass & type) {
		auto * const made = new TypedFakeBullet;
		made->Type = &type;
		made->Location = start;
		made->TargetCoords = goal;
		return made;
	};
	using namespace Library::Delta3;
	// Straight at 100 a frame over 512 leptons: there on the sixth.
	TypedFakeBullet * const straight = launch(bolt);
	Check("delta3: Straight launched", Trajectory_Launch(straight));
	Check("delta3: aimed at the goal at its speed", straight->Velocity.X == 100.0 && straight->Velocity.Y == 0.0
		&& straight->Velocity.Z == 0.0 && straight->Speed == 100);
	CoordStruct at{};
	bool explode = false;
	int frames = 0;
	while (!explode && frames < 20) {
		Check("delta3: Straight steps", Trajectory_Step(straight, &at, &explode));
		++frames;
	}
	CheckIs("delta3: Straight, frames", frames, 6);
	Check("delta3: Straight, at the goal", at.X == goal.X && at.Y == goal.Y && at.Z == goal.Z);
	// Bombard: to 300 over the goal (593 leptons: the sixth frame), then
	// falling 50, 100, 150 to the ground.
	TypedFakeBullet * const bomb = launch(lob);
	Check("delta3: Bombard launched", Trajectory_Launch(bomb) && bomb->Velocity.Z > 0.0);
	explode = false;
	frames = 0;
	int top = 0;
	while (!explode && frames < 30) {
		Trajectory_Step(bomb, &at, &explode);
		++frames;
		if (frames == 6) {
			top = at.Z;
		}
	}
	CheckIs("delta3: Bombard, the point's height", top, 300);
	CheckIs("delta3: Bombard, frames", frames, 9);
	Check("delta3: Bombard, down on the goal", at.X == goal.X && at.Y == goal.Y && at.Z == 0 && bomb->Velocity.Z == -150.0);
	// Not for a homing type; a forgotten one is gamemd's again.
	TypedFakeBullet * const homing = launch(homer);
	Check("delta3: not with ROT", !Trajectory_Launch(homing) && !Trajectory_Step(homing, &at, &explode));
	Forget_Flight(straight);
	Check("delta3: forgotten", !Trajectory_Step(straight, &at, &explode));
	Series(Library::Id::Delta2);
	TypedFakeBullet * const old = launch(bolt);
	Check("delta2: no trajectory", !Trajectory_Launch(old) && !Trajectory_Step(old, &at, &explode));
	for (TypedFakeBullet * each : {straight, bomb, homing, old}) {
		delete each;
	}
	Library::Clear();
}

// Delta 4 (Phobos 0.4): Trajectory.Straight.DetonationDistance=,
// .TargetSnapDistance=, .PassThrough= (Delta 3 reads none of them).
struct Mark : FakeUnit
{
	CoordStruct * GetCoords(CoordStruct * result) const override
	{
		*result = Location;
		return result;
	}
};

void TestStraight4(World & world)
{
	world.Reset();
	BulletTypeClass & near = *new BulletTypeClass("D4PNEAR");   // kept
	BulletTypeClass & snap = *new BulletTypeClass("D4PSNAP");   // kept
	BulletTypeClass & on = *new BulletTypeClass("D4PON");       // kept
	BulletTypeClass & through = *new BulletTypeClass("D4PTHRU"); // kept
	BulletTypeClass & plain = *new BulletTypeClass("D4PPLAIN"); // kept
	CCINIClass ini;
	for (char const * id : {"D4PNEAR", "D4PSNAP", "D4PON", "D4PTHRU", "D4PPLAIN"}) {
		ini.WriteString(id, "Trajectory", "Straight");
	}
	ini.WriteString("D4PNEAR", "Trajectory.Straight.DetonationDistance", "1.5");
	ini.WriteString("D4PSNAP", "Trajectory.Straight.DetonationDistance", "1.5");
	ini.WriteString("D4PSNAP", "Trajectory.Straight.TargetSnapDistance", "1.5");
	ini.WriteString("D4PON", "Trajectory.Straight.DetonationDistance", "0");
	ini.WriteString("D4PTHRU", "Trajectory.Straight.DetonationDistance", "3");
	ini.WriteString("D4PTHRU", "Trajectory.Straight.PassThrough", "yes");
	ini.WriteString("D4PTHRU", "Trajectory.Straight.ApplyRangeModifiers", "yes");
	auto read = [&](Library::Id id) {
		Series(id);
		for (BulletTypeClass * type : {&near, &snap, &on, &through, &plain}) {
			Library::Read_Bullet_Type(type, &ini);
		}
	};
	CoordStruct const start{10 * 256 + 128, 10 * 256 + 128, 0};
	CoordStruct const goal{12 * 256 + 128, 10 * 256 + 128, 0};
	std::vector<TypedFakeBullet *> made;
	auto launch = [&](BulletTypeClass & type, CoordStruct from) {
		auto * const bullet = new TypedFakeBullet;
		bullet->Type = &type;
		bullet->Location = from;
		bullet->TargetCoords = goal;
		made.push_back(bullet);
		return bullet;
	};
	CoordStruct at{};
	bool explode = false;
	auto fly = [&](TypedFakeBullet * bullet, int most) {
		explode = false;
		int frames = 0;
		while (!explode && frames < most) {
			Library::Delta3::Trajectory_Step(bullet, &at, &explode);
			++frames;
		}
		return frames;
	};
	using namespace Library::Delta3;

	// Delta 3 reads none of the keys: on the goal on the sixth frame.
	read(Library::Id::Delta3);
	TypedFakeBullet * bullet = launch(near, start);
	Trajectory_Launch(bullet);
	CheckIs("delta3, DetonationDistance=1.5 not read: frames", fly(bullet, 20), 6);
	Check("delta3: at the goal", explode && at.X == goal.X);

	read(Library::Id::Delta4);
	// The defaults (0.4 and 0.5 cells): 512, 412, 312, 212, 112, then 12
	// leptons off, put on the goal.
	bullet = launch(plain, start);
	Trajectory_Launch(bullet);
	CheckIs("delta4 defaults: frames", fly(bullet, 20), 6);
	Check("delta4 defaults: snapped on the goal", explode && at.X == goal.X && at.Y == goal.Y);
	// 1.5 cells (384 leptons): off at 312 before the third move, not
	// snapped (0.5 cells).
	bullet = launch(near, start);
	Trajectory_Launch(bullet);
	CheckIs("delta4 DetonationDistance=1.5: frames", fly(bullet, 20), 3);
	Check("delta4 DetonationDistance=1.5: where it is", explode && at.X == start.X + 200 && at.Y == start.Y);
	// Snap 1.5 cells: put on the target, which stands 100 off the goal.
	Mark target;
	target.Location = CoordStruct{goal.X, goal.Y + 100, 0};
	bullet = launch(snap, start);
	bullet->Target = &target;
	Trajectory_Launch(bullet);
	CheckIs("delta4 TargetSnapDistance=1.5: frames", fly(bullet, 20), 3);
	Check("delta4 TargetSnapDistance=1.5: on the target's place", explode && at.X == goal.X && at.Y == goal.Y + 100);
	bullet->Target = nullptr;
	// 0: it flies over the goal.
	bullet = launch(on, start);
	Trajectory_Launch(bullet);
	CheckIs("delta4 DetonationDistance=0: still flying", fly(bullet, 10), 10);
	Check("delta4 DetonationDistance=0: past the goal", !explode && at.X == start.X + 1000);
	// Pass-through from 100 up, its firer and the goal on the ground: level,
	// past the goal, off once 768 leptons from the launch (the ninth step).
	Mark firer;
	firer.Location = start;
	CoordStruct const raised{start.X, start.Y, 100};
	bullet = launch(through, raised);
	bullet->Owner = &firer;
	Trajectory_Launch(bullet);
	Check("delta4 PassThrough: level", bullet->Velocity.X == 100.0 && bullet->Velocity.Z == 0.0);
	CheckIs("delta4 PassThrough: frames", fly(bullet, 20), 9);
	Check("delta4 PassThrough: 800 on, at its height", explode && at.X == start.X + 800 && at.Z == 100);
	bullet->Owner = nullptr;
	bullet = launch(plain, raised);
	Trajectory_Launch(bullet);
	Check("delta4 without PassThrough: down at the goal", bullet->Velocity.Z < 0.0);

	for (TypedFakeBullet * each : made) {
		Forget_Flight(each);
		delete each;
	}
	Library::Clear();
}

// The target's centre (slot 22) where it differs from its place (a
// bridge head cell's is raised): 50 up.
struct Raised : Mark
{
	CoordStruct * GetCenterCoords(CoordStruct * result) const override
	{
		*result = CoordStruct{Location.X, Location.Y, Location.Z + 50};
		return result;
	}
};

std::vector<std::string> logged;

void Keep_Log(char const * text)
{
	logged.push_back(text);
}

// Delta 4 (the 0.4 page): a Trajectory= switches the type's Arcing=, ROT=,
// Vertical= and Inviso= off with a warning in the log; Delta 3 leaves them
// to gamemd. A later read without the Trajectory= gives them back. The
// detonation and snap distances are measured to the target's centre.
void TestSwitchedOff(World & world)
{
	world.Reset();
	BulletTypeClass & mix = *new BulletTypeClass("D4PMIX");   // kept
	BulletTypeClass & snap = *new BulletTypeClass("D4PSNAP2"); // kept
	// gamemd's own read gave these.
	auto stock = [&] {
		mix.ROT = 30;
		mix.Arcing = true;
		mix.Vertical = true;
		mix.Inviso = true;
	};
	stock();
	CCINIClass ini;
	ini.WriteString("D4PMIX", "Trajectory", "Straight");
	ini.WriteString("D4PSNAP2", "Trajectory", "Straight");
	ini.WriteString("D4PSNAP2", "Trajectory.Straight.DetonationDistance", "1.5");
	ini.WriteString("D4PSNAP2", "Trajectory.Straight.TargetSnapDistance", "1.5");
	CoordStruct const start{10 * 256 + 128, 10 * 256 + 128, 0};
	CoordStruct const goal{12 * 256 + 128, 10 * 256 + 128, 0};
	std::vector<TypedFakeBullet *> made;
	auto launch = [&](BulletTypeClass & type) {
		auto * const bullet = new TypedFakeBullet;
		bullet->Type = &type;
		bullet->Location = start;
		bullet->TargetCoords = goal;
		made.push_back(bullet);
		return bullet;
	};
	auto stocked = [&] { return mix.ROT == 30 && mix.Arcing && mix.Vertical && mix.Inviso; };
	auto off = [&] { return mix.ROT == 0 && !mix.Arcing && !mix.Vertical && !mix.Inviso; };
	using namespace Library::Delta3;
	auto * const sink = Debug::LogSink;
	Debug::LogSink = Keep_Log;

	Series(Library::Id::Delta3);
	logged.clear();
	Library::Read_Bullet_Type(&mix, &ini);
	Check("delta3 Trajectory= with ROT=: gamemd's keys kept", stocked() && logged.empty());
	Check("delta3 Trajectory= with ROT=: gamemd's flight", !Trajectory_Launch(launch(mix)));

	Series(Library::Id::Delta4);
	logged.clear();
	Library::Read_Bullet_Type(&mix, &ini);
	Check("delta4 Trajectory=: Arcing, ROT, Vertical, Inviso off", off());
	Check("delta4 Trajectory=: the warning names the type",
		logged.size() == 1 && logged[0].find("[D4PMIX]") == 0 && logged[0].find("disabled") != std::string::npos);
	TypedFakeBullet * bullet = launch(mix);
	Check("delta4 Trajectory= with ROT=: the trajectory's flight", Trajectory_Launch(bullet)
		&& bullet->Velocity.X == 100.0 && bullet->Velocity.Y == 0.0 && bullet->Velocity.Z == 0.0);
	// A map's read gives ROT= anew, without the library's keys: off again.
	CCINIClass map;
	map.WriteString("D4PMIX", "ROT", "40");
	mix.ROT = 40;
	logged.clear();
	Library::Read_Bullet_Type(&mix, &map);
	Check("delta4 a later ROT=: off again", off() && logged.size() == 1);
	// A read that drops the Trajectory=: gamemd's keys back, the later ROT.
	CCINIClass none;
	none.WriteString("D4PMIX", "Trajectory", "none");
	Library::Read_Bullet_Type(&mix, &none);
	Check("delta4 Trajectory= dropped: the keys back", mix.ROT == 40 && mix.Arcing && mix.Vertical && mix.Inviso);
	stock();

	// Snap and detonation by the target's centre, 50 above its place:
	// 1.5 cells off before the third move (331 leptons, 3D), put on it.
	Library::Read_Bullet_Type(&snap, &ini);
	Raised target;
	target.Location = CoordStruct{goal.X, goal.Y + 100, 0};
	bullet = launch(snap);
	bullet->Target = &target;
	Trajectory_Launch(bullet);
	CoordStruct at{};
	bool explode = false;
	int frames = 0;
	while (!explode && frames < 20) {
		Trajectory_Step(bullet, &at, &explode);
		++frames;
	}
	CheckIs("delta4 snap to the centre: frames", frames, 3);
	Check("delta4 snap to the centre: on it", explode && at.X == goal.X && at.Y == goal.Y + 100 && at.Z == 50);
	bullet->Target = nullptr;

	Debug::LogSink = sink;
	for (TypedFakeBullet * each : made) {
		Forget_Flight(each);
		delete each;
	}
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestGravity();
	TestShrapnel(world);
	TestInterception(world);
	TestTrajectories(world);
	TestStraight4(world);
	TestSwitchedOff(world);
	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
