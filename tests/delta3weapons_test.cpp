// Library Delta 3 (Phobos 0.3), batch d-2: the weapons. CanTarget= and
// CanTargetHouses= (kinds, houses, empty places, land and water, a bridge
// as land and what stands on its deck first) by themselves and through
// TechnoClass::GetFireError and SelectWeapon; AreaFire.Target= (self:
// held by the filter and the Verses; random: the one cell allowed, none
// allowed: no shot); Burst.Delays= by itself and through
// TechnoClass::GetROF; FeedbackWeapon= (on the firer; from an open-topped
// transport only with FireInTransport=, on the transport); IsSingleColor=
// through TechnoClass::CreateLaser; DiskLaser.Radius= in Delta 3. Delta 2
// keeps gamemd's ways. The hooks in TechnoClass::Fire are checked by the
// code review. Expected values by hand.
#include "w10a_world.h"
#include "w24l_standinlocomotor.h"

#include "bullettype/bullettypeclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "laserdraw/laserdrawclass.h"
#include "library/delta1.h"
#include "library/delta3.h"
#include "library/delta6.h"
#include "library/library.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <vector>

namespace Library {
namespace Delta3 {
extern void (*Detonation)(WarheadTypeClass *, int, TechnoClass *, TechnoClass *);
} // namespace Delta3
} // namespace Library

using namespace W10a;

