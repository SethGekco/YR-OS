// VERIFIES 0x4690B0
// VERIFIES 0x46ADE0
// VERIFIES 0x46B310
// VERIFIES 0x46A310
// The projectile goes off (wave 14a, vehicle range): Detonate, the
// radiation it leaves (ApplyRadiationToCell (?)), the nuke it makes
// (NukeMaker) and its shrapnel (Shrapnel), on the wave 10a world.
//
// Expected values by hand from the disassembly (the x87 runs chopped: 0.6
// and 0.8 stored as floats are 0.59999996 and 0.79999995). The sines and
// cosines of the fixed pitches (the doubles 0x3FF921C90FE8FBDA,
// 0x4012D9891049EE22, 0x3FE921648732995C) are the game's tables', so the
// test asks those converted callees (Math::sin, Math::cos) and checks the
// products by hand; the table square root (Math::sqrt) is a float, so a
// length is checked to a millionth. The
// bullets the code under test makes come from a COM class the test
// registers for BulletClass: recorders whose MoveTo (slot 124) notes where
// and how they are sent off. TechnoClass::ImbueLocomotor (0x710000) and
// RadSiteClass::Add (0x65B530) are converted (wave 14b) and checked by
// their effect on the target and the site.
// The air strike's two (0x41D7E0, 0x41D830) are converted (wave 14b) and
// checked by their effect. The bullet does no damage
// (Health 0) except where the explosion is tested, so MapClass::DamageArea
// answers Missed at once and no explosion is chosen.
#include "w12n_common.h"

#include "airstrike/airstrikeclass.h"
#include "bomb/bombclass.h"
#include "bomb/bomblistclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/alpha2.h"
#include "library/library.h"
#include "lighting/lightsourceclass.h"
#include "platform/com.h"
#include "radsite/radsiteclass.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "super/superweapontypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

ClassID const BulletClassId{0x0E272DC9, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};

// A bullet the code under test makes: its launch is recorded.
struct Shot : TypedFakeBullet
{
	bool MoveTo(CoordStruct const & where, Vector3D<double> const & velocity) override
	{
		++Moves;
		From = where;
		Flight = velocity;
		return true;
	}
	int Moves = 0;
	CoordStruct From{};
	Vector3D<double> Flight{0.0, 0.0, 0.0};
};

std::vector<Shot *> shots;

long MakeShot(ClassID const &, void ** out)
{
	Shot * const shot = new Shot;
	shots.push_back(shot);
	*out = static_cast<BulletClass *>(shot);
	return 0;
}

void DropShots()
{
	for (Shot * shot : shots) {
		delete shot;
	}
	shots.clear();
}

// The types and houses stay for the whole run.
BulletTypeClass * shell = nullptr;
WarheadTypeClass * plain = nullptr;
WeaponTypeClass * gun = nullptr;     // the bullet's weapon: no radiation
BulletTypeClass * gunShell = nullptr; // its projectile: DetonationAltitude 1200
HouseClass * friendly = nullptr;
HouseClass * hostile = nullptr;

// The pitches: the nuke's (about pi / 2), the bomblets' (about 3 pi / 2)
// and the shrapnel's (about pi / 4).
double const NukePitch = std::bit_cast<double>(std::uint64_t{0x3FF921C90FE8FBDA});
double const AirburstPitch = std::bit_cast<double>(std::uint64_t{0x4012D9891049EE22});
double const ShrapnelPitch = std::bit_cast<double>(std::uint64_t{0x3FE921648732995C});

