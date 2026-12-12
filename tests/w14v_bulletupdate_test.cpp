// VERIFIES 0x4666E0
// A projectile's frame, BulletClass::Update (wave 14a, vehicle range), on the
// wave 10a world: the waiting for a follow-up animation, the shape frames
// and the trailer, the flight of a type that does not home (gravity, the
// ground and its slope, a bridge deck, a wall, the target's cell, the map's
// edge, too slow, Vertical, Dropping), the flight of a homing type (through
// the homing step HomingFlightStep, 0x5B20F0), the arrival
// (BulletData::Approach, the jump to the target, a jump-jet firer) and the
// NUKE warhead's wait for its NUKEBALL animation.
//
// Expected values by hand from the disassembly. The game's square root is a
// table (Math::sqrt, 0x4CAC40): every length the test reads exactly is a
// power of two, which the table gives exactly; the other lengths only meet
// comparisons far from their limits. Detonations are told apart by their
// cells as in w14v_bullet_test: the weapon radiates (RadLevel 9) and every
// cell already has a radiation site, so each detonation adds to the site of
// its cell through RadSiteClass::Add (0x65B530, converted in wave 14b): with
// RadDurationMultiple 1 a site's RadLevel is 9 for each detonation on its
// cell, which the test reads off the sites; the warheads do nothing else
// and the bullets no damage.
//
// The homing step (0x5B20F0, converted in wave 14b and verified by
// tests/w14m_homing_test.cpp) is not scripted: what it was given is read
// off its outcome. The test runs it again as a twin on copies of the
// arguments worked out by hand (on the same map, after the frame) and
// compares the projectile's position and velocity with the twin's; where an
// argument is to be told apart, the twin given another value differs.
#include "w12n_common.h"

#include "bullet/bulletclass.h"
#include "bullet/bulletmath.h"
#include "bullettype/bullettypeclass.h"
#include "game/initialvalues.h"
#include "ini/cciniclass.h"
#include "library/alpha2.h"
#include "library/library.h"
#include "lighting/lightsourceclass.h"
#include "object/pointerexpirednotification.h"
#include "radar/radareventclass.h"
#include "radsite/radsiteclass.h"
#include "runtime/homingstep.h"
#include "super/nukeflash.h"
#include "super/superweapontypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

// The types never go (they do not leave the announcement lists).
WarheadTypeClass * disarm = nullptr;
WarheadTypeClass * nuke = nullptr;
WeaponTypeClass * rays = nullptr;
UnitTypeClass * tank = nullptr;
UnitTypeClass * jumper = nullptr;
AnimTypeClass * trail = nullptr;
AnimTypeClass * nukeball = nullptr;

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

// No detonation since blasts was cleared.
bool NoBlast()
{
	Collect();
	return blasts.empty();
}

// What the homing step (HomingFlightStep, 0x5B20F0) makes of the given
// arguments, run on copies: the position, the velocity and the answer.
struct Stepped
{
	CoordStruct Coord;
	Vector3D<double> Velocity;
	int Reach;
};

struct Flags
{
	bool AtAircraft = false;
	bool Airburst = false;
	bool VeryHigh = false;
	bool Level = false;
};

Stepped Twin(CoordStruct coord, Vector3D<double> velocity, CoordStruct const & aim, unsigned short raw,
	Flags const & flags = Flags{})
{
	DirStruct turn;
	turn.Raw = raw;
	turn.Padding = 0;
	int const reach = HomingFlightStep(&coord, &velocity, &aim, &turn, flags.AtAircraft, flags.Airburst,
		flags.VeryHigh, flags.Level);
	return Stepped{coord, velocity, reach};
}

// The projectile's height is ObjectClass's (0x5F5F40, the slot the
// executable's bullet keeps): its Z over the ground.
struct Round : TypedFakeBullet
{
	int GetHeight() const override { return this->ObjectClass::GetHeight(); }
};