namespace {

void Series(Library::Id id)
{
	Library::Clear();
	Library::Select(id);
}

// A unit whose air, iron curtain and sight the test sets (as w11u's).
struct Shooter : FakeUnit
{
	bool IsInAir() const override { return false; }
	bool IsIronCurtained() const override { return false; }
	int VisualCharacter(short, HouseClass *) const override { return 0; }
};

struct Things
{
	HouseClass House;
	HouseClass Enemy;
	UnitTypeClass Type;
	UnitTypeClass TargetType;
	InfantryTypeClass SoldierType;
	WarheadTypeClass Warhead;
	BulletTypeClass Bullet;
	Shooter Unit;
	Shooter Target;
	Shooter Friend;
	FakeInfantry Man;
	LentLocomotor Lent{Unit, Target, Friend, Man}; // the executable asks their layers
};

CoordStruct Centre(int x, int y)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

void Place(ObjectClass & object, int x, int y)
{
	object.Location = Centre(x, y);
	object.InLimbo = false;
	object.IsOnMap = true;
	object.IsAlive = true;
	object.Health = 100;
}

bool Same(ColorStruct const & a, ColorStruct const & b)
{
	return a.R == b.R && a.G == b.G && a.B == b.B;
}

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

// A named weapon (FindOrAllocate finds it) able to fire: the rig's
// projectile and warhead, 4 cells, 50 damage.
WeaponTypeClass & Weapon(Things & t, char const * id)
{
	WeaponTypeClass & weapon = *new WeaponTypeClass(id); // kept
	weapon.Projectile = &t.Bullet;
	weapon.Warhead = &t.Warhead;
	weapon.Range = 1024;
	weapon.Damage = 50;
	weapon.Burst = 1;
	weapon.ROF = 30;
	return weapon;
}

// Our unit at (5, 5); an enemy vehicle at (6, 5), our own at (5, 6) and an
// enemy soldier at (6, 6).
void Arm(Things & t)
{
	t.House.ArrayIndex = 0;
	t.Enemy.ArrayIndex = 1;
	t.House.IsHumanPlayer = false;
	t.Bullet.AG = true;
	t.Bullet.AA = false;
	for (double & verse : t.Warhead.Verses) {
		verse = 1.0;
	}
	t.Type.Strength = 100;
	t.TargetType.Strength = 100;
	t.SoldierType.Strength = 100;
	t.Unit.Type = &t.Type;
	t.Unit.Owner = &t.House;
	t.Unit.Ammo = -1;
	Place(t.Unit, 5, 5);
	t.Target.Type = &t.TargetType;
	t.Target.Owner = &t.Enemy;
	Place(t.Target, 6, 5);
	t.Friend.Type = &t.TargetType;
	t.Friend.Owner = &t.House;
	Place(t.Friend, 5, 6);
	t.Man.Type = &t.SoldierType;
	t.Man.Owner = &t.Enemy;
	Place(t.Man, 6, 6);
	DirStruct toward;
	t.Unit.GetTargetDirection(&toward, &t.Target);
	t.Unit.PrimaryFacing.SetCurrent(toward);
	t.Unit.SecondaryFacing.SetCurrent(toward);
}

// Library Delta 6 (Phobos 0.5) OpenTopped.AllowFiringIfAttackedByLocomotor=:
// a passenger of a vehicle a locomotor warhead holds, through GetFireError.
void TestLocomotorHold(Things & t)
{
	Arm(t);
	WeaponTypeClass & rifle = Weapon(t, "D6XRIFLE");
	rifle.FireInTransport = true;
	t.Type.Weapon[0].WeaponType = &rifle;
	t.Type.Weapon[1].WeaponType = nullptr;
	UnitTypeClass & carry = *new UnitTypeClass("D6XCARRY"); // kept
	carry.OpenTopped = true;
	FakeUnit & carrier = *new FakeUnit; // kept
	carrier.Type = &carry;
	carrier.Owner = &t.House;
	CCINIClass ini;
	ini.WriteString("D6XCARRY", "OpenTopped.AllowFiringIfAttackedByLocomotor", "no");
	t.Unit.InOpenToppedTransport = true;
	t.Unit.Transporter = &carrier;
	carrier.IsAttackedByLocomotor = true;
	Series(Library::Id::Delta5);
	Library::Read_General(&ini);
	Library::Read_Techno_Type(&carry, &ini);
	CheckIs("delta5: held by a magnetron, the passenger fires", t.Unit.TechnoClass::GetFireError(&t.Target, 0, false), 0);
	Series(Library::Id::Delta6);
	Library::Read_General(&ini);
	Library::Read_Techno_Type(&carry, &ini);
	CheckIs("delta6 AllowFiringIfAttackedByLocomotor=no: illegal", t.Unit.TechnoClass::GetFireError(&t.Target, 0, false), 5);
	carrier.IsAttackedByLocomotor = false;
	CheckIs("delta6: not held, fires", t.Unit.TechnoClass::GetFireError(&t.Target, 0, false), 0);
	t.Unit.InOpenToppedTransport = false;
	t.Unit.Transporter = nullptr;
	t.Type.Weapon[0].WeaponType = nullptr;
	Library::Clear();
}

// Delta 6 (Phobos 0.5): OpenTopped.FireWhileMoving= (the transport's),
// OpenTransport.FireWhileMoving= (the passenger's) and the weapon's
// FireWhileMoving= all yes for a passenger to fire out of a moving transport.
void TestMovingHold(Things & t)
{
	Arm(t);
	WeaponTypeClass & rifle = Weapon(t, "D6XMRIFLE");
	rifle.FireInTransport = true;
	t.Type.Weapon[0].WeaponType = &rifle;
	t.Type.Weapon[1].WeaponType = nullptr;
	UnitTypeClass & bus = *new UnitTypeClass("D6XMBUS"); // kept
	bus.OpenTopped = true;
	FakeUnit & carrier = *new FakeUnit; // kept
	carrier.Type = &bus;
	carrier.Owner = &t.House;
	t.Unit.InOpenToppedTransport = true;
	t.Unit.Transporter = &carrier;
	carrier.Destination = &t.Target;
	CCINIClass ini;
	auto fire = [&](Library::Id id) {
		Series(id);
		Library::Read_General(&ini);
		Library::Read_Techno_Type(&bus, &ini);
		Library::Read_Techno_Type(&t.Type, &ini);
		return t.Unit.TechnoClass::GetFireError(&t.Target, 0, false);
	};
	rifle.FireWhileMoving = false;
	CheckIs("delta5: the weapon's FireWhileMoving=no, moving: fires (gamemd)", fire(Library::Id::Delta5), 0);
	CheckIs("delta6: the weapon's no, moving: illegal (the fix)", fire(Library::Id::Delta6), 5);
	rifle.FireWhileMoving = true;
	CheckIs("delta6: all yes, moving: fires", fire(Library::Id::Delta6), 0);
	ini.WriteString("D6XMBUS", "OpenTopped.FireWhileMoving", "no");
	CheckIs("delta6 the transport's no, moving: illegal", fire(Library::Id::Delta6), 5);
	carrier.Destination = nullptr;
	CheckIs("delta6 the transport's no, standing: fires", fire(Library::Id::Delta6), 0);
	carrier.Destination = &t.Target;
	ini.WriteString("D6XMBUS", "OpenTopped.FireWhileMoving", "");
	ini.WriteString("General", "OpenTransport.FireWhileMoving", "no");
	CheckIs("delta6 [General] OpenTransport no: illegal", fire(Library::Id::Delta6), 5);
	ini.WriteString(t.Type.ID, "OpenTransport.FireWhileMoving", "yes");
	CheckIs("delta6 the passenger's yes over it: fires", fire(Library::Id::Delta6), 0);
	ini.WriteString(t.Type.ID, "OpenTransport.FireWhileMoving", "");
	ini.WriteString("General", "OpenTransport.FireWhileMoving", "");
	carrier.Destination = nullptr;
	t.Unit.InOpenToppedTransport = false;
	t.Unit.Transporter = nullptr;
	t.Type.Weapon[0].WeaponType = nullptr;
	Library::Clear();
}

void TestFilter(World & world, Things & t)
{
	Arm(t);
	WeaponTypeClass & soldiers = Weapon(t, "D3XINF");
	WeaponTypeClass & foes = Weapon(t, "D3XFOE");
	WeaponTypeClass & wet = Weapon(t, "D3XWET");
	WeaponTypeClass & dry = Weapon(t, "D3XDRY");
	WeaponTypeClass & any = Weapon(t, "D3XANY");
	CCINIClass ini;
	ini.WriteString("D3XINF", "CanTarget", "infantry");
	ini.WriteString("D3XFOE", "CanTargetHouses", "enemies");
	ini.WriteString("D3XWET", "CanTarget", "water, empty");
	ini.WriteString("D3XDRY", "CanTarget", "land,empty,infantry");
	Series(Library::Id::Delta3);
	for (WeaponTypeClass * weapon : {&soldiers, &foes, &wet, &dry, &any}) {
		Library::Read_Weapon_Type(weapon, &ini);
	}
	using Library::Delta3::Can_Target;
	Check("delta3: infantry only, the soldier", Can_Target(&t.Unit, &soldiers, &t.Man));
	Check("delta3: infantry only, not the vehicle", !Can_Target(&t.Unit, &soldiers, &t.Target));
	Check("delta3: enemies only, the enemy", Can_Target(&t.Unit, &foes, &t.Target));
	Check("delta3: enemies only, not our own", !Can_Target(&t.Unit, &foes, &t.Friend));
	CellClass & cell = world.At(7, 7);
	Check("delta3: an empty cell needs empty", !Can_Target(&t.Unit, &soldiers, &cell));
	Check("delta3: an empty land cell", Can_Target(&t.Unit, &dry, &cell) && !Can_Target(&t.Unit, &wet, &cell));
	cell.Land = LandType::Water;
	Check("delta3: an empty water cell", Can_Target(&t.Unit, &wet, &cell) && !Can_Target(&t.Unit, &dry, &cell));
	cell.Flags |= static_cast<unsigned>(CellFlag::BridgeHead);
	Check("delta3: a bridge is land", !Can_Target(&t.Unit, &wet, &cell) && Can_Target(&t.Unit, &dry, &cell));
	cell.Flags &= ~static_cast<unsigned>(CellFlag::BridgeHead);
	cell.Land = LandType::Clear;
	CellClass & held = world.At(7, 6);
	held.FirstObject = &t.Target;
	Check("delta3: a cell by what stands in it", !Can_Target(&t.Unit, &soldiers, &held) && Can_Target(&t.Unit, &foes, &held));
	held.FirstObject = &t.Friend;
	held.AltObject = &t.Man;
	Check("delta3: the bridge's deck first", Can_Target(&t.Unit, &soldiers, &held) && Can_Target(&t.Unit, &foes, &held));
	held.FirstObject = nullptr;
	held.AltObject = nullptr;
	Check("delta3: no keys, anything", Can_Target(&t.Unit, &any, &t.Friend) && Can_Target(&t.Unit, &any, &cell));

	// Through the game: illegal (5) to fire at; the one weapon allowed.
	t.Type.Weapon[0].WeaponType = &foes;
	t.Type.Weapon[1].WeaponType = nullptr;
	CheckIs("delta3: the enemy may be fired at", t.Unit.TechnoClass::GetFireError(&t.Target, 0, false), 0);
	CheckIs("delta3: our own is illegal", t.Unit.TechnoClass::GetFireError(&t.Friend, 0, false), 5);
	t.Type.Weapon[0].WeaponType = &soldiers;
	t.Type.Weapon[1].WeaponType = &any;
	CheckIs("delta3: the secondary for the vehicle", t.Unit.TechnoClass::SelectWeapon(&t.Target), 1);
	t.Type.Weapon[0].WeaponType = &any;
	t.Type.Weapon[1].WeaponType = &soldiers;
	CheckIs("delta3: the primary for the vehicle", t.Unit.TechnoClass::SelectWeapon(&t.Target), 0);
	CheckIs("delta3: Pick_Weapon, both allowed", Library::Delta3::Pick_Weapon(&t.Unit, &t.Man, &any, &soldiers), -1);

	Series(Library::Id::Delta2);
	t.Type.Weapon[0].WeaponType = &foes;
	t.Type.Weapon[1].WeaponType = nullptr;
	Check("delta2: no filter", Can_Target(&t.Unit, &soldiers, &t.Target) && Can_Target(&t.Unit, &foes, &t.Friend));
	CheckIs("delta2: our own may be fired at", t.Unit.TechnoClass::GetFireError(&t.Friend, 0, false), 0);
	CheckIs("delta2: no Pick_Weapon", Library::Delta3::Pick_Weapon(&t.Unit, &t.Target, &soldiers, &any), -1);
	t.Type.Weapon[0].WeaponType = nullptr;
}

void TestBurst(Things & t)
{
	Arm(t);
	WeaponTypeClass & paced = Weapon(t, "D3XPACE");
	WeaponTypeClass & mixed = Weapon(t, "D3XMIX");
	paced.Burst = 3;
	mixed.Burst = 3;
	CCINIClass ini;
	ini.WriteString("D3XPACE", "Burst.Delays", "10, 20");
	ini.WriteString("D3XMIX", "Burst.Delays", "-1,7");
	Series(Library::Id::Delta3);
	Library::Read_Weapon_Type(&paced, &ini);
	Library::Read_Weapon_Type(&mixed, &ini);
	using Library::Delta3::Burst_Delay;
	t.Unit.CurrentBurstIndex = 1;
	CheckIs("delta3: the first shot's delay", Burst_Delay(&t.Unit, &paced), 10);
	t.Unit.CurrentBurstIndex = 2;
	CheckIs("delta3: the second shot's delay", Burst_Delay(&t.Unit, &paced), 20);
	t.Unit.CurrentBurstIndex = 5;
	CheckIs("delta3: past the list, the last", Burst_Delay(&t.Unit, &paced), 20);
	t.Unit.CurrentBurstIndex = 0;
	CheckIs("delta3: no shot yet, gamemd's", Burst_Delay(&t.Unit, &paced), -1);
	FakeAircraft & plane = *new FakeAircraft; // kept
	plane.CurrentBurstIndex = 1;
	CheckIs("delta3: not for aircraft", Burst_Delay(&plane, &paced), -1);

	// Through GetROF: the weapon's, then the vehicle's BurstDelay0 for a -1.
	t.Type.Weapon[0].WeaponType = &paced;
	t.Type.BurstDelay[0] = 4;
	t.Unit.CurrentBurstIndex = 1;
	CheckIs("delta3: GetROF, the weapon's first", t.Unit.GetROF(0), 10);
	t.Unit.CurrentBurstIndex = 2;
	CheckIs("delta3: GetROF, the weapon's second", t.Unit.GetROF(0), 20);
	t.Type.Weapon[0].WeaponType = &mixed;
	t.Unit.CurrentBurstIndex = 1;
	CheckIs("delta3: GetROF, -1 is BurstDelay0", t.Unit.GetROF(0), 4);
	t.Unit.CurrentBurstIndex = 2;
	CheckIs("delta3: GetROF, then 7", t.Unit.GetROF(0), 7);

	Series(Library::Id::Delta2);
	t.Type.Weapon[0].WeaponType = &paced;
	t.Unit.CurrentBurstIndex = 1;
	CheckIs("delta2: GetROF, BurstDelay0", t.Unit.GetROF(0), 4);
	t.Type.Weapon[0].WeaponType = nullptr;
	t.Type.BurstDelay[0] = -1;
	t.Unit.CurrentBurstIndex = 0;
}

void TestArea(World & world, Things & t)
{
	Arm(t);
	Place(t.Unit, 8, 8);
	WeaponTypeClass & self = Weapon(t, "D3XSELF");
	WeaponTypeClass & foesOnly = Weapon(t, "D3XSELFE");
	WeaponTypeClass & random = Weapon(t, "D3XRAND");
	WeaponTypeClass & plain = Weapon(t, "D3XAREA");
	for (WeaponTypeClass * weapon : {&self, &foesOnly, &random, &plain}) {
		weapon->AreaFire = true;
	}
	random.Range = 256; // one cell
	CCINIClass ini;
	ini.WriteString("D3XSELF", "AreaFire.Target", "self");
	ini.WriteString("D3XSELFE", "AreaFire.Target", "self");
	ini.WriteString("D3XSELFE", "CanTargetHouses", "enemies");
	ini.WriteString("D3XRAND", "AreaFire.Target", "random");
	ini.WriteString("D3XRAND", "CanTarget", "water,empty");
	Series(Library::Id::Delta3);
	for (WeaponTypeClass * weapon : {&self, &foesOnly, &random, &plain}) {
		Library::Read_Weapon_Type(weapon, &ini);
	}
	using Library::Delta3::Area_Target;
	CellClass & base = world.At(8, 8);
	AbstractClass * target = &base;
	CoordStruct aim{1, 2, 3};
	Check("delta3: base, as it was", Area_Target(&t.Unit, &plain, &target, &aim) && target == &base && Same(aim, CoordStruct{1, 2, 3}));
	Check("delta3: self", Area_Target(&t.Unit, &self, &target, &aim) && target == &t.Unit && Same(aim, Centre(8, 8)));
	t.Warhead.Verses[t.Type.Armor] = 0.0;
	target = &base;
	Check("delta3: self, not with Verses 0", !Area_Target(&t.Unit, &self, &target, &aim) && target == &base);
	t.Warhead.Verses[t.Type.Armor] = 1.0;
	Check("delta3: self, held by CanTargetHouses", !Area_Target(&t.Unit, &foesOnly, &target, &aim));
	Check("delta3: random, no water cell in range: no shot", !Area_Target(&t.Unit, &random, &target, &aim));
	CellClass & wet = world.At(8, 7);
	wet.Land = LandType::Water;
	world.At(10, 8).Land = LandType::Water; // two cells off: out of range
	bool always = true;
	for (int shot = 0; shot < 6; ++shot) {
		target = &base;
		CoordStruct expected;
		wet.GetCoords(&expected);
		always = always && Area_Target(&t.Unit, &random, &target, &aim) && target == &wet && Same(aim, expected);
	}
	Check("delta3: random, the one water cell in range", always);
	Series(Library::Id::Delta2);
	target = &base;
	Check("delta2: random is the base", Area_Target(&t.Unit, &random, &target, &aim) && target == &base);
	wet.Land = LandType::Clear;
	world.At(10, 8).Land = LandType::Clear;
}

struct Asked
{
	WarheadTypeClass * Warhead;
	int Damage;
	TechnoClass * Target;
	TechnoClass * Firer;
};
std::vector<Asked> asked;

void Record(WarheadTypeClass * warhead, int damage, TechnoClass * target, TechnoClass * firer)
{
	asked.push_back(Asked{warhead, damage, target, firer});
}

void TestFeedback(Things & t)
{
	Arm(t);
	WeaponTypeClass & gun = Weapon(t, "D3XFIRE");
	WeaponTypeClass & back = Weapon(t, "D3XBACK");
	WeaponTypeClass & plain = Weapon(t, "D3XQUIET");
	back.Damage = 15;
	back.FireInTransport = false; // gamemd's default is yes
	CCINIClass ini;
	ini.WriteString("D3XFIRE", "FeedbackWeapon", "D3XBACK");
	Series(Library::Id::Delta3);
	for (WeaponTypeClass * weapon : {&gun, &back, &plain}) {
		Library::Read_Weapon_Type(weapon, &ini);
	}
	auto const before = Library::Delta3::Detonation;
	Library::Delta3::Detonation = &Record;
	asked.clear();
	Library::Delta3::Feedback(&t.Unit, &gun);
	Check("delta3: the feedback on the firer", asked.size() == 1 && asked[0].Warhead == &t.Warhead && asked[0].Damage == 15
		&& asked[0].Target == &t.Unit && asked[0].Firer == &t.Unit);
	asked.clear();
	Library::Delta3::Feedback(&t.Unit, &plain);
	Check("delta3: no feedback weapon, none", asked.empty());
	t.Unit.InOpenToppedTransport = true;
	t.Unit.Transporter = &t.Friend;
	Library::Delta3::Feedback(&t.Unit, &gun);
	Check("delta3: none from a transport without FireInTransport", asked.empty());
	back.FireInTransport = true;
	Library::Delta3::Feedback(&t.Unit, &gun);
	Check("delta3: on the transport with FireInTransport", asked.size() == 1 && asked[0].Target == &t.Friend
		&& asked[0].Firer == &t.Unit);
	asked.clear();
	t.Unit.InOpenToppedTransport = false;
	t.Unit.Transporter = nullptr;
	t.Unit.InLimbo = true;
	Library::Delta3::Feedback(&t.Unit, &gun);
	Check("delta3: none off the map", asked.empty());
	t.Unit.InLimbo = false;
	Series(Library::Id::Delta2);
	Library::Delta3::Feedback(&t.Unit, &gun);
	Check("delta2: no feedback", asked.empty());
	Library::Delta3::Detonation = before;
}

void TestLaser(Things & t)
{
	Arm(t);
	WeaponTypeClass & beam = Weapon(t, "D3XLASE");
	beam.LaserInnerColor = ColorStruct{200, 100, 50};
	beam.LaserOuterColor = ColorStruct{1, 2, 3};
	beam.LaserOuterSpread = ColorStruct{0, 0, 0};
	beam.LaserDuration = 15;
	CCINIClass ini;
	ini.WriteString("D3XLASE", "IsSingleColor", "yes");
	Series(Library::Id::Delta3);
	Library::Read_Weapon_Type(&beam, &ini);
	CoordStruct const from{1000, 2000, 300};
	LaserDrawClass * const laser = t.Unit.CreateLaser(&t.Target, 0, &beam, from);
	Check("delta3: single colour, the house colour's way", laser != nullptr && laser->IsHouseColor);
	Check("delta3: single colour, inner and half", laser != nullptr && Same(laser->InnerColor, ColorStruct{200, 100, 50})
		&& Same(laser->OuterColor, ColorStruct{100, 50, 25}));
	delete laser;
	Series(Library::Id::Delta2);
	LaserDrawClass * const plain = t.Unit.CreateLaser(&t.Target, 0, &beam, from);
	Check("delta2: the weapon's two colours", plain != nullptr && !plain->IsHouseColor
		&& Same(plain->OuterColor, ColorStruct{1, 2, 3}));
	delete plain;
}

void TestDisk(Things & t)
{
	WeaponTypeClass & disk = Weapon(t, "D3XDISK");
	CCINIClass ini;
	ini.WriteString("D3XDISK", "DiskLaser.Radius", "480");
	Series(Library::Id::Delta3);
	Library::Read_Weapon_Type(&disk, &ini);
	Check("delta3: the radius in leptons",
		Same(Library::Delta1::Disk_Point(&disk, CoordStruct{240, -120, 7}), CoordStruct{480, -240, 7}));
	Series(Library::Id::Delta2);
	Library::Read_Weapon_Type(&disk, &ini);
	Check("delta2: the radius times 2 pi",
		Same(Library::Delta1::Disk_Point(&disk, CoordStruct{240, -120, 7}), CoordStruct{3016, -1508, 7}));
}

} // namespace

int main()
{
	World world;
	Things * const things = new Things;
	TestFilter(world, *things);
	TestLocomotorHold(*things);
	TestMovingHold(*things);
	TestBurst(*things);
	TestArea(world, *things);
	TestFeedback(*things);
	TestLaser(*things);
	TestDisk(*things);
	Library::Clear();
	things->Unit.Limbo();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
