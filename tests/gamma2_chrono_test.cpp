// Library Gamma 2 (Ares 0.2): Type=ChronoSphere's keys as its warp reads
// them (Warp_Sphere, Chrono_Anim, Chrono_Anim_Height, Chrono_Blast,
// Chrono_Reach, Chrono_Covers, Chrono_Leaves, Chrono_Kills,
// Chrono_Curtained).

#include "w12n_common.h"
#include "fakes.h"

#include "animtype/animtypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <vector>

using namespace W12n;

namespace {

SuperWeaponTypeClass & Super(char const * id, int kind)
{
	SuperWeaponTypeClass & type = *new SuperWeaponTypeClass(id); // kept, as the other tests' types
	type.Type = kind;
	return type;
}

void TestChrono()
{
	SuperWeaponTypeClass & plain = Super("G2CPLAIN", 3);
	SuperWeaponTypeClass & keyed = Super("G2CKEYED", 3);
	SuperWeaponTypeClass & warp = Super("G2CWARP", 4);
	CCINIClass ini;
	ini.WriteString("G2CKEYED", "SW.Animation", "G2CPLACE");
	ini.WriteString("G2CKEYED", "SW.AnimationHeight", "30");
	ini.WriteString("G2CKEYED", "SW.Range", "2");
	ini.WriteString("G2CKEYED", "SW.AffectsHouse", "enemies");
	ini.WriteString("G2CKEYED", "Chronosphere.BlastSrc", "G2CSRC");
	ini.WriteString("G2CKEYED", "Chronosphere.BlastDest", "G2CDEST");
	ini.WriteString("G2CKEYED", "Chronosphere.KillOrganic", "no");
	ini.WriteString("G2CKEYED", "Chronosphere.KillTeleporters", "yes");
	ini.WriteString("G2CKEYED", "Chronosphere.AffectsIronCurtain", "yes");
	ini.WriteString("G2CKEYED", "Chronosphere.AffectsUnwarpable", "no");
	auto const read = [&]() {
		for (SuperWeaponTypeClass * type : {&plain, &keyed, &warp}) {
			Library::Read_Super_Weapon_Type(type, &ini);
		}
	};
	HouseClass & house = *new HouseClass; // kept
	HouseClass & foe = *new HouseClass;
	house.ArrayIndex = 14;
	foe.ArrayIndex = 15;
	std::vector<SuperClass *> supers;
	for (int i = 0; i < SuperWeaponTypeClass::Array.Count; ++i) {
		SuperClass * const super = new SuperClass{}; // kept
		super->Type = SuperWeaponTypeClass::Array.Items[i];
		super->Owner = &house;
		house.Supers.AddItem(super);
		supers.push_back(super);
	}
	SuperClass * const sphereKeyed = supers[keyed.ArrayIndex];
	SuperClass * const warping = supers[warp.ArrayIndex];
	UnitTypeClass & tank = *new UnitTypeClass("G2CTANK"); // kept
	tank.Warpable = true;
	UnitTypeClass & legion = *new UnitTypeClass("G2CLEGION");
	legion.Teleporter = true;
	legion.Organic = true;
	legion.Warpable = false;
	FakeTechno enemy(AbstractType::Unit);
	FakeTechno own(AbstractType::Unit);
	FakeTechno odd(AbstractType::Unit);
	Place(enemy, Centre(5, 5));
	Place(own, Centre(5, 6));
	Place(odd, Centre(6, 5));
	enemy.TypePtr = &tank;
	own.TypePtr = &tank;
	odd.TypePtr = &legion;
	enemy.Owner = &foe;
	own.Owner = &house;
	odd.Owner = &foe;
	AnimTypeClass * const rulesAnim = AnimTypeClass::FindOrAllocate("G2CRULES");
	using namespace Library::Gamma2;

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	read();
	SuperClass * dependent = nullptr;
	Check("gamma1: nothing", Warp_Sphere(warping) == nullptr && Chrono_Anim(sphereKeyed, rulesAnim) == rulesAnim
		&& Chrono_Reach(warping) == -1 && !Chrono_Leaves(warping, &enemy) && Chrono_Kills(warping, &legion, true)
		&& Chrono_Curtained(warping, true));

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	read();
	Library::Gamma2::Post_Dependent(sphereKeyed, 4);
	Library::Gamma2::Pre_Dependent(&house, dependent);
	Check("the warp reads the chronosphere aimed", dependent == sphereKeyed && Warp_Sphere(warping) == &keyed);
	Check("SW.Animation=, SW.AnimationHeight=", Chrono_Anim(sphereKeyed, rulesAnim) == AnimTypeClass::FindOrAllocate("G2CPLACE")
		&& Chrono_Anim_Height(&keyed, 5) == 30 && Chrono_Anim_Height(&plain, 5) == 5
		&& Chrono_Anim(supers[plain.ArrayIndex], rulesAnim) == rulesAnim);
	Check("Chronosphere.BlastSrc=, .BlastDest=", Chrono_Blast(warping, false, rulesAnim) == AnimTypeClass::FindOrAllocate("G2CSRC")
		&& Chrono_Blast(warping, true, rulesAnim) == AnimTypeClass::FindOrAllocate("G2CDEST"));
	Check("SW.Range=2: two cells each way, a circle", Chrono_Reach(warping) == 2 && Chrono_Covers(warping, CellStruct{2, 0})
		&& !Chrono_Covers(warping, CellStruct{2, 1}));
	Check("SW.AffectsHouse=enemies: the own left", !Chrono_Leaves(warping, &enemy) && Chrono_Leaves(warping, &own));
	Check("AffectsUnwarpable=no: a Warpable=no type left", Chrono_Leaves(warping, &odd));
	Check("KillOrganic=no, KillTeleporters=yes", !Chrono_Kills(warping, &tank, true) && Chrono_Kills(warping, &legion, false));
	Check("AffectsIronCurtain=yes", !Chrono_Curtained(warping, true));
	int height = 0;
	SuperClass first{};
	first.Type = &keyed;
	first.Owner = &house;
	Check("End_Fire plays nothing for the first click", Type_Anim(&first, AnimTypeClass::FindOrAllocate("G2CPLACE"), true, height) == nullptr);

	Library::Gamma2::Post_Dependent(supers[plain.ArrayIndex], 4);
	Library::Gamma2::Pre_Dependent(&house, dependent);
	Check("no keys: gamemd's", Warp_Sphere(warping) == &plain && Chrono_Blast(warping, true, rulesAnim) == rulesAnim
		&& Chrono_Reach(warping) == -1 && !Chrono_Leaves(warping, &own) && !Chrono_Leaves(warping, &odd)
		&& Chrono_Kills(warping, &legion, true) && !Chrono_Kills(warping, &legion, false) && Chrono_Curtained(warping, true));

	Library::Clear();
	for (SuperClass * super : supers) {
		super->Type = nullptr;
		super->Owner = nullptr;
	}
	house.Supers.Count = 0;
}

} // namespace

int main()
{
	static World world;
	TestChrono();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