bool SameCoord(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

bool SameVelocity(Vector3D<double> const & v, double x, double y, double z)
{
	return v.X == x && v.Y == y && v.Z == z;
}

bool OnlyBlast(int x, int y)
{
	Collect();
	return blasts.size() == 1 && blasts[0].X == x && blasts[0].Y == y;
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

bool Cell(CellStruct const & cell, int x, int y)
{
	return cell.X == x && cell.Y == y;
}

// A fresh projectile type: no homing, no shape frames, no trailer,
// Elasticity 0.5, one detonation.
BulletTypeClass & NewType()
{
	BulletTypeClass & type = *new BulletTypeClass;
	type.ROT = 0;
	type.Acceleration = 0;
	type.Elasticity = 0.5;
	type.Cluster = 1;
	type.Trailer = nullptr;
	return type;
}

// A harmless bullet of `type` at `where` with `velocity`, alive, on the
// map, its target cell far off (9, 9).
void Ready(Round & bullet, BulletTypeClass & type, CoordStruct const & where, Vector3D<double> const & velocity)
{
	Place(bullet, where);
	bullet.Health = 0;
	bullet.Type = &type;
	bullet.WH = disarm;
	bullet.WeaponType = rays;
	bullet.Velocity = velocity;
	bullet.TargetCoords = Centre(9, 9);
}

void Put(FakeObject & object, CoordStruct const & where)
{
	Place(object, where);
	object.Height = where.Z;
}

// The first frame from `from` at which the bullet's fifteen-frame homing
// cycle is at 0 (the sine term vanishes).
int PhaseZeroFrame(BulletClass const & bullet, int from)
{
	int frame = from;
	while ((bullet.Fetch_ID() + frame) % 15 != 0) {
		++frame;
	}
	return frame;
}

// Every test starts on bare ground with the same rules and clears up the
// animations and the destroyed list it leaves.
struct Scene
{
	Scene()
	{
		world->Reset();
		world->Rules.Gravity = 6;
		world->Rules.MissileROTVar = 0.5;
		world->Rules.MissileSafetyAltitude = 500;
		Unsorted::CurrentFrame = 300;
		blasts.clear();
	}
	~Scene()
	{
		DropAnims(Anims, Destroyed);
		blasts.clear();
		world->Reset();
	}
	int Anims = AnimClass::Array.Count;
	int Destroyed = DestroyedObjects.Count;
};

void TestDeadAndWaiting()
{
	Scene scene;
	BulletTypeClass & type = NewType();
	Round bullet;
	Ready(bullet, type, Centre(5, 5, 500), Vector3D<double>{16.0, 0.0, 0.0});
	bullet.IsAlive = false;
	bullet.Update();
	Check("dead: not moved", SameCoord(bullet.Location, Centre(5, 5, 500)) && bullet.Marks == 0);
	Check("dead: nothing noted", Cell(bullet.LastMapCoords, -1, -1) && bullet.UnInits == 0 && NoBlast());

	// Waiting for its follow-up animation: nothing at all while it is there.
	bullet.IsAlive = true;
	static char stand_in[8];
	bullet.SpawnNextAnim = true;
	bullet.NextAnim = reinterpret_cast<AnimClass *>(stand_in);
	PointerExpiredNotification::NotifyInvalidAnim.Array.AddItem(&bullet);
	bullet.Update();
	Check("waiting: not moved, nothing noted", SameCoord(bullet.Location, Centre(5, 5, 500)) && bullet.Marks == 0
		&& Cell(bullet.LastMapCoords, -1, -1) && bullet.UnInits == 0 && NoBlast());
	Check("waiting: still waiting", bullet.SpawnNextAnim
		&& InList(PointerExpiredNotification::NotifyInvalidAnim.Array, &bullet));

	// The animation gone: off the listeners, it goes off where it is and is
	// removed; it does not fly this frame.
	bullet.NextAnim = nullptr;
	bullet.Update();
	Check("animation gone: no longer waiting or listening", !bullet.SpawnNextAnim
		&& !InList(PointerExpiredNotification::NotifyInvalidAnim.Array, &bullet));
	Check("animation gone: goes off where it is", OnlyBlast(5, 5));
	Check("animation gone: removed, not moved", bullet.UnInits == 1 && !bullet.IsAlive
		&& SameCoord(bullet.Location, Centre(5, 5, 500)) && Cell(bullet.LastMapCoords, -1, -1));
}

void TestCruise()
{
	Scene scene;
	BulletTypeClass & type = NewType();
	type.AnimLow = 2;
	type.AnimHigh = 4;
	type.AnimRate = 3;
	type.Trailer = trail;
	type.SpawnDelay = 3;
	type.ScaledSpawnDelay = 0;
	type.Degenerates = true;
	Round bullet;
	Ready(bullet, type, Centre(5, 5, 500), Vector3D<double>{16.0, 0.0, 0.0});
	bullet.Health = 9;
	bullet.AnimFrame = 4;
	bullet.AnimRateCounter = 1;
	int const anims = AnimClass::Array.Count;

	// Frame 300: the trailer (300 % 3 == 0) where it was; gravity 6 takes
	// the vertical speed to -6 and the position from (1408, 1408, 500) to
	// (1424, 1408, 494).
	bullet.Update();
	Check("cruise: moved by the velocity after gravity", SameCoord(bullet.Location, CoordStruct{1424, 1408, 494}));
	Check("cruise: the velocity keeps gravity", SameVelocity(bullet.Velocity, 16.0, 0.0, -6.0));
	Check("cruise: marked changed once", bullet.Marks == 1 && bullet.LastMark == MarkType::Change);
	Check("cruise: its cell noted", Cell(bullet.LastMapCoords, 5, 5));
	Check("cruise: still flying", bullet.UnInits == 0 && bullet.IsAlive && NoBlast());
	Check("cruise: the shape frame past AnimHigh back to AnimLow, the count to AnimRate",
		bullet.AnimFrame == 2 && bullet.AnimRateCounter == 3);
	Check("cruise: Degenerates, health 9 to 8", bullet.Health == 8);
	Check("cruise: the trailer, flags 0x600", AnimClass::Array.Count == anims + 1
		&& AnimClass::Array.Items[anims]->Type == trail && AnimClass::Array.Items[anims]->AnimFlags == 0x600);

	// Frame 301: no trailer; the count goes down, the frame stays.
	Unsorted::CurrentFrame = 301;
	bullet.Update();
	Check("cruise 2: no trailer", AnimClass::Array.Count == anims + 1);
	Check("cruise 2: the count 2, the frame kept", bullet.AnimFrame == 2 && bullet.AnimRateCounter == 2);
	Check("cruise 2: on, falling faster", SameCoord(bullet.Location, CoordStruct{1440, 1408, 482})
		&& SameVelocity(bullet.Velocity, 16.0, 0.0, -12.0));
	Check("cruise 2: health 7", bullet.Health == 7);

	// A scaled delay of 7 goes before SpawnDelay: 301 % 7 == 0. Health 5
	// stays.
	type.ScaledSpawnDelay = 7;
	bullet.Health = 5;
	bullet.Update();
	Check("scaled delay: a trailer", AnimClass::Array.Count == anims + 2
		&& AnimClass::Array.Items[anims + 1]->Type == trail);
	Check("scaled delay: health 5 kept", bullet.Health == 5);
}

// The identity, or a quarter turn about X (Y to Z), for slope 0.
void RampZero(bool turned)
{
	Matrix3D & ramp = VoxelRampMatrix[0];
	ramp = Matrix3D{};
	ramp.row[0][0] = 1.0f;
	if (turned) {
		ramp.row[1][2] = -1.0f;
		ramp.row[2][1] = 1.0f;
	} else {
		ramp.row[1][1] = 1.0f;
		ramp.row[2][2] = 1.0f;
	}
}

void TestGround()
{
	Matrix3D const saved = VoxelRampMatrix[0];
	{
		// No firer: (1528, 1408, 4) with (16, 0, -2) falls to -4 (gravity
		// 6) in cell (6, 5); it is put on the ground and the velocity
		// bounces off the flat slope: (16, 0, -8) halved, Z reversed.
		Scene scene;
		RampZero(false);
		BulletTypeClass & type = NewType();
		Round bullet;
		Ready(bullet, type, CoordStruct{1528, 1408, 4}, Vector3D<double>{16.0, 0.0, -2.0});
		bullet.Update();
		Check("ground: on the ground", SameCoord(bullet.Location, CoordStruct{1544, 1408, 0}));
		Check("ground: bounced, (8, 0, 4)", SameVelocity(bullet.Velocity, 8.0, 0.0, 4.0));
		Check("ground: goes off there and is removed", OnlyBlast(6, 5) && bullet.UnInits == 1 && !bullet.IsAlive);
		Check("ground: its cell noted", Cell(bullet.LastMapCoords, 6, 5));
	}
	{
		// The slope's matrix turns Y to Z: through it the bounce leaves Z
		// as it was, halved: (8, 0, -4).
		Scene scene;
		RampZero(true);
		BulletTypeClass & type = NewType();
		Round bullet;
		Ready(bullet, type, CoordStruct{1528, 1408, 4}, Vector3D<double>{16.0, 0.0, -2.0});
		bullet.Update();
		Check("tilted ground: bounced through the slope, (8, 0, -4)", SameVelocity(bullet.Velocity, 8.0, 0.0, -4.0));
		Check("tilted ground: goes off", OnlyBlast(6, 5) && bullet.UnInits == 1);
	}
	VoxelRampMatrix[0] = saved;
	{
		// With a firer the ground is left to ShouldExplode (four levels
		// down): it flies on under it.
		Scene scene;
		FakeTechno firer(AbstractType::Unit);
		firer.TypePtr = tank;
		BulletTypeClass & type = NewType();
		Round bullet;
		Ready(bullet, type, Centre(5, 5, 4), Vector3D<double>{16.0, 0.0, -2.0});
		bullet.Owner = &firer;
		bullet.Update();
		Check("firer's, ground: flies on under it", SameCoord(bullet.Location, CoordStruct{1424, 1408, -4})
			&& SameVelocity(bullet.Velocity, 16.0, 0.0, -8.0) && bullet.UnInits == 0 && NoBlast());
		bullet.Owner = nullptr;
	}
	{
		// A Dropping type that is not falling goes off at once; under the
		// ground (a firer's, -16 after gravity) it is put on it first
		// (SetHeight 0, which marks it up and down again).
		Scene scene;
		FakeTechno firer(AbstractType::Unit);
		firer.TypePtr = tank;
		BulletTypeClass & type = NewType();
		type.Dropping = true;
		Round bullet;
		Ready(bullet, type, Centre(5, 5, -10), Vector3D<double>{16.0, 0.0, 0.0});
		bullet.Owner = &firer;
		bullet.Update();
		Check("dropping under the ground: put on it", SameCoord(bullet.Location, CoordStruct{1424, 1408, 0}));
		CheckIs("dropping under the ground: marked changed, up and down", bullet.Marks, 3);
		Check("dropping: goes off at once", OnlyBlast(5, 5) && bullet.UnInits == 1);
		bullet.Owner = nullptr;
	}
}

void TestBridgeAndWall()
{
	Matrix3D const saved = VoxelRampMatrix[0];
	{
		// A firer's projectile down through the deck (416 over the ground of
		// a bridge head): it stops on it and goes off.
		Scene scene;
		world->At(5, 5).Flags |= static_cast<unsigned>(CellFlag::BridgeHead);
		FakeTechno firer(AbstractType::Unit);
		firer.TypePtr = tank;
		BulletTypeClass & type = NewType();
		Round bullet;
		Ready(bullet, type, Centre(5, 5, 420), Vector3D<double>{16.0, 0.0, -8.0});
		bullet.Owner = &firer;
		bullet.Update();
		CheckIs("bridge: the deck is 416 over the ground", InitialValues::g_89de64, 416);
		Check("bridge, down: on the deck", SameCoord(bullet.Location, CoordStruct{1424, 1408, 416}));
		Check("bridge, down: the velocity after gravity", SameVelocity(bullet.Velocity, 16.0, 0.0, -14.0));
		Check("bridge, down: goes off", OnlyBlast(5, 5) && bullet.UnInits == 1);
		bullet.Owner = nullptr;
	}
	{
		// Up through it without a firer: 20 under the deck, and the bounce.
		Scene scene;
		RampZero(false);
		world->At(5, 5).Flags |= static_cast<unsigned>(CellFlag::BridgeHead);
		BulletTypeClass & type = NewType();
		Round bullet;
		Ready(bullet, type, Centre(5, 5, 410), Vector3D<double>{16.0, 0.0, 16.0});
		bullet.Update();
		Check("bridge, up: 20 under the deck", SameCoord(bullet.Location, CoordStruct{1424, 1408, 396}));
		Check("bridge, up: bounced, (8, 0, -5)", SameVelocity(bullet.Velocity, 8.0, 0.0, -5.0));
		Check("bridge, up: goes off", OnlyBlast(5, 5) && bullet.UnInits == 1);
	}
	{
		// A wall (overlay 2) within 150 over the ground: without a firer it
		// hits, is put on the ground and goes off.
		Scene scene;
		RampZero(false);
		world->At(6, 5).OverlayTypeIndex = 2;
		BulletTypeClass & type = NewType();
		Round bullet;
		Ready(bullet, type, CoordStruct{1528, 1408, 100}, Vector3D<double>{16.0, 0.0, 0.0});
		bullet.Update();
		Check("wall: on the ground", SameCoord(bullet.Location, CoordStruct{1544, 1408, 0}));
		Check("wall: bounced, (8, 0, 3)", SameVelocity(bullet.Velocity, 8.0, 0.0, 3.0));
		Check("wall: goes off", OnlyBlast(6, 5) && bullet.UnInits == 1);
	}
	VoxelRampMatrix[0] = saved;
	{
		// A firer's projectile is not stopped by the wall here.
		Scene scene;
		world->At(6, 5).OverlayTypeIndex = 2;
		FakeTechno firer(AbstractType::Unit);
		firer.TypePtr = tank;
		BulletTypeClass & type = NewType();
		Round bullet;
		Ready(bullet, type, CoordStruct{1528, 1408, 100}, Vector3D<double>{16.0, 0.0, 0.0});
		bullet.Owner = &firer;
		bullet.Update();
		Check("firer's, wall: flies on", SameCoord(bullet.Location, CoordStruct{1544, 1408, 94})
			&& SameVelocity(bullet.Velocity, 16.0, 0.0, -6.0) && bullet.UnInits == 0 && NoBlast());
		bullet.Owner = nullptr;
	}
}

void TestTargetCell()
{
	CheckIs("target cell: a cell level is 104", InitialValues::g_89de70, 104);
	// (1408, 1408, 150) to (1424, 1408, 144) in the target's cell (5, 5),
	// under two levels: it goes off there. A target 200 away along X (on
	// the ground): the distance with half the height, sqrt(200^2 + 72^2)
	// = 212, a third is 70, within 128: it jumps there.
	{
		Scene scene;
		FakeObject near;
		Put(near, CoordStruct{1624, 1408, 0});
		BulletTypeClass & type = NewType();
		Round bullet;
		Ready(bullet, type, Centre(5, 5, 150), Vector3D<double>{16.0, 0.0, 0.0});
		bullet.TargetCoords = Centre(5, 5);
		bullet.Target = &near;
		bullet.Update();
		Check("target cell: jumped to the target", SameCoord(bullet.Location, CoordStruct{1624, 1408, 0}));
		Check("target cell: the velocity kept", SameVelocity(bullet.Velocity, 16.0, 0.0, 0.0));
		Check("target cell: goes off at the target", OnlyBlast(6, 5) && bullet.UnInits == 1);
		Check("target cell: the cell flown to noted", Cell(bullet.LastMapCoords, 5, 5));
	}
	{
		// 500 away: sqrt(500^2 + 72^2) = 505, a third 168: no jump.
		Scene scene;
		FakeObject far;
		Put(far, CoordStruct{1924, 1408, 0});
		BulletTypeClass & type = NewType();
		Round bullet;
		Ready(bullet, type, Centre(5, 5, 150), Vector3D<double>{16.0, 0.0, 0.0});
		bullet.TargetCoords = Centre(5, 5);
		bullet.Target = &far;
		bullet.Update();
		Check("target cell, far target: no jump", SameCoord(bullet.Location, CoordStruct{1424, 1408, 144}));
		Check("target cell, far target: goes off where it is", OnlyBlast(5, 5) && bullet.UnInits == 1);
	}
	{
		// Inaccurate: no jump.
		Scene scene;
		FakeObject near;
		Put(near, CoordStruct{1624, 1408, 0});
		BulletTypeClass & type = NewType();
		type.Inaccurate = true;
		Round bullet;
		Ready(bullet, type, Centre(5, 5, 150), Vector3D<double>{16.0, 0.0, 0.0});
		bullet.TargetCoords = Centre(5, 5);
		bullet.Target = &near;
		bullet.Update();
		Check("target cell, inaccurate: no jump", SameCoord(bullet.Location, CoordStruct{1424, 1408, 144}));
		Check("target cell, inaccurate: goes off where it is", OnlyBlast(5, 5) && bullet.UnInits == 1);
	}
	{
		// Two levels up (208) is not low: on it flies.
		Scene scene;
		BulletTypeClass & type = NewType();
		Round bullet;
		Ready(bullet, type, Centre(5, 5, 208), Vector3D<double>{16.0, 0.0, 0.0});
		bullet.TargetCoords = Centre(5, 5);
		bullet.Update();
		Check("target cell, two levels up: flies on", bullet.UnInits == 0 && NoBlast()
			&& SameCoord(bullet.Location, CoordStruct{1424, 1408, 202}));
	}
}

void TestApproach()
{
	// A Ranged type arrived where it was sent (BulletData::Approach 1):
	// it jumps to its target however far, and goes off there (Explode with
	// false: the set place first, then the target it now sits on).
	{
		Scene scene;
		FakeObject far;
		Put(far, CoordStruct{1924, 1408, 0});
		BulletTypeClass & type = NewType();
		type.Ranged = true;
		Round bullet;
		Ready(bullet, type, Centre(5, 5, 500), Vector3D<double>{16.0, 0.0, 0.0});
		bullet.Target = &far;
		bullet.Data.Location = CoordStruct{1424, 1408, 494};
		bullet.Update();
		Check("arrived: jumped to the target", SameCoord(bullet.Location, CoordStruct{1924, 1408, 0}));
		Check("arrived: goes off at the target", OnlyBlast(7, 5) && bullet.UnInits == 1);
	}
	// Passed the place (Approach 2: 200 away, half 100, farther than the
	// 50 noted): no jump; it goes off at the set place.
	{
		Scene scene;
		FakeObject far;
		Put(far, CoordStruct{1924, 1408, 0});
		FakeTechno firer(AbstractType::Unit);
		firer.TypePtr = tank;
		BulletTypeClass & type = NewType();
		type.Ranged = true;
		Round bullet;
		Ready(bullet, type, Centre(5, 5, 500), Vector3D<double>{16.0, 0.0, 0.0});
		bullet.Target = &far;
		bullet.Owner = &firer;
		bullet.Data.Location = CoordStruct{1624, 1408, 494};
		bullet.Data.Distance = 50;
		bullet.Update();
		Check("passed: no jump", SameCoord(bullet.Location, CoordStruct{1424, 1408, 494}));
		Check("passed: goes off at the set place", OnlyBlast(6, 5) && bullet.UnInits == 1);
		bullet.Owner = nullptr;
	}
	// A jump-jet firer's projectile that passed counts as arrived: it jumps.
	{
		Scene scene;
		FakeObject far;
		Put(far, CoordStruct{1924, 1408, 0});
		FakeTechno firer(AbstractType::Unit);
		firer.TypePtr = jumper;
		BulletTypeClass & type = NewType();
		type.Ranged = true;
		Round bullet;
		Ready(bullet, type, Centre(5, 5, 500), Vector3D<double>{16.0, 0.0, 0.0});
		bullet.Target = &far;
		bullet.Owner = &firer;
		bullet.Data.Location = CoordStruct{1624, 1408, 494};
		bullet.Data.Distance = 50;
		bullet.Update();
		Check("jump-jet firer, passed: jumped to the target", SameCoord(bullet.Location, CoordStruct{1924, 1408, 0}));
		Check("jump-jet firer, passed: goes off at the target", OnlyBlast(7, 5) && bullet.UnInits == 1);
		bullet.Owner = nullptr;
	}
	// Not a Ranged type: the place (1008 away) is not asked about, so no
	// distance is noted; it flies on.
	{
		Scene scene;
		BulletTypeClass & type = NewType();
		Round bullet;
		Ready(bullet, type, Centre(5, 5, 500), Vector3D<double>{16.0, 0.0, 0.0});
		bullet.Data.Location = CoordStruct{2432, 1408, 494};
		bullet.Update();
		Check("not ranged: flies on", bullet.UnInits == 0 && NoBlast());
		CheckIs("not ranged: no distance noted", bullet.Data.Distance, 0);
		// Ranged: noted (half of 1008).
		type.Ranged = true;
		bullet.Update();
		Check("ranged, far: noted, flies on", bullet.Data.Distance > 490 && bullet.Data.Distance < 510
			&& bullet.UnInits == 0);
	}
}

void TestEdgeAndSlow()
{
	{
		// (896, 640, 500) in cell (3, 2) to (696, 640, 494) in (2, 2), off
		// the map: removed without going off or moving; the velocity kept.
		Scene scene;
		BulletTypeClass & type = NewType();
		Round bullet;
		Ready(bullet, type, Centre(3, 2, 500), Vector3D<double>{-200.0, 0.0, 0.0});
		bullet.Update();
		Check("off the map: removed", bullet.UnInits == 1 && !bullet.IsAlive && bullet.Marks == 1);
		Check("off the map: no detonation", NoBlast());
		Check("off the map: not moved", SameCoord(bullet.Location, Centre(3, 2, 500)));
		Check("off the map: the velocity kept", SameVelocity(bullet.Velocity, -200.0, 0.0, 0.0));
		Check("off the map: its own cell noted", Cell(bullet.LastMapCoords, 3, 2));
	}
	{
		// (4, 0, 6) less gravity 6 is (4, 0, 0): under 10 leptons a frame
		// and 8 high (under 10): it goes off.
		Scene scene;
		BulletTypeClass & type = NewType();
		Round bullet;
		Ready(bullet, type, Centre(5, 5, 8), Vector3D<double>{4.0, 0.0, 6.0});
		bullet.Update();
		Check("slow and low: moved", SameCoord(bullet.Location, CoordStruct{1412, 1408, 8}));
		Check("slow and low: goes off", OnlyBlast(5, 5) && bullet.UnInits == 1);
	}
	{
		// The same 16 high: on it flies.
		Scene scene;
		BulletTypeClass & type = NewType();
		Round bullet;
		Ready(bullet, type, Centre(5, 5, 16), Vector3D<double>{4.0, 0.0, 6.0});
		bullet.Update();
		Check("slow, 16 high: flies on", bullet.UnInits == 0 && NoBlast());
	}
}

void TestVertical()
{
	Scene scene;
	BulletTypeClass & type = NewType();
	type.Vertical = true;
	type.Acceleration = 4;
	type.DetonationAltitude = 1000;
	Round bullet;
	Ready(bullet, type, Centre(5, 5, 100), Vector3D<double>{0.0, 0.0, 16.0});
	bullet.Speed = 64;
	// 16 below Speed 64: 16 + 4 = 20 (scaled by 20 / 16); no gravity.
	bullet.Update();
	Check("vertical: up by 20", SameCoord(bullet.Location, Centre(5, 5, 120)));
	Check("vertical: the velocity sped up", SameVelocity(bullet.Velocity, 0.0, 0.0, 20.0));
	Check("vertical: flies on", bullet.UnInits == 0 && NoBlast() && Cell(bullet.LastMapCoords, 5, 5));

	// Above DetonationAltitude: 990 + 20 = 1010 goes off.
	Round high;
	Ready(high, type, Centre(5, 5, 990), Vector3D<double>{0.0, 0.0, 16.0});
	high.Speed = 64;
	high.Update();
	Check("vertical, over the altitude: there", SameCoord(high.Location, Centre(5, 5, 1010)));
	Check("vertical, over the altitude: goes off", OnlyBlast(5, 5) && high.UnInits == 1);
}

// A homing type: ROT 10, Acceleration 4.
BulletTypeClass & HomingType()
{
	BulletTypeClass & type = NewType();
	type.ROT = 10;
	type.Acceleration = 4;
	type.CourseLockDuration = 0;
	return type;
}

bool SameVelocity(Vector3D<double> const & a, Vector3D<double> const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

bool AsTwin(Round const & bullet, Stepped const & twin)
{
	return SameCoord(bullet.Location, twin.Coord) && SameVelocity(bullet.Velocity, twin.Velocity);
}

void TestHoming()
{
	{
		// Speed 256 (40 or more) frees the course. The cycle at 0: the turn
		// is ROT * (1 + MissileROTVar) = 15, in the high byte; 512 from the
		// aim (not within 256), not scaled. The step moves it by the
		// velocity, 256 nearer: 256 of progress, the first of 60 frames.
		// The target straight ahead: the velocity stays as it was.
		Scene scene;
		FakeObject target;
		Put(target, Centre(7, 5, 300));
		BulletTypeClass & type = HomingType();
		Round bullet;
		Ready(bullet, type, Centre(5, 5, 300), Vector3D<double>{256.0, 0.0, 0.0});
		bullet.Speed = 256;
		bullet.Target = &target;
		bullet.Data.Location = Centre(7, 5, 300);
		bullet.Data.Distance = 300;
		Unsorted::CurrentFrame = PhaseZeroFrame(bullet, 300);
		bullet.Update();
		Stepped const twin = Twin(Centre(5, 5, 300), Vector3D<double>{256.0, 0.0, 0.0}, Centre(7, 5, 300), 0x0F00);
		Check("homing: as the step from where it was, the velocity unchanged, at the target's aim point",
			AsTwin(bullet, twin));
		Check("homing: the course freed", !bullet.CourseLock);
		Check("homing: 256 of progress, one frame counted", bullet.unknown_118 == 1 && bullet.unknown_120 == 256.0);
		Check("homing: moved", SameCoord(bullet.Location, Centre(6, 5, 300)));
		Check("homing: flies on", bullet.UnInits == 0 && NoBlast() && Cell(bullet.LastMapCoords, 6, 5));
		CheckIs("homing: the place 256 away, half noted", bullet.Data.Distance, 128);
	}
	{
		// The target off to the side (7, 7): the heading turns by the whole
		// turn, 15 in the high byte (not 14 or 16).
		Scene scene;
		FakeObject target;
		Put(target, Centre(7, 7, 300));
		BulletTypeClass & type = HomingType();
		Round bullet;
		Ready(bullet, type, Centre(5, 5, 300), Vector3D<double>{256.0, 0.0, 0.0});
		bullet.Speed = 256;
		bullet.Target = &target;
		bullet.Data.Location = Centre(7, 7, 300);
		Unsorted::CurrentFrame = PhaseZeroFrame(bullet, 300);
		bullet.Update();
		CoordStruct const from = Centre(5, 5, 300);
		Vector3D<double> const given{256.0, 0.0, 0.0};
		Stepped const twin = Twin(from, given, Centre(7, 7, 300), 0x0F00);
		Check("homing, aside: the turn 15", AsTwin(bullet, twin));
		Check("homing, aside: turned", !SameVelocity(twin.Velocity, given));
		Stepped const fourteen = Twin(from, given, Centre(7, 7, 300), 0x0E00);
		Stepped const sixteen = Twin(from, given, Centre(7, 7, 300), 0x1000);
		Check("homing, aside: not 14 or 16", !SameVelocity(bullet.Velocity, fourteen.Velocity)
			&& !SameVelocity(bullet.Velocity, sixteen.Velocity));
		Check("homing, aside: flies on", bullet.UnInits == 0 && NoBlast());
	}
	{
		// An aircraft 128 away (within 256): the turn half again, 22. The
		// step moves it 96 and answers 32, not over half the speed (48):
		// it goes off over the aim and is put there. 128 of progress after
		// 60 frames: the sum (0 decayed, plus 128) is not under 60.
		Scene scene;
		FakeObject plane(AbstractType::Aircraft);
		Put(plane, CoordStruct{1536, 1408, 300});
		BulletTypeClass & type = HomingType();
		Round bullet;
		Ready(bullet, type, Centre(5, 5, 300), Vector3D<double>{96.0, 0.0, 0.0});
		bullet.Speed = 96;
		bullet.Target = &plane;
		bullet.Data.Location = CoordStruct{1536, 1408, 300};
		bullet.Data.Distance = 300;
		bullet.unknown_118 = 60;
		Unsorted::CurrentFrame = PhaseZeroFrame(bullet, 300);
		bullet.Update();
		Flags aircraft;
		aircraft.AtAircraft = true;
		Stepped const twin = Twin(Centre(5, 5, 300), Vector3D<double>{96.0, 0.0, 0.0}, CoordStruct{1536, 1408, 300},
			0x1600, aircraft);
		CheckIs("homing, near: the step's answer 32", twin.Reach, 32);
		Check("homing, near: the velocity as the step left it", SameVelocity(bullet.Velocity, twin.Velocity));
		Check("homing, near: put on the aim", SameCoord(bullet.Location, CoordStruct{1536, 1408, 300}));
		Check("homing, near: goes off there", OnlyBlast(6, 5) && bullet.UnInits == 1);
		Check("homing, near: 128 summed after 60 frames", bullet.unknown_118 == 60 && bullet.unknown_120 == 128.0);
	}
	{
		// An aircraft far off (8 cells): the step does not keep the
		// height over the ground as it does for any other target.
		Scene scene;
		FakeObject plane(AbstractType::Aircraft);
		Put(plane, Centre(10, 5, 300));
		BulletTypeClass & type = HomingType();
		Round bullet;
		Ready(bullet, type, Centre(2, 5, 300), Vector3D<double>{64.0, 0.0, 0.0});
		bullet.Speed = 64;
		bullet.Target = &plane;
		bullet.Data.Location = Centre(10, 5, 300);
		Unsorted::CurrentFrame = PhaseZeroFrame(bullet, 300);
		bullet.Update();
		Flags aircraft;
		aircraft.AtAircraft = true;
		CoordStruct const from = Centre(2, 5, 300);
		Vector3D<double> const given{64.0, 0.0, 0.0};
		Check("homing, far aircraft: told to the step", AsTwin(bullet, Twin(from, given, Centre(10, 5, 300), 0x0F00,
			aircraft)));
		Check("homing, far aircraft: not as for another target",
			!AsTwin(bullet, Twin(from, given, Centre(10, 5, 300), 0x0F00)));
		Check("homing, far aircraft: flies on", bullet.UnInits == 0 && NoBlast());
	}
	{
		// No progress after 60 frames: the target 4 cells off to the side,
		// the bullet moved 64 across before it turns (2 farther). 30
		// decayed by 1/60 (29.5) less 2 is under 60 (and not below 0): it
		// goes off where the step left it.
		Scene scene;
		FakeObject target;
		Put(target, Centre(5, 9, 300));
		BulletTypeClass & type = HomingType();
		Round bullet;
		Ready(bullet, type, Centre(5, 5, 300), Vector3D<double>{64.0, 0.0, 0.0});
		bullet.Speed = 64;
		bullet.Target = &target;
		bullet.Data.Location = Centre(5, 9, 300);
		bullet.unknown_118 = 60;
		bullet.unknown_120 = 30.0;
		Unsorted::CurrentFrame = PhaseZeroFrame(bullet, 300);
		bullet.Update();
		CoordStruct const from = Centre(5, 5, 300);
		CoordStruct const aim = Centre(5, 9, 300);
		Stepped const twin = Twin(from, Vector3D<double>{64.0, 0.0, 0.0}, aim, 0x0F00);
		int const progress = BulletMath::Distance(from.Z - aim.Z, from.Y - aim.Y, from.X - aim.X)
			- BulletMath::Distance(twin.Coord.Z - aim.Z, twin.Coord.Y - aim.Y, twin.Coord.X - aim.X);
		CheckIs("homing, stalled: 2 farther", progress, -2);
		Check("homing, stalled: the sum decayed to 29.5, plus the progress",
			bullet.unknown_120 > 29.49 + progress && bullet.unknown_120 < 29.51 + progress);
		Check("homing, stalled: goes off where the step left it", OnlyBlast(5, 5) && bullet.UnInits == 1
			&& SameCoord(bullet.Location, twin.Coord));
	}
	{
		// A VeryHigh type does not stall out (the same 2 farther).
		// The step is told: 1,017 across after the move is far off for
		// another type (more than 0x300; 288 over three levels, it comes
		// down 18) but not for a VeryHigh one (0x600).
		Scene scene;
		FakeObject target;
		Put(target, Centre(5, 9, 600));
		BulletTypeClass & type = HomingType();
		type.VeryHigh = true;
		Round bullet;
		Ready(bullet, type, Centre(5, 5, 600), Vector3D<double>{64.0, 0.0, 0.0});
		bullet.Speed = 64;
		bullet.Target = &target;
		bullet.Data.Location = Centre(5, 9, 600);
		bullet.unknown_118 = 60;
		bullet.unknown_120 = 30.0;
		Unsorted::CurrentFrame = PhaseZeroFrame(bullet, 300);
		bullet.Update();
		Flags veryHigh;
		veryHigh.VeryHigh = true;
		CoordStruct const from = Centre(5, 5, 600);
		CoordStruct const aim = Centre(5, 9, 600);
		Vector3D<double> const given{64.0, 0.0, 0.0};
		Stepped const twin = Twin(from, given, aim, 0x0F00, veryHigh);
		Stepped const other = Twin(from, given, aim, 0x0F00);
		Check("homing, very high: told to the step", AsTwin(bullet, twin) && !AsTwin(bullet, other)
			&& other.Coord.Z == 600 - 18 && twin.Coord.Z == 600);
		Check("homing, very high: a sum under 60", bullet.unknown_120 < 60.0);
		Check("homing, very high: flies on", bullet.UnInits == 0 && NoBlast());
	}
	{
		// Course locked (Speed 35, under 40 and above 32.5): one more
		// lepton a frame on even frames, none on odd ones; no turn (the
		// target aside, (8, 6)); no progress counted.
		Scene scene;
		FakeObject target;
		Put(target, Centre(8, 6, 300));
		BulletTypeClass & type = HomingType();
		Round bullet;
		Ready(bullet, type, Centre(5, 5, 300), Vector3D<double>{32.0, 0.0, 0.0});
		bullet.Speed = 35;
		bullet.Target = &target;
		bullet.Data.Location = Centre(8, 6, 300);
		Unsorted::CurrentFrame = 400;
		bullet.Update();
		CoordStruct const aim = Centre(8, 6, 300);
		Stepped const first = Twin(Centre(5, 5, 300), Vector3D<double>{33.0, 0.0, 0.0}, aim, 0);
		Check("locked, even frame: 33 given, no turn", AsTwin(bullet, first));
		Check("locked: a turn would show", !SameVelocity(first.Velocity,
			Twin(Centre(5, 5, 300), Vector3D<double>{33.0, 0.0, 0.0}, aim, 0x0F00).Velocity));
		Check("locked: still locked, nothing counted", bullet.CourseLock && bullet.unknown_118 == 0
			&& bullet.unknown_120 == 0.0);
		Unsorted::CurrentFrame = 401;
		bullet.Update();
		Check("locked, odd frame: the speed kept", AsTwin(bullet, Twin(first.Coord, first.Velocity, aim, 0)));
		Check("locked: flies on", bullet.UnInits == 0 && NoBlast());
	}
	{
		// CourseLockDuration 2: the lock lasts two frames, whatever the
		// speed (the target aside, (8, 7)).
		Scene scene;
		FakeObject target;
		Put(target, Centre(8, 7, 300));
		BulletTypeClass & type = HomingType();
		type.CourseLockDuration = 2;
		Round bullet;
		Ready(bullet, type, Centre(5, 5, 300), Vector3D<double>{64.0, 0.0, 0.0});
		bullet.Speed = 64;
		bullet.Target = &target;
		bullet.Data.Location = Centre(8, 7, 300);
		CoordStruct const aim = Centre(8, 7, 300);
		bullet.Update();
		Stepped const first = Twin(Centre(5, 5, 300), Vector3D<double>{64.0, 0.0, 0.0}, aim, 0);
		Check("lock duration: one frame, still locked, no turn", bullet.CourseLock && bullet.CourseLockCounter == 1
			&& AsTwin(bullet, first));
		bullet.Update();
		Check("lock duration: two frames, freed, turned", !bullet.CourseLock && bullet.CourseLockCounter == 2
			&& !SameVelocity(bullet.Velocity, Twin(first.Coord, first.Velocity, aim, 0).Velocity));
	}
	{
		// No target: the aim is the zero position, so the step climbs
		// first (toward 45 degrees by the turn, 15 at the cycle's 0) and
		// moves after; at MissileSafetyAltitude (200 here) or higher it
		// goes off where the step put it.
		Scene scene;
		world->Rules.MissileSafetyAltitude = 200;
		BulletTypeClass & type = HomingType();
		Round bullet;
		Ready(bullet, type, Centre(5, 5, 300), Vector3D<double>{64.0, 0.0, 0.0});
		bullet.Speed = 64;
		Unsorted::CurrentFrame = PhaseZeroFrame(bullet, 300);
		bullet.Update();
		Stepped const twin = Twin(Centre(5, 5, 300), Vector3D<double>{64.0, 0.0, 0.0}, CoordStruct{0, 0, 0}, 0x0F00);
		Check("no target: aimed at zero, climbing", AsTwin(bullet, twin) && twin.Coord.Z > 300);
		Check("no target, safety altitude: goes off where it got to", OnlyBlast(5, 5) && bullet.UnInits == 1);

		// Under it: on it flies.
		Round low;
		Ready(low, type, Centre(5, 5, 100), Vector3D<double>{64.0, 0.0, 0.0});
		low.Speed = 64;
		blasts.clear();
		low.Update();
		Check("no target, under the safety altitude: flies on", low.UnInits == 0 && NoBlast());
	}
}

void TestNuke()
{
	AnimTypeClass ** const savedItems = AnimTypeClass::ArrayItems;
	int const savedCount = AnimTypeClass::ArrayCount;
	static AnimTypeClass * items[1];
	items[0] = nukeball;
	{
		// A NUKE warhead goes off: the nuke flash, a radar event of kind 13
		// at its cell and the NUKEBALL animation, which it waits for.
		Scene scene;
		AnimTypeClass::ArrayItems = items;
		AnimTypeClass::ArrayCount = 1;
		NukeFlash::Status = 0;
		Unsorted::CurrentFrame = 600;
		int const events = RadarEventClass::Array.Count;
		int const anims = AnimClass::Array.Count;
		BulletTypeClass & type = NewType();
		type.Dropping = true;
		Round bullet;
		Ready(bullet, type, Centre(5, 5, 500), Vector3D<double>{16.0, 0.0, 0.0});
		bullet.WH = nuke;
		bullet.Update();
		Check("nuke: the flash fades in now", NukeFlash::Status == 1 && NukeFlash::StartTime == 600);
		Check("nuke: a radar event of kind 13 at its cell", RadarEventClass::Array.Count == events + 1
			&& RadarEventClass::Array.Items[events]->Type == 13
			&& Cell(RadarEventClass::Array.Items[events]->MapCoords, 5, 5));
		Check("nuke: the NUKEBALL animation, flags 0x2600", AnimClass::Array.Count == anims + 1
			&& AnimClass::Array.Items[anims]->Type == nukeball && AnimClass::Array.Items[anims]->AnimFlags == 0x2600);
		Check("nuke: waits for it", AnimClass::Array.Count == anims + 1 && bullet.NextAnim == AnimClass::Array.Items[anims]
			&& bullet.SpawnNextAnim && InList(PointerExpiredNotification::NotifyInvalidAnim.Array, &bullet));
		Check("nuke: not gone off yet", NoBlast() && bullet.UnInits == 0 && bullet.IsAlive);

		bullet.Update();
		Check("nuke, waiting: nothing", SameCoord(bullet.Location, CoordStruct{1424, 1408, 494}) && NoBlast()
			&& bullet.UnInits == 0);

		// The animation gone (it announces itself): the projectile goes off
		// and is removed.
		DropAnims(anims, DestroyedObjects.Count);
		Check("nuke: the animation's end noted", bullet.NextAnim == nullptr);
		bullet.Update();
		Check("nuke, after the animation: goes off and is removed", OnlyBlast(5, 5) && bullet.UnInits == 1
			&& !bullet.SpawnNextAnim && !InList(PointerExpiredNotification::NotifyInvalidAnim.Array, &bullet));
	}
	{
		// Without a NUKEBALL type it goes off at once (after the flash).
		Scene scene;
		AnimTypeClass::ArrayCount = 0;
		NukeFlash::Status = 0;
		int const anims = AnimClass::Array.Count;
		BulletTypeClass & type = NewType();
		type.Dropping = true;
		Round bullet;
		Ready(bullet, type, Centre(5, 5, 500), Vector3D<double>{16.0, 0.0, 0.0});
		bullet.WH = nuke;
		bullet.Update();
		Check("nuke, no NUKEBALL: the flash", NukeFlash::Status == 1);
		Check("nuke, no NUKEBALL: goes off at once", OnlyBlast(5, 5) && bullet.UnInits == 1 && !bullet.SpawnNextAnim
			&& bullet.NextAnim == nullptr && AnimClass::Array.Count == anims);
	}
	{
		// Library Alpha 2 (RockPatch 1.05b): a nuke clone's payload comes
		// down as the nuke's whatever its warhead's name: no flash with
		// ScreenFlash=no, its FirstAnim waited for.
		AnimTypeClass::ArrayItems = savedItems;
		AnimTypeClass::ArrayCount = savedCount;
		AnimTypeClass * const ball = new AnimTypeClass; // kept
		ball->End = 10;
		ball->Rate = 1;
		std::strcpy(ball->ID, "W14VBALL");
		static AnimTypeClass * cloneItems[2];
		cloneItems[0] = nukeball;
		cloneItems[1] = ball;
		SuperWeaponTypeClass clone;
		std::strcpy(clone.ID, "W14VNUKE");
		SuperWeaponTypeClass * supers[1] = {&clone};
		SuperWeaponTypeClass ** const savedSupers = SuperWeaponTypeClass::ArrayItems;
		int const savedSuperCount = SuperWeaponTypeClass::ArrayCount;
		Scene scene;
		AnimTypeClass::ArrayItems = cloneItems;
		AnimTypeClass::ArrayCount = 2;
		SuperWeaponTypeClass::ArrayItems = supers;
		SuperWeaponTypeClass::ArrayCount = 1;
		CCINIClass ini;
		ini.WriteString("W14VNUKE", "Type", "NewNuke");
		ini.WriteString("W14VNUKE", "FirstAnim", "W14VBALL");
		ini.WriteString("W14VNUKE", "ScreenFlash", "no");
		Library::Select(Library::Id::Alpha2);
		Library::Read_Super_Weapon_Type(&clone, &ini);
		NukeFlash::Status = 0;
		int const events = RadarEventClass::Array.Count;
		int const anims = AnimClass::Array.Count;
		BulletTypeClass & type = NewType();
		type.Dropping = true;
		Round bullet;
		Ready(bullet, type, Centre(5, 5, 500), Vector3D<double>{16.0, 0.0, 0.0});
		bullet.WH = disarm;
		Library::Alpha2::Tag_Nuke(&bullet, 0, true);
		bullet.Update();
		Check("alpha2 nuke clone: no flash (ScreenFlash=no)", NukeFlash::Status == 0);
		Check("alpha2 nuke clone: a radar event of kind 13 at its cell", RadarEventClass::Array.Count == events + 1
			&& RadarEventClass::Array.Items[events]->Type == 13
			&& Cell(RadarEventClass::Array.Items[events]->MapCoords, 5, 5));
		Check("alpha2 nuke clone: its FirstAnim, waited for", AnimClass::Array.Count == anims + 1
			&& AnimClass::Array.Items[anims]->Type == ball && bullet.NextAnim == AnimClass::Array.Items[anims]
			&& bullet.SpawnNextAnim && NoBlast() && bullet.UnInits == 0);
		DropAnims(anims, DestroyedObjects.Count);
		bullet.Update();
		Check("alpha2 nuke clone, after the animation: goes off", OnlyBlast(5, 5) && bullet.UnInits == 1);

		// Without the library the same projectile goes off at once (its
		// warhead is not NUKE).
		Library::Clear();
		Round other;
		Ready(other, type, Centre(5, 5, 500), Vector3D<double>{16.0, 0.0, 0.0});
		other.WH = disarm;
		Library::Alpha2::Tag_Nuke(&other, 0, true);
		int const later = AnimClass::Array.Count;
		other.Update();
		Check("nuke clone payload without the library: goes off at once", other.UnInits == 1
			&& AnimClass::Array.Count == later && NukeFlash::Status == 0);
		Library::Alpha2::Untag_Nuke(&other);
		SuperWeaponTypeClass::ArrayItems = savedSupers;
		SuperWeaponTypeClass::ArrayCount = savedSuperCount;
	}
	AnimTypeClass::ArrayItems = savedItems;
	AnimTypeClass::ArrayCount = savedCount;
	NukeFlash::Status = 0;
}

// Every cell from 1 to 14 has its own site.
void Sites()
{
	for (int y = 1; y < World::Side - 1; ++y) {
		for (int x = 1; x < World::Side - 1; ++x) {
			RadSiteClass & site = sites[y * World::Side + x];
			site.BaseCell = CellStruct{static_cast<short>(x), static_cast<short>(y)};
			site.SetSpread(0);
			Empty(site);
			world->At(x, y).RadSite = &site;
		}
	}
}

} // namespace

int main()
{
	static World theWorld;
	world = &theWorld;
	LightSourceClass::LightingEnabled = false;
	Platform_ClearComClasses(); // no bullet can be made
	disarm = new WarheadTypeClass;
	disarm->BombDisarm = true;
	nuke = new WarheadTypeClass;
	nuke->BombDisarm = true;
	std::strcpy(nuke->ID, "NUKE");
	WarheadTypeClass * const spread = new WarheadTypeClass;
	spread->CellSpread = 1.0;
	rays = new WeaponTypeClass;
	rays->RadLevel = 9;
	rays->Warhead = spread;
	tank = new UnitTypeClass("W14VTANK");
	jumper = new UnitTypeClass("W14VJUMP");
	jumper->JumpJet = true;
	trail = new AnimTypeClass;
	trail->End = 10;
	trail->Rate = 1;
	nukeball = new AnimTypeClass;
	nukeball->End = 10;
	nukeball->Rate = 1;
	std::strcpy(nukeball->ID, "NUKEBALL");
	sites = new RadSiteClass[World::Side * World::Side];
	Sites();
	theWorld.Rules.RadDurationMultiple = 1;
	// The site divides its duration by both delays and the intensity by
	// the light steps (a divide fault at 0 in the executable): a level
	// delay longer than any site's duration (no level steps, as at 0 under
	// RadSiteZeroDelay) and a light delay of one frame.
	theWorld.Rules.RadLevelDelay = 1000;
	theWorld.Rules.RadLightDelay = 1;
	TestDeadAndWaiting();
	TestCruise();
	TestGround();
	TestBridgeAndWall();
	TestTargetCell();
	TestApproach();
	TestEdgeAndSlow();
	TestVertical();
	TestHoming();
	TestNuke();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