bool SameCoord(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

bool Near(double got, double expected, double tolerance)
{
	return std::fabs(got - expected) <= tolerance;
}

double Length(Vector3D<double> const & v)
{
	return std::sqrt(v.X * v.X + v.Y * v.Y + v.Z * v.Z);
}

// A harmless bullet of the plain type at `where`, alive, on the map.
void Ready(TypedFakeBullet & bullet, CoordStruct const & where)
{
	Place(bullet, where);
	bullet.Height = where.Z;
	bullet.Health = 0;
	bullet.Type = shell;
	bullet.WH = plain;
	bullet.WeaponType = gun;
}

// A techno of `house` at `where`, on the map.
void Stand(FakeTechno & techno, HouseClass * house, CoordStruct const & where)
{
	Place(techno, where);
	techno.Owner = house;
}

void TestShake()
{
	world->Reset();
	WarheadTypeClass & warhead = *new WarheadTypeClass;
	TypedFakeBullet bullet;
	Ready(bullet, Centre(5, 5));
	bullet.WH = &warhead;
	warhead.ShakeXlo = 2;
	warhead.ShakeXhi = 6;
	Randomizer expected = Randomizer::Global;
	expected.RandomRanged(2, 6);
	bullet.Detonate(bullet.Location);
	CheckIs("shake X: one draw from the global generator", Randomizer::Global.Random(), expected.Random());
	warhead.ShakeYlo = 1;
	warhead.ShakeYhi = 3;
	expected = Randomizer::Global;
	expected.RandomRanged(2, 6);
	expected.RandomRanged(1, 3);
	bullet.Detonate(bullet.Location);
	CheckIs("shake X and Y: two draws", Randomizer::Global.Random(), expected.Random());
	warhead.ShakeXlo = warhead.ShakeXhi = 0;
	expected = Randomizer::Global;
	expected.RandomRanged(1, 3);
	bullet.Detonate(bullet.Location);
	CheckIs("shake Y alone: one draw", Randomizer::Global.Random(), expected.Random());
	warhead.ShakeYlo = warhead.ShakeYhi = 0;
	expected = Randomizer::Global;
	bullet.Detonate(bullet.Location);
	CheckIs("no shake: no draw", Randomizer::Global.Random(), expected.Random());
}

void TestRadiation()
{
	world->Reset();
	int const sites = RadSiteClass::Array.Count;
	// RadSiteClass::Add (0x65B530) is converted (wave 14b) and real: the
	// level left (RadLevel * RadTimeLeft / RadDuration, chopped) plus the
	// amount, the duration RadDurationMultiple times that.
	world->Rules.RadDurationMultiple = 10;
	world->Rules.RadLevelDelay = 90;
	world->Rules.RadLightDelay = 60;
	BulletClass::ApplyRadiationToCell(CellStruct{6, 6}, 2, 40);
	CheckIs("new site: one more", RadSiteClass::Array.Count, sites + 1);
	RadSiteClass * const site = RadSiteClass::Array.Count == sites + 1 ? RadSiteClass::Array.Items[sites] : nullptr;
	Check("new site: on the cell", site != nullptr && world->At(6, 6).RadSite == site);
	Check("new site: base (6, 6), spread 2, level 40, lit", site != nullptr && site->BaseCell.X == 6
		&& site->BaseCell.Y == 6 && site->Spread == 2 && site->RadLevel == 40 && site->LightSource != nullptr);
	Check("new site: its duration", site != nullptr && site->RadDuration == 400 && site->RadTimeLeft == 400);
	BulletClass::ApplyRadiationToCell(CellStruct{6, 6}, 5, 25);
	Check("a site there: 25 more on it, nothing new", site != nullptr && site->RadLevel == 65
		&& site->RadDuration == 650 && site->RadTimeLeft == 650 && site->Spread == 2
		&& RadSiteClass::Array.Count == sites + 1);

	// Through Detonate: the cell of the coordinates given (not of the
	// bullet), the weapon's warhead's CellSpread truncated, its RadLevel.
	WarheadTypeClass & spread = *new WarheadTypeClass;
	spread.CellSpread = 2.9;
	WeaponTypeClass & glow = *new WeaponTypeClass;
	glow.RadLevel = 33;
	glow.Warhead = &spread;
	TypedFakeBullet bullet;
	Ready(bullet, Centre(5, 5));
	bullet.WeaponType = &glow;
	bullet.Detonate(Centre(8, 6));
	CheckIs("detonate: a new site", RadSiteClass::Array.Count, sites + 2);
	RadSiteClass * const second = RadSiteClass::Array.Items[RadSiteClass::Array.Count - 1];
	Check("detonate: at (8, 6), spread 2, level 33", world->At(8, 6).RadSite == second && second->BaseCell.X == 8
		&& second->BaseCell.Y == 6 && second->Spread == 2 && second->RadLevel == 33);
	bullet.Detonate(Centre(6, 6, 300));
	Check("detonate: more on the site there", site != nullptr && site->RadLevel == 98 && site->RadDuration == 980);
	glow.RadLevel = 0;
	bullet.Detonate(Centre(6, 6));
	Check("detonate: RadLevel 0, none", site != nullptr && site->RadLevel == 98 && RadSiteClass::Array.Count == sites + 2);
	bullet.WeaponType = nullptr;
	bullet.Detonate(Centre(6, 6));
	Check("detonate: no weapon, none", site != nullptr && site->RadLevel == 98 && RadSiteClass::Array.Count == sites + 2);
	world->Rules.RadDurationMultiple = 0;
	world->Rules.RadLevelDelay = 0;
	world->Rules.RadLightDelay = 0;
	world->At(6, 6).RadSite = nullptr;
	world->At(8, 6).RadSite = nullptr;
}

void TestBombs()
{
	world->Reset();
	WarheadTypeClass & disarm = *new WarheadTypeClass;
	disarm.BombDisarm = true;
	WarheadTypeClass & ivan = *new WarheadTypeClass;
	ivan.IvanBomb = true;
	FakeTechno planter(AbstractType::Infantry);
	Stand(planter, friendly, Centre(4, 4));
	FakeTechno victim(AbstractType::Unit);
	Stand(victim, hostile, Centre(6, 6));
	TypedFakeBullet bullet;
	Ready(bullet, Centre(6, 6));
	bullet.Owner = &planter;
	bullet.Target = &victim;

	// IvanBomb: the bomb list plants on a techno target.
	bullet.WH = &ivan;
	Unsorted::CurrentFrame = 500;
	BombListClass & list = BombListClass::Instance;
	int const bombs = list.Bombs.Count;
	bullet.Detonate(bullet.Location);
	BombClass * const bomb = victim.AttachedBomb;
	Check("ivan: one bomb planted on the target", list.Bombs.Count == bombs + 1 && bomb != nullptr
		&& list.Bombs.Items[bombs] == bomb);
	Check("ivan: the planter's, now, the rules' delay", bomb != nullptr && bomb->Owner == &planter
		&& bomb->OwnerHouse == friendly && bomb->Target == &victim && bomb->PlantingFrame == 500
		&& bomb->DetonationFrame == 500 + world->Rules.IvanTimedDelay);
	FakeObject thing;
	Place(thing, Centre(6, 6));
	bullet.Target = &thing;
	bullet.Detonate(bullet.Location);
	Check("ivan: not a techno, nothing planted", list.Bombs.Count == bombs + 1 && thing.AttachedBomb == nullptr);

	// BombDisarm: the target's bomb is disarmed.
	bullet.WH = &disarm;
	bullet.Target = &victim;
	bullet.Detonate(bullet.Location);
	Check("disarm: the bomb harmless and off the target", bomb != nullptr && bomb->Harmless
		&& bomb->Target == nullptr && bomb->Owner == nullptr && victim.AttachedBomb == nullptr);
	bullet.Detonate(bullet.Location);
	bullet.Target = nullptr;
	bullet.Detonate(bullet.Location);
	Check("disarm: no bomb or no target, nothing", victim.AttachedBomb == nullptr);
	list.Bombs.Count = bombs;
	delete bomb;
}

void TestDisguise()
{
	world->Reset();
	WarheadTypeClass & mirage = *new WarheadTypeClass;
	mirage.MakesDisguise = true;
	FakeTechno spy(AbstractType::Infantry);
	Stand(spy, friendly, Centre(4, 4));
	FakeObject tree;
	Place(tree, Centre(6, 6));
	TypedFakeBullet bullet;
	Ready(bullet, Centre(6, 6));
	bullet.WH = &mirage;
	bullet.Target = &tree;
	Unsorted::CurrentFrame = 640;
	bullet.Detonate(bullet.Location);
	Check("disguise: no firer, nothing", !spy.Disguised && spy.RadarFlashes == 0);
	bullet.Owner = &spy;
	bullet.Detonate(bullet.Location);
	Check("disguise: the firer disguised now, its radar flash", spy.Disguised && spy.DisguiseCreationFrame == 640
		&& spy.RadarFlashes == 1);
}

// The firer's air strike, with the converted CanStrike (0x41D7E0) and
// StartMission (0x41D830, wave 14b): a flight on its way is turned to a
// new target (ResetTarget marks a building) and the same target again is
// refused.
void TestAirstrike()
{
	world->Reset();
	WarheadTypeClass & call = *new WarheadTypeClass;
	call.Airstrike = true;
	FakeTechno spotter(AbstractType::Infantry);
	Stand(spotter, friendly, Centre(4, 4));
	FakeTechno victim(AbstractType::Building);
	Stand(victim, hostile, Centre(6, 6));
	FakeObject thing;
	Place(thing, Centre(6, 6));
	TypedFakeBullet bullet;
	Ready(bullet, Centre(6, 6));
	bullet.WH = &call;
	bullet.Owner = &spotter;
	bullet.Target = &victim;

	AirstrikeClass * const strike = new AirstrikeClass();
	strike->Owner = &spotter;
	strike->IsOnMission = true;
	bullet.Detonate(bullet.Location);
	Check("air strike: the firer has none, nothing", strike->Target == nullptr && victim.Airstrike == nullptr
		&& victim.Marks == 0);
	spotter.Airstrike = strike;
	bullet.Detonate(bullet.Location);
	Check("air strike: on its way, turned to the target, the building marked", strike->Target == &victim
		&& victim.Airstrike == strike && victim.Marks == 1);
	victim.Airstrike = nullptr;
	bullet.Detonate(bullet.Location);
	Check("air strike: the same target, refused", strike->Target == &victim && victim.Airstrike == nullptr
		&& victim.Marks == 1);
	strike->Target = nullptr;
	bullet.Target = &thing;
	bullet.Detonate(bullet.Location);
	Check("air strike: not a techno, nothing asked", strike->Target == nullptr && victim.Marks == 1);
	// LIBRARY Delta6 (Phobos 0.5's fix): AirstrikeTargets= (buildings)
	// asked at the detonation too: a vehicle is not struck.
	FakeTechno tank(AbstractType::Unit);
	Stand(tank, hostile, Centre(6, 6));
	bullet.Target = &tank;
	strike->IsOnMission = false;
	Library::Clear();
	Library::Select(Library::Id::Delta6);
	bullet.Detonate(bullet.Location);
	Check("delta6, air strike: a vehicle, not struck", strike->Target == nullptr && !strike->IsOnMission);
	Library::Clear();
	Library::Select(Library::Id::Delta5);
	strike->IsOnMission = true;
	bullet.Detonate(bullet.Location);
	Check("delta5, air strike: a vehicle, struck (gamemd's)", strike->Target == &tank);
	Library::Clear();
	strike->Target = nullptr;
	spotter.Airstrike = nullptr;
	delete strike;
}

void TestRocker()
{
	world->Reset();
	WarheadTypeClass & rocker = *new WarheadTypeClass;
	rocker.DirectRocker = true;
	world->Rules.DirectRockingCoefficient = 2.0f;
	FakeTechno firer(AbstractType::Unit);
	FakeTechno victim(AbstractType::Unit);
	CoordStruct const at{6 * 256 + 128, 6 * 256 + 128, 40};
	Stand(victim, hostile, at);
	TypedFakeBullet bullet;
	Ready(bullet, at);
	bullet.WH = &rocker;
	bullet.Target = &victim;
	bullet.Health = 100;
	bullet.DamageMultiplier = 0x100; // one (Construct sets it)

	bullet.Detonate(bullet.Location);
	Check("rocker: no firer, nothing", victim.Rocks == 0);

	// 1000 east: ten leptons east of the victim, 100 x 2.0 / 100.
	Stand(firer, friendly, CoordStruct{at.X + 1000, at.Y, at.Z});
	bullet.Owner = &firer;
	bullet.Detonate(bullet.Location);
	Check("rocker: rocked once from 10 toward the firer, force 2", victim.Rocks == 1
		&& SameCoord(victim.LastRockFrom, CoordStruct{at.X + 10, at.Y, at.Z}) && victim.LastRockForce == 2.0f
		&& victim.LastRockUnknown);
	Check("rocker: the two linked", victim.DirectRockerLinkedUnit == reinterpret_cast<FootClass *>(&firer)
		&& firer.DirectRockerLinkedUnit == reinterpret_cast<FootClass *>(&victim));

	// (300, 400) away, 500 (the table's square root is exact here): the
	// unit vector stored as floats toward zero (0.59999996, 0.79999995),
	// ten times, truncated: (5, 7).
	firer.Location = CoordStruct{at.X + 300, at.Y + 400, at.Z};
	bullet.Health = 300; // 6.0, at most 4
	bullet.Detonate(bullet.Location);
	Check("rocker: (5, 7) toward the firer, force at most 4", victim.Rocks == 2
		&& SameCoord(victim.LastRockFrom, CoordStruct{at.X + 5, at.Y + 7, at.Z}) && victim.LastRockForce == 4.0f);
	firer.Location = CoordStruct{at.X - 300, at.Y - 400, at.Z};
	bullet.Health = 50;
	bullet.DamageMultiplier = 0x80; // half: 25 x 2.0 / 100
	bullet.Detonate(bullet.Location);
	Check("rocker: (-5, -7) truncated toward zero, the damage scaled", victim.Rocks == 3
		&& SameCoord(victim.LastRockFrom, CoordStruct{at.X - 5, at.Y - 7, at.Z}) && victim.LastRockForce == 0.5f);
	victim.Kind = AbstractType::Infantry;
	bullet.Detonate(bullet.Location);
	Check("rocker: not a unit, nothing", victim.Rocks == 3);
	victim.DirectRockerLinkedUnit = nullptr;
	firer.DirectRockerLinkedUnit = nullptr;
	world->Rules.DirectRockingCoefficient = 1.0f;
}

void TestLocomotor()
{
	world->Reset();
	WarheadTypeClass & magnet = *new WarheadTypeClass;
	magnet.IsLocomotor = true;
	magnet.Locomotor = ClassID{0x4A582746, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	UnitTypeClass & big = *new UnitTypeClass;
	static_cast<TechnoTypeClass &>(big).Size = 3.0; // the field (UnitTypeClass::Size() is slot 13)
	FakeTechno magnetron(AbstractType::Unit);
	Stand(magnetron, friendly, Centre(3, 3));
	FakeFoot plane(AbstractType::Aircraft);
	Place(plane, Centre(6, 6));
	plane.Owner = hostile;
	plane.TypePtr = &big;
	TypedFakeBullet bullet;
	Ready(bullet, Centre(6, 6));
	bullet.WH = &magnet;
	bullet.Owner = &magnetron;
	bullet.Target = &plane;

	// TechnoClass::ImbueLocomotor (0x710000) is real (wave 14b): with no
	// COM class registered for the warhead's locomotor it does its first
	// half only, which freezes the target (+0x6B6); a frozen target is
	// the sign it was taken. Its locomotor keeps it on the ground layer
	// (FootClass::InWhichLayer asks it).
	struct GroundMotor : FakeLocomotion
	{
		Layer OPENYR_SYSTEM_CALL In_Which_Layer() override { return Layer::Ground; }
	};
	GroundMotor * const motor = new GroundMotor;
	motor->RefCount = 1; // the plane's reference
	plane.Locomotor = motor;
	auto taken = [&]() {
		plane.FrozenStill = false;
		bullet.Detonate(bullet.Location);
		return plane.FrozenStill;
	};
	plane.Health = 100;
	Check("locomotor: an aircraft larger than its Size, taken", taken());
	plane.Health = 3;
	Check("locomotor: health not above the Size, not taken", !taken());
	plane.Health = 100;
	magnetron.LocomotorSource = reinterpret_cast<FootClass *>(&plane);
	Check("locomotor: the firer held itself, nothing", !taken());
	magnetron.LocomotorSource = nullptr;
	plane.IsAttackedByLocomotor = true;
	Check("locomotor: a target held already, not taken", !taken());
	plane.IsAttackedByLocomotor = false;
	plane.Kind = AbstractType::Infantry;
	Check("locomotor: infantry, not taken", !taken());
	plane.Kind = AbstractType::Aircraft;
	Check("locomotor: once more, taken", taken());
}

void TestNukeMaker()
{
	world->Reset();
	Platform_RegisterComClass(BulletClassId, MakeShot);
	WarheadTypeClass & maker = *new WarheadTypeClass;
	maker.NukeMaker = true;
	FakeTechno silo(AbstractType::Building);
	Stand(silo, friendly, Centre(2, 2));
	FakeObject ground;
	Place(ground, CoordStruct{9 * 256 + 10, 4 * 256 + 250, 0});
	TypedFakeBullet bullet;
	Ready(bullet, Centre(5, 5, 900));
	bullet.WH = &maker;
	bullet.Owner = &silo;
	bullet.Target = &ground;

	if constexpr (Fixes::Enabled) {
		// No NukePayload weapon: the executable reads the word before the
		// weapon array (not run in the default build); FIX
		// BulletNukeNoPayload makes nothing.
		bullet.Detonate(bullet.Location);
		Check("nuke: no NukePayload weapon, nothing made (fixed)", shots.empty());
	}

	WarheadTypeClass & blast = *new WarheadTypeClass;
	BulletTypeClass & payloadShell = *new BulletTypeClass;
	payloadShell.DetonationAltitude = 7;
	WeaponTypeClass & payload = *new WeaponTypeClass("NukePayload");
	payload.Projectile = &payloadShell;
	payload.Damage = 1000;
	payload.Warhead = &blast;
	payload.Speed = 33;
	bullet.Detonate(bullet.Location);
	CheckIs("nuke: one bullet", static_cast<long long>(shots.size()), 1);
	if (shots.size() == 1) {
		Shot const & nuke = *shots[0];
		Check("nuke: the payload's, at the target, bright", nuke.Type == &payloadShell && nuke.Target == &ground
			&& nuke.Owner == &silo && nuke.Health == 1000 && nuke.WH == &blast && nuke.Speed == 33 && nuke.Bright);
		Check("nuke: taken off the map, its weapon the payload", nuke.Limbos == 1 && nuke.WeaponType == &payload);
		// Over the centre of (9, 4), this bullet's weapon's altitude.
		Check("nuke: sent off once over the target's cell at 1200", nuke.Moves == 1
			&& SameCoord(nuke.From, CoordStruct{9 * 256 + 128, 4 * 256 + 128, 1200}));
		// cos p cos p, cos p sin p and sin p, times -1.0.
		double const c = Math::cos(NukePitch);
		double const n = Math::sin(NukePitch);
		Check("nuke: falling straight", Near(nuke.Flight.X, -(c * c), std::fabs(c * c) * 1e-12)
			&& Near(nuke.Flight.Y, -(c * n), std::fabs(c * n) * 1e-12) && Near(nuke.Flight.Z, -n, 1e-15)
			&& nuke.Flight.Z < -0.999);
	}
	DropShots();

	// Library Alpha 2 (RockPatch 1.05b): a nuke clone's missile turns over
	// into the clone's Payload with the clone's Warhead, kept with the
	// clone; the height is the missile's own projectile's.
	{
		SuperWeaponTypeClass clone;
		std::strcpy(clone.ID, "W14VNUKE");
		SuperWeaponTypeClass ** const savedSupers = SuperWeaponTypeClass::ArrayItems;
		int const savedSuperCount = SuperWeaponTypeClass::ArrayCount;
		SuperWeaponTypeClass * supers[1] = {&clone};
		WeaponTypeClass & own = *new WeaponTypeClass("W14VPAY");
		BulletTypeClass & ownShell = *new BulletTypeClass;
		own.Projectile = &ownShell;
		own.Damage = 500;
		own.Warhead = &blast;
		own.Speed = 20;
		WarheadTypeClass * const ownHead = WarheadTypeClass::FindOrAllocate("W14VWH");
		SuperWeaponTypeClass::ArrayItems = supers;
		SuperWeaponTypeClass::ArrayCount = 1;
		CCINIClass ini;
		ini.WriteString("W14VNUKE", "Type", "NewNuke");
		ini.WriteString("W14VNUKE", "Payload", "W14VPAY");
		ini.WriteString("W14VNUKE", "Warhead", "W14VWH");
		Library::Select(Library::Id::Alpha2);
		Library::Read_Super_Weapon_Type(&clone, &ini);
		Library::Alpha2::Tag_Nuke(&bullet, 0, false);
		int const altitude = shell->DetonationAltitude;
		shell->DetonationAltitude = 300;
		bullet.Detonate(bullet.Location);
		CheckIs("alpha2 nuke clone: one bullet", static_cast<long long>(shots.size()), 1);
		if (shots.size() == 1) {
			Shot const & payload = *shots[0];
			Check("alpha2 nuke clone: its Payload with its Warhead", payload.Type == &ownShell && payload.Health == 500
				&& payload.WH == ownHead && payload.Speed == 20 && payload.WeaponType == &own && payload.Owner == &silo);
			Check("alpha2 nuke clone: over the target's cell at the missile's own altitude", payload.Moves == 1
				&& SameCoord(payload.From, CoordStruct{9 * 256 + 128, 4 * 256 + 128, 300}));
			Check("alpha2 nuke clone: the payload kept with the clone", Library::Alpha2::Nuke_Payload_Of(&payload) == 0
				&& Library::Alpha2::Nuke_Up_Of(&payload) == -1);
		}
		DropShots();
		// No Payload: NukePayload, with the clone's Warhead.
		Library::Clear();
		Library::Select(Library::Id::Alpha2);
		CCINIClass bare;
		bare.WriteString("W14VNUKE", "Type", "NewNuke");
		bare.WriteString("W14VNUKE", "Warhead", "W14VWH");
		Library::Read_Super_Weapon_Type(&clone, &bare);
		Library::Alpha2::Tag_Nuke(&bullet, 0, false);
		bullet.Detonate(bullet.Location);
		Check("alpha2 nuke clone, no Payload: NukePayload with its Warhead", shots.size() == 1
			&& shots[0]->WeaponType == &payload && shots[0]->Health == 1000 && shots[0]->WH == ownHead);
		DropShots();
		Library::Clear();
		Library::Alpha2::Untag_Nuke(&bullet);
		shell->DetonationAltitude = altitude;
		SuperWeaponTypeClass::ArrayItems = savedSupers;
		SuperWeaponTypeClass::ArrayCount = savedSuperCount;
	}
	Platform_ClearComClasses();
}

// The shrapnel's parts.
BulletTypeClass * shardShell = nullptr;   // the type with the ShrapnelWeapon
BulletTypeClass * shardBullet = nullptr;  // the shards' projectile
WarheadTypeClass * shardHead = nullptr;
WeaponTypeClass * shards = nullptr;

Shot const * ShotAt(AbstractClass const * target)
{
	for (Shot const * shot : shots) {
		if (shot->Target == target) {
			return shot;
		}
	}
	return nullptr;
}

// The flight's length changed for Math::sqrt's chopped narrowing
// (2e6d666). A shard at an enemy is tilted first: (100 cos p, 0, 100 sin p)
// with the table's cos = sin = 0x1.6a09e6p-1, whose squares sum to
// 9999.9996577145812; sqrt now chops that to the float under 10000
// (0x1.387ffep+13) instead of rounding it up to 10000.0f, so the length it
// is divided by is 99.9949951171875, not 100, and the shard flies
// 40 / 99.995 * 100 (cos p, sin p): each part 0x1.c4922beecd8a1p+4, the
// length 40.002001368720315 (it was 40 to a millionth). A shard at a
// random cell is made 40 long and then tilted, two lookups each now up to
// one table step (2^-14 of the value) low, so its length is 40 within
// 2^-13 of it (39.99922 and 40.00178 here).
double const EnemyShardPart = 0x1.c4922beecd8a1p+4;
double const EnemyShardLength = 40.002001368720315;
double const CellShardSlack = 40.0 / 8192.0;

bool Shard(Shot const * shot, BulletClass const & from, double length = EnemyShardLength, double slack = 1e-9)
{
	return shot != nullptr && shot->Type == shardBullet && shot->Owner == from.Owner && shot->Health == 15
		&& shot->WH == shardHead && shot->Speed == 40 && !shot->Bright && shot->Moves == 1
		&& SameCoord(shot->From, from.Location) && Near(Length(shot->Flight), length, slack);
}

// The random cells of `count` shots from the scenario's generator as it
// is now: X then Y, each -2 .. 2 around (5, 5).
std::vector<CellStruct> RandomCells(int count)
{
	Randomizer copy = ScenarioClass::Instance->Random;
	std::vector<CellStruct> cells;
	for (int i = 0; i < count; ++i) {
		int const x = 5 + copy.RandomRanged(-2, 2);
		int const y = 5 + copy.RandomRanged(-2, 2);
		cells.push_back(CellStruct{static_cast<short>(x), static_cast<short>(y)});
	}
	return cells;
}

void TestShrapnel()
{
	world->Reset();
	Platform_RegisterComClass(BulletClassId, MakeShot);
	FakeTechno gunner(AbstractType::Unit);
	Stand(gunner, friendly, Centre(2, 2));
	FakeObject victim;
	Place(victim, Centre(5, 5));
	FakeTechno east(AbstractType::Unit);
	Stand(east, hostile, Centre(6, 5));
	FakeTechno south(AbstractType::Unit);
	Stand(south, hostile, Centre(5, 6));
	FakeTechno ally(AbstractType::Unit);
	Stand(ally, friendly, Centre(4, 5));
	FakeTechno farther(AbstractType::Unit);
	Stand(farther, hostile, Centre(7, 5));
	world->At(5, 5).FirstObject = &victim;
	world->At(6, 5).FirstObject = &east;
	world->At(5, 6).FirstObject = &south;
	world->At(4, 5).FirstObject = &ally;
	world->At(7, 5).FirstObject = &farther;
	TypedFakeBullet bullet;
	Ready(bullet, Centre(5, 5));
	bullet.Type = shardShell;
	bullet.Owner = &gunner;

	// One: the first enemy of the first ring in the table's order ((1, 0)
	// comes before (0, 1); the ally at (-1, 0) is passed over).
	shardShell->ShrapnelCount = 1;
	bullet.Shrapnel();
	CheckIs("one: one shard", static_cast<long long>(shots.size()), 1);
	Check("one: at the enemy east", Shard(ShotAt(&east), bullet));
	if (Shot const * const shot = ShotAt(&east)) {
		// East: X to Z as the pitch's cosine to its sine, Y nothing.
		double const c = Math::cos(ShrapnelPitch);
		double const n = Math::sin(ShrapnelPitch);
		Check("one: toward it, pitched up", shot->Flight.X > 28.0 && Near(shot->Flight.X * n, shot->Flight.Z * c, 1e-9)
			&& std::fabs(shot->Flight.Y) < 1e-9);
		Check("one: 40 / 99.995 * 100 (cos p, sin p)", shot->Flight.X == EnemyShardPart && shot->Flight.Z == EnemyShardPart);
	}
	DropShots();

	// Two: both enemies of the ring, no random ones.
	shardShell->ShrapnelCount = 2;
	bullet.Shrapnel();
	Check("two: both enemies", shots.size() == 2 && Shard(ShotAt(&east), bullet) && Shard(ShotAt(&south), bullet));
	if (Shot const * const shot = ShotAt(&south)) {
		double const c = Math::cos(ShrapnelPitch);
		double const n = Math::sin(ShrapnelPitch);
		Check("two: south is +Y", shot->Flight.Y > 28.0 && Near(shot->Flight.Y * n, shot->Flight.Z * c, 1e-9)
			&& std::fabs(shot->Flight.X) < 1e-9);
	}
	DropShots();

	// Zero (quirk): every enemy in range, nothing at random.
	shardShell->ShrapnelCount = 0;
	Randomizer before = ScenarioClass::Instance->Random;
	bullet.Shrapnel();
	Check("zero: every enemy in range", shots.size() == 2 && ShotAt(&east) != nullptr && ShotAt(&south) != nullptr);
	CheckIs("zero: no random cells", ScenarioClass::Instance->Random.Random(), before.Random());
	DropShots();
	shards->Range = 512;
	bullet.Shrapnel();
	Check("zero, two rings: the one two cells east too", shots.size() == 3 && Shard(ShotAt(&farther), bullet));
	DropShots();
	shards->Range = 256;

	// Four: the two enemies, then two random cells.
	shardShell->ShrapnelCount = 4;
	std::vector<CellStruct> cells = RandomCells(2);
	bullet.Shrapnel();
	CheckIs("four: four shards", static_cast<long long>(shots.size()), 4);
	if (shots.size() == 4) {
		Check("four: the enemies first", ShotAt(&east) == shots[0] && ShotAt(&south) == shots[1]);
		for (int i = 0; i < 2; ++i) {
			CellClass * const cell = &world->At(cells[static_cast<std::size_t>(i)].X, cells[static_cast<std::size_t>(i)].Y);
			Check("four: the rest at the random cells, pitched up", shots[static_cast<std::size_t>(i) + 2]->Target == cell
				&& Shard(shots[static_cast<std::size_t>(i) + 2], bullet, 40.0, CellShardSlack)
				&& Near(shots[static_cast<std::size_t>(i) + 2]->Flight.Z, 40 * Math::sin(ShrapnelPitch), CellShardSlack));
		}
	}
	DropShots();

	// Negative: its opposite less the cells to the firer (two: 512 away).
	Stand(gunner, friendly, Centre(3, 5));
	shardShell->ShrapnelCount = -5;
	cells = RandomCells(1);
	bullet.Shrapnel();
	Check("-5, two cells off: three, one at random", shots.size() == 3 && shots[2]->Target
		== &world->At(cells[0].X, cells[0].Y));
	DropShots();
	shardShell->ShrapnelCount = -2;
	bullet.Shrapnel();
	Check("-2, two cells off: none", shots.empty());
	bullet.Owner = nullptr;
	cells = RandomCells(3);
	bullet.Shrapnel();
	Check("negative without a firer: three, all at random", shots.size() == 3
		&& shots[0]->Target == &world->At(cells[0].X, cells[0].Y) && shots[1]->Target == &world->At(cells[1].X, cells[1].Y)
		&& shots[2]->Target == &world->At(cells[2].X, cells[2].Y) && shots[0]->Owner == nullptr);
	DropShots();
	bullet.Owner = &gunner;

	// Library Delta 6 (Phobos 0.5) Shrapnel.IgnoreHitBuildings=: a building
	// on both cells of the ring draws one shard, not one a cell.
	{
		FakeTechno tower(AbstractType::Building);
		Stand(tower, hostile, Centre(6, 5));
		world->At(6, 5).FirstObject = &tower;
		world->At(5, 6).FirstObject = &tower;
		shardShell->ShrapnelCount = 0;
		auto towerShots = [&]() {
			int count = 0;
			for (Shot const * const shot : shots) {
				count += shot->Target == &tower ? 1 : 0;
			}
			DropShots();
			return count;
		};
		char savedShard[sizeof shardShell->ID];
		std::memcpy(savedShard, shardShell->ID, sizeof savedShard);
		std::strcpy(shardShell->ID, "W14VSHARD");
		CCINIClass ini;
		ini.WriteString("CombatDamage", "Shrapnel.IgnoreHitBuildings", "yes");
		auto read = [&](Library::Id id) {
			Library::Clear();
			Library::Select(id);
			Library::Read_General(&ini);
			Library::Read_Bullet_Type(shardShell, &ini);
		};
		read(Library::Id::Delta5);
		bullet.Shrapnel();
		CheckIs("delta5 Shrapnel.IgnoreHitBuildings=yes: a shard a cell", towerShots(), 2);
		read(Library::Id::Delta6);
		bullet.Shrapnel();
		CheckIs("delta6 [CombatDamage] =yes: one shard", towerShots(), 1);
		bullet.Shrapnel();
		CheckIs("delta6 a second scan: one again", towerShots(), 1);
		ini.WriteString(shardShell->ID, "Shrapnel.IgnoreHitBuildings", "no");
		read(Library::Id::Delta6);
		bullet.Shrapnel();
		CheckIs("delta6 the projectile's =no over it: a shard a cell", towerShots(), 2);
		Library::Clear();
		std::memcpy(shardShell->ID, savedShard, sizeof savedShard);
		world->At(6, 5).FirstObject = &east;
		world->At(5, 6).FirstObject = &south;
	}

	// Library Delta 6 (Phobos 0.5) Shrapnel.ObeyWarheadTriggerConditions=
	// (yes): no fragments when the parent warhead would not affect what it
	// hit (its health thresholds, AffectsInvokerOnly=).
	{
		UnitTypeClass & sturdy = *new UnitTypeClass("W14VSTURDY"); // kept
		sturdy.Strength = 100;
		FakeTechno hit(AbstractType::Unit);
		hit.TypePtr = &sturdy;
		Stand(hit, hostile, Centre(5, 5));
		hit.Health = 100;
		world->At(5, 5).FirstObject = &hit;
		WarheadTypeClass & picky = *new WarheadTypeClass("W14VPICKY"); // kept
		WarheadTypeClass * const savedWarhead = bullet.WH;
		bullet.WH = &picky;
		char savedShard[sizeof shardShell->ID];
		std::memcpy(savedShard, shardShell->ID, sizeof savedShard);
		std::strcpy(shardShell->ID, "W14VSHARD");
		shardShell->ShrapnelCount = 2;
		CCINIClass ini;
		ini.WriteString("W14VPICKY", "AffectsBelowPercent", "50%");
		auto shards = [&](Library::Id id) {
			Library::Clear();
			Library::Select(id);
			Library::Read_General(&ini);
			Library::Read_Warhead_Type(&picky, &ini);
			Library::Read_Bullet_Type(shardShell, &ini);
			bullet.Shrapnel();
			int const made = static_cast<int>(shots.size());
			DropShots();
			return made;
		};
		CheckIs("delta5 AffectsBelowPercent=50%, hit at full health: the shards", shards(Library::Id::Delta5), 2);
		CheckIs("delta6 obeyed: the warhead would not affect it, none", shards(Library::Id::Delta6), 0);
		hit.Health = 40;
		CheckIs("delta6 obeyed: at 40% it would, the shards", shards(Library::Id::Delta6), 2);
		hit.Health = 100;
		ini.WriteString("CombatDamage", "Shrapnel.ObeyWarheadTriggerConditions", "no");
		CheckIs("delta6 [CombatDamage] =no: the shards", shards(Library::Id::Delta6), 2);
		ini.WriteString("W14VSHARD", "Shrapnel.ObeyWarheadTriggerConditions", "yes");
		CheckIs("delta6 the projectile's =yes over it: none", shards(Library::Id::Delta6), 0);
		ini.WriteString("W14VPICKY", "AffectsBelowPercent", "100%");
		ini.WriteString("W14VPICKY", "AffectsInvokerOnly", "yes");
		CheckIs("delta6 AffectsInvokerOnly=yes, the hit is not the firer: none", shards(Library::Id::Delta6), 0);
		Library::Clear();
		bullet.WH = savedWarhead;
		std::memcpy(shardShell->ID, savedShard, sizeof savedShard);
		world->At(5, 5).FirstObject = &victim;
	}

	// Nothing over an empty cell or a building.
	shardShell->ShrapnelCount = 2;
	world->At(5, 5).FirstObject = nullptr;
	bullet.Shrapnel();
	Check("empty cell: none", shots.empty());
	victim.Kind = AbstractType::Building;
	world->At(5, 5).FirstObject = &victim;
	bullet.Shrapnel();
	Check("building: none", shots.empty());
	victim.Kind = AbstractType::Unit;

	// No bullet made: each still counts as a shot.
	Platform_ClearComClasses();
	before = ScenarioClass::Instance->Random;
	bullet.Shrapnel();
	Check("none made: the enemies count, no random cells", shots.empty()
		&& ScenarioClass::Instance->Random.Random() == before.Random());
	Platform_RegisterComClass(BulletClassId, MakeShot);

	// Detonate fires it for a type with a ShrapnelWeapon.
	bullet.Detonate(bullet.Location);
	Check("detonate: the shrapnel", shots.size() == 2 && ShotAt(&east) != nullptr && ShotAt(&south) != nullptr);
	DropShots();
	bullet.Type = shell;
	bullet.Detonate(bullet.Location);
	Check("detonate: no ShrapnelWeapon, none", shots.empty());
	for (int x = 4; x <= 7; ++x) {
		world->At(x, 5).FirstObject = nullptr;
	}
	world->At(5, 6).FirstObject = nullptr;
	Platform_ClearComClasses();
}

void TestExplosion()
{
	world->Reset();
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;
	AnimTypeClass & boom = *new AnimTypeClass;
	boom.End = 10;
	boom.Rate = 1;
	AnimTypeClass & metal = *new AnimTypeClass;
	metal.End = 10;
	metal.Rate = 1;
	WarheadTypeClass & loud = *new WarheadTypeClass;
	loud.AnimList.AddItem(&boom);
	world->Rules.MaxDamage = 1000;
	TypedFakeBullet bullet;
	Ready(bullet, Centre(5, 5));
	bullet.WH = &loud;

	bullet.Detonate(bullet.Location);
	Check("no damage: no explosion", AnimClass::Array.Count == anims);
	bullet.Health = 30;
	bullet.Detonate(bullet.Location);
	Check("damage: the warhead's animation, flags 0x2600", AnimClass::Array.Count == anims + 1
		&& AnimClass::Array.Items[anims]->Type == &boom && AnimClass::Array.Items[anims]->AnimFlags == 0x2600);
	CheckIs("damage: ZAdjust -15", AnimClass::Array.Count == anims + 1 ? AnimClass::Array.Items[anims]->ZAdjust : 0, -15);
	DropAnims(anims, destroyed);
	{
		// Library Delta 6 (Phobos 0.5) [AudioVisual] WarheadAnimZAdjust=,
		// [WarheadType] AnimZAdjust= (0: the animation type's own).
		std::strcpy(loud.ID, "W14VLOUD");
		boom.ZAdjust = 7;
		CCINIClass ini;
		ini.WriteString("AudioVisual", "WarheadAnimZAdjust", "-30");
		auto made = [&](Library::Id id) {
			Library::Clear();
			Library::Select(id);
			Library::Read_General(&ini);
			Library::Read_Warhead_Type(&loud, &ini);
			bullet.Detonate(bullet.Location);
			int const z = AnimClass::Array.Count == anims + 1 ? AnimClass::Array.Items[anims]->ZAdjust : 99;
			DropAnims(anims, destroyed);
			return z;
		};
		CheckIs("delta5 WarheadAnimZAdjust=-30: -15", made(Library::Id::Delta5), -15);
		CheckIs("delta6 WarheadAnimZAdjust=-30", made(Library::Id::Delta6), -30);
		ini.WriteString("W14VLOUD", "AnimZAdjust", "0");
		CheckIs("delta6 the warhead's AnimZAdjust=0: the type's 7", made(Library::Id::Delta6), 7);
		ini.WriteString("W14VLOUD", "AnimZAdjust", "-4");
		CheckIs("delta6 the warhead's AnimZAdjust=-4", made(Library::Id::Delta6), -4);
		// Delta 4's AnimList.CreateAll=: both of the list made by its maker,
		// each with the warhead's.
		ini.WriteString("W14VLOUD", "AnimList.CreateAll", "yes");
		AnimTypeClass & bang = *new AnimTypeClass; // kept
		bang.End = 10;
		bang.Rate = 1;
		loud.AnimList.AddItem(&bang);
		Library::Clear();
		Library::Select(Library::Id::Delta6);
		Library::Read_General(&ini);
		Library::Read_Warhead_Type(&loud, &ini);
		bullet.Detonate(bullet.Location);
		Check("delta6 AnimList.CreateAll=: both made, each -4", AnimClass::Array.Count == anims + 2
			&& AnimClass::Array.Items[anims]->ZAdjust == -4 && AnimClass::Array.Items[anims + 1]->ZAdjust == -4);
		DropAnims(anims, destroyed);
		loud.AnimList.RemoveItem(1);
		Library::Clear();
		boom.ZAdjust = 0;
	}

	// Debris: MinDebris to MaxDebris - 1 pieces of MetallicDebris.
	bullet.Health = 0;
	WarheadTypeClass & scrap = *new WarheadTypeClass;
	scrap.MinDebris = 2;
	scrap.MaxDebris = 3;
	world->Rules.MetallicDebris.AddItem(&metal);
	bullet.WH = &scrap;
	bullet.Detonate(bullet.Location);
	Check("debris: two metal pieces, flags 0x600", AnimClass::Array.Count == anims + 2
		&& AnimClass::Array.Items[anims]->Type == &metal && AnimClass::Array.Items[anims + 1]->Type == &metal
		&& AnimClass::Array.Items[anims]->AnimFlags == 0x600);
	DropAnims(anims, destroyed);
	world->Rules.MetallicDebris.Clear();

	// Airburst: the weapon at the eight cells around in facing order, then
	// the cell itself, each at speed 50, falling at Speed / 10.
	Platform_RegisterComClass(BulletClassId, MakeShot);
	WarheadTypeClass & bomblets = *new WarheadTypeClass;
	BulletTypeClass & bombletShell = *new BulletTypeClass;
	WeaponTypeClass & burst = *new WeaponTypeClass;
	burst.Projectile = &bombletShell;
	burst.Damage = 20;
	burst.Warhead = &bomblets;
	burst.Speed = 95;
	BulletTypeClass & airburst = *new BulletTypeClass;
	airburst.Airburst = true;
	airburst.AirburstWeapon = &burst;
	FakeTechno pilot(AbstractType::Aircraft);
	Stand(pilot, friendly, Centre(2, 2, 600));
	bullet.WH = plain;
	bullet.Type = &airburst;
	bullet.Owner = &pilot;
	bullet.Location = CoordStruct{5 * 256 + 100, 5 * 256 + 60, 700};
	bullet.Height = 700;
	Randomizer copy = ScenarioClass::Instance->Random;
	for (int i = 0; i < 9; ++i) {
		copy.RandomRanged(0, 0x20);
	}
	bullet.Detonate(bullet.Location);
	CheckIs("airburst: nine bomblets", static_cast<long long>(shots.size()), 9);
	CheckIs("airburst: a random turn each", ScenarioClass::Instance->Random.Random(), copy.Random());
	int const around[9][2] = {{5, 4}, {6, 4}, {6, 5}, {6, 6}, {5, 6}, {4, 6}, {4, 5}, {4, 4}, {5, 5}};
	for (std::size_t i = 0; i < shots.size() && i < 9; ++i) {
		Shot const & shot = *shots[i];
		Check("airburst: N, NE, E, SE, S, SW, W, NW, then its own cell", shot.Target == &world->At(around[i][0], around[i][1]));
		Check("airburst: the weapon's, speed 50, not bright", shot.Type == &bombletShell && shot.Owner == &pilot
			&& shot.Health == 20 && shot.WH == &bomblets && shot.Speed == 50 && !shot.Bright);
		// Speed 9: down at the pitch's sine, across at its cosine (the
		// turn's cosine and sine one apart: a thousandth).
		double const across = std::fabs(9.0 * Math::cos(AirburstPitch));
		Check("airburst: from the bullet, falling at 9", shot.Moves == 1 && SameCoord(shot.From, bullet.Location)
			&& Near(shot.Flight.Z, 9.0 * Math::sin(AirburstPitch), 1e-12) && shot.Flight.Z < -8.99
			&& Near(std::sqrt(shot.Flight.X * shot.Flight.X + shot.Flight.Y * shot.Flight.Y), across, across * 1e-3));
		Check("airburst: no weapon kept", shot.WeaponType == nullptr);
	}
	DropShots();
	// Library Delta 4 (Phobos 0.4): each bomblet keeps AirburstWeapon.
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	bullet.Detonate(bullet.Location);
	Library::Clear();
	CheckIs("delta4 airburst: nine bomblets", static_cast<long long>(shots.size()), 9);
	bool kept = shots.size() == 9;
	for (std::size_t i = 0; i < shots.size(); ++i) {
		kept = kept && shots[i]->WeaponType == &burst;
	}
	Check("delta4 airburst: each keeps the weapon", kept);
	DropShots();
	Platform_ClearComClasses();
	world->Rules.MaxDamage = 0;
}

} // namespace

int main()
{
	static World theWorld;
	world = &theWorld;
	LightSourceClass::LightingEnabled = false;
	Platform_ClearComClasses();
	shell = new BulletTypeClass;
	plain = new WarheadTypeClass;
	gunShell = new BulletTypeClass;
	gunShell->DetonationAltitude = 1200;
	gun = new WeaponTypeClass;
	gun->Projectile = gunShell;
	friendly = new HouseClass;
	friendly->ArrayIndex = 1;
	friendly->Allies = 0;
	hostile = new HouseClass;
	hostile->ArrayIndex = 2;
	hostile->Allies = 0;
	shardBullet = new BulletTypeClass;
	shardHead = new WarheadTypeClass;
	shards = new WeaponTypeClass;
	shards->Projectile = shardBullet;
	shards->Damage = 15;
	shards->Warhead = shardHead;
	shards->Speed = 40;
	shards->Range = 256;
	shardShell = new BulletTypeClass;
	shardShell->ShrapnelWeapon = shards;
	TestShake();
	TestRadiation();
	TestBombs();
	TestDisguise();
	TestAirstrike();
	TestRocker();
	TestLocomotor();
	TestNukeMaker();
	TestShrapnel();
	TestExplosion();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
