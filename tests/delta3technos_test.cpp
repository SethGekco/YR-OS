// Library Delta 3 (Phobos 0.3), batch d-3a: the TechnoType keys.
// NoSecondaryWeaponFallback= through TechnoClass::SelectWeapon (the
// primary kept where the secondary would be taken for want of damage, for
// its AA, or by CanTarget=); ForceWeapon.Naval.Decloaked= through
// TechnoClass::SelectNavalTargeting; InitialStrength= by itself and
// through BuildingClass's constructor; InitialStrength.Cloning= (a share,
// a range); the art's FLH.BurstN= by itself (elite falling back to plain,
// read until neither) and through TechnoClass::GetFLH (the shot's own
// offset, not mirrored). Delta 2 keeps gamemd's ways. The other
// constructors and BuildingClass::KickOutUnit are checked by the code
// review. Expected values by hand.
#include "w10a_world.h"
#include "w24l_standinlocomotor.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta3.h"
#include "library/library.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <initializer_list>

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
	bool IsInAir() const override { return Flying; }
	bool IsIronCurtained() const override { return false; }
	int VisualCharacter(short, HouseClass *) const override { return 0; }
	bool Flying = false;
};

struct Things
{
	HouseClass House;
	HouseClass Enemy;
	WarheadTypeClass Harmless; // Verses 0 everywhere
	WarheadTypeClass Harmful;  // Verses 1 everywhere
	BulletTypeClass Ground;
	BulletTypeClass Flak;      // AA
	Shooter Unit;
	Shooter Target;
	LentLocomotor Lent{Unit, Target}; // the executable asks their layers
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

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

WeaponTypeClass & Weapon(char const * id, BulletTypeClass & projectile, WarheadTypeClass & warhead)
{
	WeaponTypeClass & weapon = *new WeaponTypeClass(id); // kept
	weapon.Projectile = &projectile;
	weapon.Warhead = &warhead;
	weapon.Range = 1024;
	weapon.Damage = 50;
	weapon.Burst = 1;
	weapon.ROF = 30;
	return weapon;
}

// Our unit at (5, 5), an enemy vehicle at (6, 5).
void Arm(Things & t, UnitTypeClass & type, UnitTypeClass & targetType)
{
	t.House.ArrayIndex = 0;
	t.Enemy.ArrayIndex = 1;
	t.Ground.AG = true;
	t.Flak.AG = true;
	t.Flak.AA = true;
	for (int i = 0; i < 11; ++i) {
		t.Harmless.Verses[i] = 0.0;
		t.Harmful.Verses[i] = 1.0;
	}
	type.Strength = 100;
	targetType.Strength = 100;
	t.Unit.Type = &type;
	t.Unit.Owner = &t.House;
	t.Unit.Ammo = -1;
	Place(t.Unit, 5, 5);
	t.Target.Type = &targetType;
	t.Target.Owner = &t.Enemy;
	Place(t.Target, 6, 5);
}

void TestFallback(Things & t)
{
	UnitTypeClass & plain = *new UnitTypeClass("D3TPLAIN");   // kept
	UnitTypeClass & firm = *new UnitTypeClass("D3TFIRM");     // kept
	UnitTypeClass & tank = *new UnitTypeClass("D3TTANK");     // kept
	WeaponTypeClass & dud = Weapon("D3TDUD", t.Ground, t.Harmless);
	WeaponTypeClass & gun = Weapon("D3TGUN", t.Ground, t.Harmful);
	WeaponTypeClass & flak = Weapon("D3TFLAK", t.Flak, t.Harmful);
	WeaponTypeClass & picky = Weapon("D3TPICKY", t.Ground, t.Harmful);
	CCINIClass ini;
	ini.WriteString("D3TFIRM", "NoSecondaryWeaponFallback", "yes");
	ini.WriteString("D3TPICKY", "CanTarget", "infantry");
	Arm(t, plain, tank);
	Series(Library::Id::Delta3);
	for (UnitTypeClass * type : {&plain, &firm, &tank}) {
		Library::Read_Techno_Type(type, &ini);
	}
	Library::Read_Weapon_Type(&picky, &ini);
	for (UnitTypeClass * type : {&plain, &firm}) {
		type->Weapon[0].WeaponType = &dud;
		type->Weapon[1].WeaponType = &flak;
	}
	t.Unit.Type = &plain;
	CheckIs("delta3: a harmless primary falls back", t.Unit.TechnoClass::SelectWeapon(&t.Target), 1);
	t.Unit.Type = &firm;
	CheckIs("delta3: NoSecondaryWeaponFallback, no fallback", t.Unit.TechnoClass::SelectWeapon(&t.Target), 0);
	for (UnitTypeClass * type : {&plain, &firm}) {
		type->Weapon[0].WeaponType = &gun;
	}
	t.Target.Flying = true;
	t.Unit.Type = &plain;
	CheckIs("delta3: the AA secondary at a target in the air", t.Unit.TechnoClass::SelectWeapon(&t.Target), 1);
	t.Unit.Type = &firm;
	CheckIs("delta3: NoSecondaryWeaponFallback, the primary in the air too", t.Unit.TechnoClass::SelectWeapon(&t.Target), 0);
	t.Target.Flying = false;
	for (UnitTypeClass * type : {&plain, &firm}) {
		type->Weapon[0].WeaponType = &picky;
		type->Weapon[1].WeaponType = &gun;
	}
	t.Unit.Type = &plain;
	CheckIs("delta3: CanTarget's fallback", t.Unit.TechnoClass::SelectWeapon(&t.Target), 1);
	t.Unit.Type = &firm;
	CheckIs("delta3: NoSecondaryWeaponFallback, not by CanTarget either", t.Unit.TechnoClass::SelectWeapon(&t.Target), 0);
	for (UnitTypeClass * type : {&plain, &firm}) {
		type->Weapon[0].WeaponType = &dud;
		type->Weapon[1].WeaponType = &flak;
	}
	Series(Library::Id::Delta2);
	CheckIs("delta2: the fallback stands", t.Unit.TechnoClass::SelectWeapon(&t.Target), 1);
	t.Unit.Type = &plain;
}

void TestNaval(Things & t)
{
	UnitTypeClass & hunter = *new UnitTypeClass("D3THUNT"); // kept
	UnitTypeClass & plain = *new UnitTypeClass("D3TBOAT");  // kept
	UnitTypeClass & sub = *new UnitTypeClass("D3TSUB");     // kept
	UnitTypeClass & tank = *new UnitTypeClass("D3TTANK2");  // kept
	hunter.NavalTargeting = 0; // Underwater_Never
	plain.NavalTargeting = 0;
	sub.Underwater = true;
	CCINIClass ini;
	ini.WriteString("D3THUNT", "ForceWeapon.Naval.Decloaked", "1");
	Arm(t, hunter, sub);
	Series(Library::Id::Delta3);
	for (UnitTypeClass * type : {&hunter, &plain, &sub, &tank}) {
		Library::Read_Techno_Type(type, &ini);
	}
	t.Target.CloakState = 0;
	CheckIs("delta3: a surfaced submarine, the forced weapon", t.Unit.TechnoClass::SelectNavalTargeting(&t.Target), 1);
	t.Target.CloakState = 2;
	CheckIs("delta3: a cloaked one, gamemd's", t.Unit.TechnoClass::SelectNavalTargeting(&t.Target), -1);
	t.Target.CloakState = 0;
	t.Unit.Type = &plain;
	CheckIs("delta3: no key, gamemd's primary", t.Unit.TechnoClass::SelectNavalTargeting(&t.Target), 0);
	t.Unit.Type = &hunter;
	t.Target.Type = &tank;
	CheckIs("delta3: not underwater, gamemd's", t.Unit.TechnoClass::SelectNavalTargeting(&t.Target), 0);
	t.Target.Type = &sub;
	Series(Library::Id::Delta2);
	CheckIs("delta2: gamemd's", t.Unit.TechnoClass::SelectNavalTargeting(&t.Target), 0);
}

void TestStrength()
{
	UnitTypeClass & weak = *new UnitTypeClass("D3TWEAK");     // kept
	UnitTypeClass & capped = *new UnitTypeClass("D3TCAP");    // kept
	UnitTypeClass & whole = *new UnitTypeClass("D3TWHOLE");   // kept
	BuildingTypeClass & tower = *new BuildingTypeClass("D3TTOWER"); // kept
	BuildingTypeClass & vat = *new BuildingTypeClass("D3TVAT");     // kept
	BuildingTypeClass & fixed = *new BuildingTypeClass("D3TVAT2");  // kept
	InfantryTypeClass & man = *new InfantryTypeClass("D3TMAN");     // kept
	for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&weak, &capped, &whole}) {
		type->Strength = 100;
	}
	tower.Strength = 640;
	man.Strength = 200;
	CCINIClass ini;
	ini.WriteString("D3TWEAK", "InitialStrength", "60");
	ini.WriteString("D3TCAP", "InitialStrength", "500");
	ini.WriteString("D3TTOWER", "InitialStrength", "200");
	ini.WriteString("D3TVAT", "InitialStrength.Cloning", "25%, 75%");
	ini.WriteString("D3TVAT2", "InitialStrength.Cloning", "0.5");
	Series(Library::Id::Delta3);
	for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&weak, &capped, &whole, &tower, &vat, &fixed, &man}) {
		Library::Read_Techno_Type(type, &ini);
	}
	using Library::Delta3::Initial_Strength;
	CheckIs("delta3: InitialStrength", Initial_Strength(&weak), 60);
	CheckIs("delta3: InitialStrength, at most Strength", Initial_Strength(&capped), 100);
	CheckIs("delta3: no key, Strength", Initial_Strength(&whole), 100);

	HouseTypeClass & country = *new HouseTypeClass("D3TLAND"); // kept
	HouseClass & house = *new HouseClass; // kept
	house.Type = &country;
	FakeBuilding & built = *new FakeBuilding(&tower, &house); // kept
	Check("delta3: a building starts at InitialStrength", built.Health == 200 && built.EstimatedHealth == 200);

	FakeBuilding & tank = *new FakeBuilding; // kept
	FakeInfantry & copy = *new FakeInfantry; // kept
	copy.Type = &man;
	tank.Type = &vat;
	bool within = true;
	for (int i = 0; i < 8; ++i) {
		copy.Health = 7;
		Library::Delta3::Cloned_Strength(&tank, &copy);
		within = within && copy.Health >= 50 && copy.Health <= 150 && copy.EstimatedHealth == copy.Health;
	}
	Check("delta3: a clone between a quarter and three quarters", within);
	tank.Type = &fixed;
	Library::Delta3::Cloned_Strength(&tank, &copy);
	CheckIs("delta3: a clone at half", copy.Health, 100);
	tank.Type = &tower;
	copy.Health = 7;
	Library::Delta3::Cloned_Strength(&tank, &copy);
	CheckIs("delta3: no key, the copy as made", copy.Health, 7);

	Series(Library::Id::Delta2);
	CheckIs("delta2: Strength", Initial_Strength(&weak), 100);
	tank.Type = &fixed;
	Library::Delta3::Cloned_Strength(&tank, &copy);
	CheckIs("delta2: the copy as made", copy.Health, 7);
	tank.Type = nullptr;
}

