// VERIFIES 0x4E1100
// VERIFIES 0x4E11F0
// VERIFIES 0x466380
// VERIFIES 0x466560
// VERIFIES 0x46B5C0
// VERIFIES 0x46AE70
// VERIFIES 0x46B990
// VERIFIES 0x46B9A0
// VERIFIES 0x468BB0
// VERIFIES 0x468D80
// The projectile's life (wave 14a, vehicle range): the flight data
// (BulletData() and Approach (?)), the constructor, both destructors, the
// loading part (Load), the reference count through the second interface
// (AddRef / Release), ShouldExplode (?) and Explode, on the wave 10a world.
//
// Expected values by hand from the disassembly. Explode's detonations are
// told apart by their cells: the explosion's weapon radiates (RadLevel 9)
// and every cell has a radiation site already, so each detonation adds to
// the site of its cell through RadSiteClass::Add (0x65B530, converted in
// wave 14b): with RadDurationMultiple 1 the level left is the level, so a
// site's RadLevel is 9 for each detonation on its cell; the warhead is a BombDisarm one at a target with
// no bomb (no other effect) and the bullet does no damage (no explosion).
#include "w12n_common.h"

#include "bomb/bombclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "lighting/lightsourceclass.h"
#include "locomotion/locomotionclass.h"
#include "object/pointerexpirednotification.h"
#include "platform/com.h"
#include "radsite/radsiteclass.h"
#include "runtime/pending.h"
#include "trigger/triggerimage.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdint>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

// The types never go (they do not leave the announcement lists).
BulletTypeClass * shell = nullptr;
WarheadTypeClass * disarm = nullptr;
WarheadTypeClass * radiant = nullptr;
WeaponTypeClass * rays = nullptr;
WeaponTypeClass * burst = nullptr;
BulletTypeClass * burstShell = nullptr;

// One radiation site per cell of the world (never deleted), and the cells
// whose sites were added to (in cell order, each as often as it was).
RadSiteClass * sites = nullptr;
std::vector<CellStruct> blasts;

// A site with nothing on it yet: a duration of 1 so that Add's level left
// (RadLevel * RadTimeLeft / RadDuration) is 0.
void Empty(RadSiteClass & site)
{
	site.RadLevel = 0;
	site.RadDuration = 1;
	site.RadTimeLeft = 0;
}

// Reads the detonations off the sites (9 on a site for each) into blasts
// and empties the sites again.
void Collect()
{
	for (int y = 1; y < World::Side - 1; ++y) {
		for (int x = 1; x < World::Side - 1; ++x) {
			RadSiteClass & site = sites[y * World::Side + x];
			Check("radiation: the weapon's level", site.RadLevel % 9 == 0);
			for (int i = 0; i < site.RadLevel / 9; ++i) {
				blasts.push_back(CellStruct{static_cast<short>(x), static_cast<short>(y)});
			}
			Empty(site);
		}
	}
}

bool InList(DynamicVectorClass<AbstractClass *> const & list, AbstractClass const * object)
{
	for (int i = 0; i < list.Count; ++i) {
		if (list.Items[i] == object) {
			return true;
		}
	}
	return false;
}

bool InBullets(BulletClass const * bullet)
{
	for (int i = 0; i < BulletClass::Array.Count; ++i) {
		if (BulletClass::Array.Items[i] == bullet) {
			return true;
		}
	}
	return false;
}

