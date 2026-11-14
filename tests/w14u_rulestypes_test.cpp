// RulesClass::LoadTypesFromINI (wave 14b, upper range): every type of every
// list reads its own section, the lists in the executable's order (the
// animations from the art INI), the weapons work out their speeds after
// the warheads, and the 32 mission controls take their indices and read
// their sections. Expected values by hand from the disassembly of
// 0x679A10. The types are recorders of each class (slot 25 overridden).
// VERIFIES 0x679A10
#include "aircrafttype/aircrafttypeclass.h"
#include "w12a_typerules.h"
#include "animtype/animtypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "mission/missioncontrolclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "particle/particlesystemtypeclass.h"
#include "particle/particletypeclass.h"
#include "rules/rulesclass.h"
#include "smudge/smudgetypeclass.h"
#include "super/superweapontypeclass.h"
#include "terraintype/terraintypeclass.h"
#include "trajectory/ballistics.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"
#include "voxelanim/voxelanimtypeclass.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

struct Read
{
	std::string Tag;
	INIClass * Ini;
};
std::vector<Read> reads;

// A type of `Base` whose own section reader (slot 25) records its tag and
// the INI it was given, and runs `Then` once.
template<class Base>
struct Rec final : Base
{
	explicit Rec(char const * tag) : Tag(tag) {}
	bool LoadFromINI(INIClass * ini) override
	{
		reads.push_back(Read{Tag, ini});
		if (Then != nullptr) {
			void (*then)() = Then;
			Then = nullptr;
			then();
		}
		return true;
	}
	char const * Tag;
	void (*Then)() = nullptr;
};

Rec<AnimTypeClass> * lateAnim = nullptr;

void AddLateAnim()
{
	AnimTypeClass::Array.AddItem(lateAnim);
}

template<class Type>
void Put(DynamicVectorClass<Type *> & array, Type * type)
{
	array.AddItem(type);
}