void TestBursts(Things & t)
{
	UnitTypeClass & bursting = *new UnitTypeClass("D3TBURST"); // kept
	UnitTypeClass & plain = *new UnitTypeClass("D3TPLN");      // kept
	UnitTypeClass & tank = *new UnitTypeClass("D3TTANK3");     // kept
	WeaponTypeClass & gun = Weapon("D3TBGUN", t.Ground, t.Harmful);
	for (UnitTypeClass * type : {&bursting, &plain}) {
		type->Weapon[0].WeaponType = &gun;
		type->Weapon[0].FLH = CoordStruct{100, 50, 10};
		type->EliteWeapon[0].WeaponType = &gun;
		type->EliteWeapon[0].FLH = CoordStruct{100, 50, 10};
	}
	CCINIClass & art = CCINIClass::INI_Art;
	art.WriteString("D3TBURST", "PrimaryFireFLH.Burst0", "30,0,5");
	art.WriteString("D3TBURST", "PrimaryFireFLH.Burst1", "100,50,10");
	art.WriteString("D3TBURST", "ElitePrimaryFireFLH.Burst1", "7,8,9");
	art.WriteString("D3TBURST", "PrimaryFireFLH.Burst3", "1,1,1"); // after a gap: not read
	CCINIClass ini;
	Arm(t, bursting, tank);
	Series(Library::Id::Delta3);
	for (UnitTypeClass * type : {&bursting, &plain, &tank}) {
		Library::Read_Techno_Type(type, &ini);
	}
	using Library::Delta3::Burst_FLH;
	CoordStruct flh{};
	t.Unit.CurrentBurstIndex = 0;
	Check("delta3: the first shot's offset", Burst_FLH(&t.Unit, 0, &flh) && Same(flh, CoordStruct{30, 0, 5}));
	t.Unit.CurrentBurstIndex = 1;
	Check("delta3: the second shot's offset", Burst_FLH(&t.Unit, 0, &flh) && Same(flh, CoordStruct{100, 50, 10}));
	t.Unit.CurrentBurstIndex = 3;
	Check("delta3: none past a gap", !Burst_FLH(&t.Unit, 0, &flh));
	Check("delta3: none for the secondary", !Burst_FLH(&t.Unit, 1, &flh));
	t.Unit.Veterancy = VeterancyStruct(2.0f);
	t.Unit.CurrentBurstIndex = 1;
	Check("delta3: the elite offset", Burst_FLH(&t.Unit, 0, &flh) && Same(flh, CoordStruct{7, 8, 9}));
	t.Unit.CurrentBurstIndex = 0;
	Check("delta3: the elite falls back to the plain", Burst_FLH(&t.Unit, 0, &flh) && Same(flh, CoordStruct{30, 0, 5}));
	t.Unit.Veterancy = VeterancyStruct(0.0f);

	// Through GetFLH: the second shot's own offset is not mirrored, so it
	// leaves where the same FLH does on a first shot.
	CoordStruct const zero{0, 0, 0};
	CoordStruct first;
	CoordStruct second;
	CoordStruct mirrored;
	ILocomotion * const lent = t.Unit.Locomotor;
	t.Unit.Locomotor = nullptr; // the stand-in has no draw matrix to turn by
	t.Unit.Type = &plain;
	t.Unit.CurrentBurstIndex = 0;
	t.Unit.TechnoClass::GetFLH(&first, 0, zero);
	t.Unit.CurrentBurstIndex = 1;
	t.Unit.TechnoClass::GetFLH(&mirrored, 0, zero);
	t.Unit.Type = &bursting;
	t.Unit.TechnoClass::GetFLH(&second, 0, zero);
	Check("delta3: gamemd mirrors the second shot", !Same(first, mirrored));
	Check("delta3: the burst offset, not mirrored", Same(second, first));
	Series(Library::Id::Delta2);
	t.Unit.TechnoClass::GetFLH(&second, 0, zero);
	Check("delta2: mirrored as gamemd", Same(second, mirrored));
	t.Unit.CurrentBurstIndex = 0;
	t.Unit.Type = &plain;
	t.Unit.Locomotor = lent;
}

} // namespace

int main()
{
	World world;
	Things * const things = new Things;
	TestFallback(*things);
	TestNaval(*things);
	TestStrength();
	TestBursts(*things);
	Library::Clear();
	things->Unit.Limbo();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