bool SameCoord(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

bool OnlyBlast(int x, int y)
{
	Collect();
	return blasts.size() == 1 && blasts[0].X == x && blasts[0].Y == y;
}

void TestData()
{
	Unsorted::CurrentFrame = 140;
	BulletData data;
	Check("data: both timers stamped now, nothing on them", data.UnknownTimer.StartTime == 140
		&& data.UnknownTimer.TimeLeft == 0 && data.ArmTimer.StartTime == 140 && data.ArmTimer.TimeLeft == 0);
	Check("data: nowhere, no distance", SameCoord(data.Location, CoordStruct{0, 0, 0}) && data.Distance == 0);

	data.Location = CoordStruct{1000, 1000, 0};
	data.ArmTimer.Start(5);
	data.Distance = 77;
	CheckIs("approach: not armed, 0", data.Approach(CoordStruct{1000, 1000, 0}), 0);
	CheckIs("approach: not armed, the distance kept", data.Distance, 77);
	Unsorted::CurrentFrame = 145;
	// 60 away: half 30, arrived.
	CheckIs("approach: within 64, arrived", data.Approach(CoordStruct{1060, 1000, 0}), 1);
	CheckIs("approach: arrived, the distance kept", data.Distance, 77);
	// 65 away: half 32 (toward zero), not arrived; nearer than 77.
	CheckIs("approach: half of 65 is 32, nearer", data.Approach(CoordStruct{1065, 1000, 0}), 0);
	CheckIs("approach: the nearer distance noted", data.Distance, 32);
	// 200 away (120, 160): half 100, farther than 32 and below 256: passed.
	CheckIs("approach: farther again, passed", data.Approach(CoordStruct{1120, 1160, 0}), 2);
	CheckIs("approach: passed, the distance kept", data.Distance, 32);
	// 1000 away (600, 0, 800): half 500, not below 256.
	CheckIs("approach: far off, going on", data.Approach(CoordStruct{1600, 1000, 800}), 0);
	CheckIs("approach: far off, the distance noted", data.Distance, 500);
	CheckIs("approach: then nearer", data.Approach(CoordStruct{1120, 1160, 0}), 0);
	CheckIs("approach: the nearer distance", data.Distance, 100);
}

void TestLifetime()
{
	Unsorted::CurrentFrame = 150;
	int const count = BulletClass::Array.Count;
	int const animListeners = PointerExpiredNotification::NotifyInvalidAnim.Array.Count;
	{
		TypedFakeBullet first;
		TypedFakeBullet second;
		Check("new: no type, firer, target, warhead, weapon or follow-up", first.Type == nullptr
			&& first.Owner == nullptr && first.Target == nullptr && first.WH == nullptr && first.WeaponType == nullptr
			&& first.NextAnim == nullptr && !first.SpawnNextAnim);
		Check("new: color -1, last cell (-1, -1), speed and frame 0", first.InheritedColor == -1
			&& first.LastMapCoords.X == -1 && first.LastMapCoords.Y == -1 && first.Speed == 0 && first.AnimFrame == 0
			&& first.AnimRateCounter == 0 && first.CourseLockCounter == 0);
		Check("new: the two flags set, Bright and unknown_B4 clear", first.unknown_104 && first.CourseLock
			&& !first.Bright && !first.unknown_B4 && first.unknown_100 == 0 && first.unknown_118 == 0
			&& first.unknown_120 == 0.0);
		Check("new: the flight data stamped now", first.Data.UnknownTimer.StartTime == 150
			&& first.Data.ArmTimer.StartTime == 150 && first.Data.ArmTimer.TimeLeft == 0 && first.Data.Distance == 0);
		Check("new: both coordinates zero", SameCoord(first.SourceCoords, CoordStruct{0, 0, 0})
			&& SameCoord(first.TargetCoords, CoordStruct{0, 0, 0}));
		CheckIs("new: the next unique id", second.UniqueID, first.UniqueID + 1);
		Check("new: both in Array, in order", BulletClass::Array.Count == count + 2
			&& BulletClass::Array.Items[count] == &first && BulletClass::Array.Items[count + 1] == &second);
		// A bullet with a follow-up animation listens for animations; the
		// destructor takes it off.
		first.SpawnNextAnim = true;
		PointerExpiredNotification::NotifyInvalidAnim.Array.AddItem(&first);
		// One that is not waiting is not looked for.
		PointerExpiredNotification::NotifyInvalidAnim.Array.AddItem(&second);
	}
	Check("gone: out of Array", BulletClass::Array.Count == count);
	CheckIs("gone: only the waiting one off the animation listeners",
		PointerExpiredNotification::NotifyInvalidAnim.Array.Count, animListeners + 1);
	PointerExpiredNotification::NotifyInvalidAnim.Array.Count = animListeners;

	// The deleting destructor through Release, the counts through the
	// second interface's entries.
	TypedFakeBullet * const bullet = new TypedFakeBullet;
	std::uintptr_t const address = reinterpret_cast<std::uintptr_t>(bullet);
	int const objects = LocomotionClass::LocomotorCount;
	CheckIs("addref: 1", static_cast<long long>(bullet->AddRef()), 1);
	CheckIs("addref: 2", static_cast<long long>(bullet->AddRef()), 2);
	CheckIs("addref: the object count twice up", LocomotionClass::LocomotorCount, objects + 2);
	CheckIs("release: 1", static_cast<long long>(bullet->Release()), 1);
	Check("release: still there", InBullets(bullet));
	CheckIs("release: 0", static_cast<long long>(bullet->Release()), 0);
	CheckIs("release: the object count back", LocomotionClass::LocomotorCount, objects);
	bool found = false;
	for (int i = 0; i < BulletClass::Array.Count; ++i) {
		found = found || reinterpret_cast<std::uintptr_t>(BulletClass::Array.Items[i]) == address;
	}
	Check("release: deleted at 0, out of Array", !found);
}

void TestLoad()
{
	using TriggerImage::Put32;
	Unsorted::CurrentFrame = 300;
	ClearSwizzles();
	ByteStream stream;
	unsigned char id[4];
	Put32(id, 0, 0x4444);
	stream.Bytes.assign(id, id + 4);
	std::vector<unsigned char> image(0x160, 0);
	Put32(image.data(), 0xAC, 0x1000);  // type
	Put32(image.data(), 0xB0, 0x2000);  // firer
	Put32(image.data(), 0xB8, 11);      // the first timer: start, clock, time left
	Put32(image.data(), 0xBC, 12);
	Put32(image.data(), 0xC0, 13);
	Put32(image.data(), 0xC4, 21);      // the arming timer
	Put32(image.data(), 0xC8, 22);
	Put32(image.data(), 0xCC, 23);
	Put32(image.data(), 0x10C, 0x4000); // target
	Put32(image.data(), 0x110, 77);     // speed
	Put32(image.data(), 0x128, 0x3000); // warhead
	Put32(image.data(), 0x130, 0x5000); // weapon
	Put32(image.data(), 0x154, 0x6000); // follow-up animation
	image[0x158] = 1;                   // waiting for it
	stream.Bytes.insert(stream.Bytes.end(), image.begin(), image.end());

	int const listeners = PointerExpiredNotification::NotifyInvalidAnim.Array.Count;
	{
		TypedFakeBullet bullet;
		CheckIs("load: 0", bullet.Load(&stream), 0);
		CheckIs("load: the id and the image read", static_cast<long long>(stream.Position), 4 + 0x160);
		CheckIs("load: the image's speed", bullet.Speed, 77);
		Check("load: both timers started now with nothing left, the clocks kept",
			bullet.Data.UnknownTimer.StartTime == 300 && bullet.Data.UnknownTimer.TimeLeft == 0
			&& bullet.Data.UnknownTimer.Clock == 12 && bullet.Data.ArmTimer.StartTime == 300
			&& bullet.Data.ArmTimer.TimeLeft == 0 && bullet.Data.ArmTimer.Clock == 22);
		Check("load: with a follow-up animation it listens for animations",
			PointerExpiredNotification::NotifyInvalidAnim.Array.Count == listeners + 1
			&& InList(PointerExpiredNotification::NotifyInvalidAnim.Array, &bullet));
		SwizzleManagerClass const & swizzle = SwizzleManagerClass::Instance;
		CheckIs("load: six requests (the object's pointers are 0)", swizzle.Swizzles_Old.Count, 6);
		if (swizzle.Swizzles_Old.Count == 6) {
			SwizzlePointerClass const * const r = swizzle.Swizzles_Old.Items;
			Check("load: type, firer, warhead, target, weapon, follow-up, in that order",
				r[0].ID == 0x1000 && r[0].Pointer == &bullet.Type && r[1].ID == 0x2000 && r[1].Pointer == &bullet.Owner
				&& r[2].ID == 0x3000 && r[2].Pointer == &bullet.WH && r[3].ID == 0x4000
				&& r[3].Pointer == &bullet.Target && r[4].ID == 0x5000 && r[4].Pointer == &bullet.WeaponType
				&& r[5].ID == 0x6000 && r[5].Pointer == &bullet.NextAnim);
		}
		Check("load: the old address announced", swizzle.Swizzles_New.Count == 1
			&& swizzle.Swizzles_New.Items[0].ID == 0x4444 && swizzle.Swizzles_New.Items[0].Pointer == &bullet);
		Check("load: the swizzled pointers null until fixed", bullet.Type == nullptr && bullet.Owner == nullptr
			&& bullet.Target == nullptr && bullet.NextAnim == nullptr);
		ClearSwizzles();

		// A failed read answers the failure, nothing more.
		struct Failing : ByteStream
		{
			long OPENYR_SYSTEM_CALL Read(void *, unsigned long, unsigned long *) override { return static_cast<long>(0x80004005u); }
		} failing;
		Check("load: a failed read answered", static_cast<int>(bullet.Load(&failing)) < 0
			&& SwizzleManagerClass::Instance.Swizzles_Old.Count == 0
			&& PointerExpiredNotification::NotifyInvalidAnim.Array.Count == listeners + 1);
	}
	CheckIs("load: the destructor took it off the listeners", PointerExpiredNotification::NotifyInvalidAnim.Array.Count,
		listeners);
	ClearSwizzles();
}

// The fakes answer their height (slot 114) from Height: kept at Z here
// (flat ground at level 0).
void Put(TypedFakeBullet & bullet, CoordStruct const & where)
{
	bullet.Location = where;
	bullet.Height = where.Z;
}

void Put(FakeObject & object, CoordStruct const & where)
{
	Place(object, where);
	object.Height = where.Z;
}

// A bullet of `type` at `where`, alive, on the map, harmless.
void Ready(TypedFakeBullet & bullet, BulletTypeClass * type, CoordStruct const & where)
{
	Place(bullet, where);
	bullet.Height = where.Z;
	bullet.Health = 0;
	bullet.Type = type;
	bullet.WH = disarm;
	bullet.WeaponType = rays;
}

void TestShouldExplode()
{
	world->Reset();
	BulletTypeClass & type = *shell;
	TypedFakeBullet bullet;
	Ready(bullet, &type, Centre(5, 5, 50));
	CoordStruct where{1, 2, 3};
	Check("plain: no", !bullet.ShouldExplode(&where));
	Check("plain: where it is", SameCoord(where, Centre(5, 5, 50)));
	Put(bullet, Centre(5, 5, -415));
	Check("415 under: no", !bullet.ShouldExplode(&where));
	Put(bullet, Centre(5, 5, -416));
	Check("four levels under: yes", bullet.ShouldExplode(&where) && where.Z == -416);

	// FlakScatter: below the target's centre and under the ground.
	FakeObject target;
	Put(target, Centre(5, 5, 0));
	bullet.Target = &target;
	type.FlakScatter = true;
	Put(bullet, Centre(5, 5, -10));
	Check("flak: under the ground below the target, yes", bullet.ShouldExplode(&where));
	Put(target, Centre(5, 5, -20));
	Check("flak: the target lower, no", !bullet.ShouldExplode(&where));
	Put(target, Centre(5, 5, 0));
	Put(bullet, Centre(5, 5, 0));
	Check("flak: on the ground, no", !bullet.ShouldExplode(&where));
	bullet.Target = nullptr;
	Put(bullet, Centre(5, 5, -10));
	Check("flak: no target, no", !bullet.ShouldExplode(&where));
	type.FlakScatter = false;

	// Level: over ground that is not water.
	Put(bullet, Centre(5, 5, 50));
	type.Level = true;
	Check("level: over land, yes", bullet.ShouldExplode(&where));
	world->At(5, 5).IsoTileTypeIndex = 0; // in the water set (none here: -1 .. 12)
	Check("level: over water, no", !bullet.ShouldExplode(&where));
	world->At(5, 5).IsoTileTypeIndex = 0xFFFF;
	type.Level = false;

	// AA: within 128 of a target in the air.
	type.AA = true;
	FakeObject plane;
	Put(plane, Centre(5, 5, 600));
	bullet.Target = &plane;
	Put(bullet, Centre(5, 5, 500));
	Check("aa: 100 from a target in the air, yes", bullet.ShouldExplode(&where));
	Put(bullet, Centre(5, 5, 472));
	Check("aa: 128 away, no", !bullet.ShouldExplode(&where));
	Put(plane, Centre(5, 5, 100));
	Put(bullet, Centre(5, 5, 50));
	Check("aa: a target low (not in the air), no", !bullet.ShouldExplode(&where));
	type.AA = false;
	bullet.Target = nullptr;
}

// Every cell from 1 to 14 has its own site.
void Sites(bool on)
{
	for (int y = 1; y < World::Side - 1; ++y) {
		for (int x = 1; x < World::Side - 1; ++x) {
			RadSiteClass & site = sites[y * World::Side + x];
			site.BaseCell = CellStruct{static_cast<short>(x), static_cast<short>(y)};
			site.SetSpread(0);
			Empty(site);
			world->At(x, y).RadSite = on ? &site : nullptr;
		}
	}
}

void TestExplode()
{
	world->Reset();
	Sites(true);
	BulletTypeClass & type = *shell;
	type.Cluster = 1;
	FakeObject far;
	Put(far, Centre(9, 9, 0));
	TypedFakeBullet bullet;
	Ready(bullet, &type, Centre(5, 5, 0));
	bullet.Target = &far;
	bullet.Data.Location = Centre(6, 6, 0);

	blasts.clear();
	bullet.Explode(false);
	Check("set place: goes off there", OnlyBlast(6, 6));
	blasts.clear();
	bullet.Explode(true);
	Check("destroyed: where it is", OnlyBlast(5, 5));
	blasts.clear();
	type.Arcing = true;
	bullet.Explode(false);
	Check("arcing: where it is", OnlyBlast(5, 5));
	type.Arcing = false;
	blasts.clear();
	type.ROT = 3;
	bullet.Explode(false);
	Check("homing: where it is", OnlyBlast(5, 5));
	type.ROT = 0;
	blasts.clear();
	bullet.WH = radiant; // EMEffect
	bullet.Explode(false);
	Check("EMEffect: where it is", OnlyBlast(5, 5));
	bullet.WH = disarm;
	blasts.clear();
	bullet.Data.Location = CoordStruct{0, 0, 0};
	bullet.Explode(false);
	Check("no set place: where it is", OnlyBlast(5, 5));

	// A target 10 leptons away across the cell edge: its position.
	FakeObject near;
	Put(near, CoordStruct{7 * 256 + 4, 5 * 256 + 128, 0});
	Put(bullet, CoordStruct{6 * 256 + 250, 5 * 256 + 128, 0});
	bullet.Target = &near;
	blasts.clear();
	bullet.Explode(true);
	Check("near target: there", OnlyBlast(7, 5));
	blasts.clear();
	type.Inaccurate = true;
	bullet.Explode(true);
	Check("near target, inaccurate: where it is", OnlyBlast(6, 5));
	type.Inaccurate = false;

	// 96 leptons away: a flying target's aim point, not one on the ground.
	Put(near, CoordStruct{7 * 256 + 40, 5 * 256 + 128, 600});
	Put(bullet, CoordStruct{6 * 256 + 200, 5 * 256 + 128, 600});
	blasts.clear();
	bullet.Explode(true);
	Check("flying target within 128: there", OnlyBlast(7, 5));
	Put(near, CoordStruct{7 * 256 + 40, 5 * 256 + 128, 0});
	Put(bullet, CoordStruct{6 * 256 + 200, 5 * 256 + 128, 0});
	blasts.clear();
	bullet.Explode(true);
	Check("ground target 96 away: where it is", OnlyBlast(6, 5));

	// Cluster: as often as it says, the first where it is; none for 0.
	Put(bullet, Centre(5, 5, 0));
	bullet.Target = &far;
	type.Cluster = 3;
	blasts.clear();
	bullet.Explode(true);
	Collect();
	// The order is not read off the sites: the first's cell is among them.
	bool first = false;
	bool around = true;
	for (CellStruct const & cell : blasts) {
		first = first || (cell.X == 5 && cell.Y == 5);
		around = around && cell.X >= 3 && cell.X <= 7 && cell.Y >= 3 && cell.Y <= 7;
	}
	Check("cluster 3: three times, the first where it is", blasts.size() == 3 && first);
	Check("cluster 3: the others within two cells", around);
	blasts.clear();
	bullet.IsAlive = false;
	bullet.Explode(true);
	Check("cluster 3, dead after the first: once", OnlyBlast(5, 5));
	bullet.IsAlive = true;
	type.Cluster = 0;
	blasts.clear();
	bullet.Explode(true);
	Collect();
	Check("cluster 0: never", blasts.empty());

	// Airburst: once, where it is, whatever was set (no bullets can be
	// made: nothing is registered for the class).
	type.Cluster = 3;
	type.Airburst = true;
	type.AirburstWeapon = burst;
	bullet.Data.Location = Centre(6, 6, 0);
	blasts.clear();
	bullet.Explode(false);
	Check("airburst: once where it is", OnlyBlast(5, 5));
	type.Cluster = 1;
	type.Airburst = false;
	type.AirburstWeapon = nullptr;
	Sites(false);
}

} // namespace