template<class Type>
void Take(DynamicVectorClass<Type *> & array, Type * type)
{
	array.RemoveItem(array.FindItemIndex(type));
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	// Never freed: the rules' destructor tidies the game's lists.
	RulesClass & rules = *new RulesClass;
	RulesClass::Instance = &rules;
	rules.Gravity = 6;

	Rec<HouseTypeClass> country("country");
	Rec<SuperWeaponTypeClass> super("super");
	Rec<AnimTypeClass> anim("anim");
	Rec<AnimTypeClass> anim2("late anim");
	Rec<BuildingTypeClass> building("building");
	Rec<AircraftTypeClass> aircraft("aircraft");
	Rec<UnitTypeClass> unit("unit");
	Rec<InfantryTypeClass> infantry("infantry");
	Rec<WeaponTypeClass> weapon("weapon");
	Rec<WeaponTypeClass> weapon2("weapon 2");
	Rec<BulletTypeClass> bullet("bullet");
	Rec<WarheadTypeClass> warhead("warhead");
	Rec<TerrainTypeClass> terrain("terrain");
	Rec<SmudgeTypeClass> smudge("smudge");
	Rec<OverlayTypeClass> overlay("overlay");
	Rec<ParticleTypeClass> particle("particle");
	Rec<ParticleSystemTypeClass> system("particle system");
	Rec<VoxelAnimTypeClass> voxel("voxel anim");

	// Counts before (the game's lists start empty in a test).
	int const countries = HouseTypeClass::Array.Count;
	int const weapons = WeaponTypeClass::Array.Count;
	int const anims = AnimTypeClass::Array.Count;

	Put(HouseTypeClass::Array, static_cast<HouseTypeClass *>(&country));
	Put(SuperWeaponTypeClass::Array, static_cast<SuperWeaponTypeClass *>(&super));
	Put(AnimTypeClass::Array, static_cast<AnimTypeClass *>(&anim));
	Put(BuildingTypeClass::Array, static_cast<BuildingTypeClass *>(&building));
	Put(AircraftTypeClass::Array, static_cast<AircraftTypeClass *>(&aircraft));
	Put(UnitTypeClass::Array, static_cast<UnitTypeClass *>(&unit));
	Put(InfantryTypeClass::Array, static_cast<InfantryTypeClass *>(&infantry));
	Put(WeaponTypeClass::Array, static_cast<WeaponTypeClass *>(&weapon));
	Put(WeaponTypeClass::Array, static_cast<WeaponTypeClass *>(&weapon2));
	Put(BulletTypeClass::Array, static_cast<BulletTypeClass *>(&bullet));
	Put(WarheadTypeClass::Array, static_cast<WarheadTypeClass *>(&warhead));
	Put(TerrainTypeClass::Array, static_cast<TerrainTypeClass *>(&terrain));
	Put(SmudgeTypeClass::Array, static_cast<SmudgeTypeClass *>(&smudge));
	Put(OverlayTypeClass::Array, static_cast<OverlayTypeClass *>(&overlay));
	Put(ParticleTypeClass::Array, static_cast<ParticleTypeClass *>(&particle));
	Put(ParticleSystemTypeClass::Array, static_cast<ParticleSystemTypeClass *>(&system));
	Put(VoxelAnimTypeClass::Array, static_cast<VoxelAnimTypeClass *>(&voxel));
	Check("the lists started empty", countries == 0 && weapons == 0 && anims == 0);

	// The first animation adds another while it reads: that one is read
	// too, still from the art INI.
	lateAnim = &anim2;
	anim.Then = &AddLateAnim;

	// The first weapon fires a straight (ROT 0) projectile: its speed is
	// worked out for its range at the rules' gravity. The second has none
	// and keeps its speed.
	bullet.ROT = 0;
	bullet.Floater = false;
	weapon.Projectile = &bullet;
	weapon.Range = 1024;
	weapon.Speed = 0;
	weapon2.Projectile = nullptr;
	weapon2.Speed = 77;

	// The missions: every index -1 before; [Attack] makes it a zombie.
	for (MissionControlClass & control : MissionControlClass::Array) {
		control.ArrayIndex = -1;
		control.Zombie = false;
	}
	CCINIClass ini;
	ini.WriteString("Attack", "Zombie", "yes");

	Check("always true", rules.LoadTypesFromINI(&ini));

	char const * const order[] = {"country", "super", "anim", "late anim", "building", "aircraft", "unit", "infantry",
		"weapon", "weapon 2", "bullet", "warhead", "terrain", "smudge", "overlay", "particle", "particle system",
		"voxel anim"};
	std::size_t const n = sizeof(order) / sizeof(order[0]);
	bool inOrder = reads.size() == n;
	for (std::size_t i = 0; inOrder && i < n; ++i) {
		inOrder = reads[i].Tag == order[i];
	}
	Check("every type read once, in the lists' order", inOrder);
	bool inis = reads.size() == n;
	for (std::size_t i = 0; inis && i < n; ++i) {
		bool const art = reads[i].Tag == "anim" || reads[i].Tag == "late anim";
		inis = reads[i].Ini == (art ? static_cast<INIClass *>(&CCINIClass::INI_Art) : static_cast<INIClass *>(&ini));
	}
	Check("the animations from the art INI, the rest from the rules", inis);
	Check("weapon speed worked out", weapon.Speed == Ballistics::SpeedForRange(1024, 6.0) && weapon.Speed > 0);
	Check("weapon without a projectile keeps its speed", weapon2.Speed == 77);

	bool indices = true;
	for (int i = 0; i < MissionControlClass::Count; ++i) {
		indices = indices && MissionControlClass::Array[i].ArrayIndex == i;
	}
	Check("missions indexed", indices);
	int const attack = MissionControlClass::FindIndex("Attack");
	Check("[Attack] read", attack >= 0 && MissionControlClass::Array[attack].Zombie);
	bool others = true;
	for (int i = 0; i < MissionControlClass::Count; ++i) {
		if (i != attack) {
			others = others && !MissionControlClass::Array[i].Zombie;
		}
	}
	Check("the other missions unchanged", others);

	Take(HouseTypeClass::Array, static_cast<HouseTypeClass *>(&country));
	Take(SuperWeaponTypeClass::Array, static_cast<SuperWeaponTypeClass *>(&super));
	Take(AnimTypeClass::Array, static_cast<AnimTypeClass *>(&anim));
	Take(AnimTypeClass::Array, static_cast<AnimTypeClass *>(&anim2));
	Take(BuildingTypeClass::Array, static_cast<BuildingTypeClass *>(&building));
	Take(AircraftTypeClass::Array, static_cast<AircraftTypeClass *>(&aircraft));
	Take(UnitTypeClass::Array, static_cast<UnitTypeClass *>(&unit));
	Take(InfantryTypeClass::Array, static_cast<InfantryTypeClass *>(&infantry));
	Take(WeaponTypeClass::Array, static_cast<WeaponTypeClass *>(&weapon));
	Take(WeaponTypeClass::Array, static_cast<WeaponTypeClass *>(&weapon2));
	Take(BulletTypeClass::Array, static_cast<BulletTypeClass *>(&bullet));
	Take(WarheadTypeClass::Array, static_cast<WarheadTypeClass *>(&warhead));
	Take(TerrainTypeClass::Array, static_cast<TerrainTypeClass *>(&terrain));
	Take(SmudgeTypeClass::Array, static_cast<SmudgeTypeClass *>(&smudge));
	Take(OverlayTypeClass::Array, static_cast<OverlayTypeClass *>(&overlay));
	Take(ParticleTypeClass::Array, static_cast<ParticleTypeClass *>(&particle));
	Take(ParticleSystemTypeClass::Array, static_cast<ParticleSystemTypeClass *>(&system));
	Take(VoxelAnimTypeClass::Array, static_cast<VoxelAnimTypeClass *>(&voxel));
	weapon.Projectile = nullptr;

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