int main()
{
	static World theWorld;
	world = &theWorld;
	LightSourceClass::LightingEnabled = false;
	Platform_ClearComClasses(); // no bullet can be made
	shell = new BulletTypeClass;
	disarm = new WarheadTypeClass;
	disarm->BombDisarm = true;
	radiant = new WarheadTypeClass;
	radiant->BombDisarm = true;
	radiant->EMEffect = true;
	WarheadTypeClass * const spread = new WarheadTypeClass;
	spread->CellSpread = 1.0;
	rays = new WeaponTypeClass;
	rays->RadLevel = 9;
	rays->Warhead = spread;
	burstShell = new BulletTypeClass;
	burst = new WeaponTypeClass;
	burst->Projectile = burstShell;
	burst->Warhead = disarm;
	sites = new RadSiteClass[World::Side * World::Side];
	theWorld.Rules.RadDurationMultiple = 1;
	// The site divides its duration by both delays and the intensity by
	// the light steps (a divide fault at 0 in the executable): a level
	// delay longer than any site's duration (no level steps, as at 0 under
	// RadSiteZeroDelay) and a light delay of one frame.
	theWorld.Rules.RadLevelDelay = 1000;
	theWorld.Rules.RadLightDelay = 1;
	TestData();
	TestLifetime();
	TestLoad();
	TestShouldExplode();
	TestExplode();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
