// Library Gamma 6 (Ares 0.7): [Animation] MakeInfantryOwner= on the
// generic infantry death animations (InfantryExplode, FlamingInfantry,
// InfantryElectrocuted, InfantryHeadPop, InfantryNuked, InfantryVirus,
// InfantryMutate, InfantryBrute); invoker keeps gamemd's owner. Ares 0.8:
// civilian (the first Civilian house) and special (the Special country's
// house); neutral the Neutral country's house. The hooks (InfantryClass's
// death, each animation it makes) are checked by the code review.

#include "w10a_world.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "object/pointerexpirednotification.h"
#include "side/sideclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

bool Alive(AbstractClass const * object)
{
	DynamicVectorClass<AbstractClass *> const & listeners = PointerExpiredNotification::NotifyInvalidObject.Array;
	for (int i = 0; i < listeners.Count; ++i) {
		if (listeners.Items[i] == object) {
			return true;
		}
	}
	return false;
}

struct Cleanup
{
	int Anims = AnimClass::Array.Count;
	~Cleanup()
	{
		while (AnimClass::Array.Count > Anims) {
			AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
			--AnimClass::Array.Count;
			if (Alive(anim)) {
				delete anim;
			}
		}
	}
};

AnimTypeClass & Anim(char const * id, int makeInfantry)
{
	AnimTypeClass & type = *new AnimTypeClass; // kept, as the other tests' types
	std::strcpy(type.ID, id);
	type.End = 10;
	type.LoopEnd = 8;
	type.Rate = 1;
	type.MakeInfantry = makeInfantry;
	return type;
}

} // namespace

int main()
{
	static World world;
	Cleanup cleanup;
	AnimTypeClass & explode = Anim("G6EXPLODE", 0);
	AnimTypeClass & plain = Anim("G6PLAINDEATH", 0);
	AnimTypeClass & civil = Anim("G6CIVDEATH", 0);
	AnimTypeClass & special = Anim("G6SPECDEATH", 0);
	AnimTypeClass & neutral = Anim("G6NEUDEATH", 0);
	AnimTypeClass & victim = Anim("G6VICDEATH", 0);
	CCINIClass art;
	art.WriteString("G6EXPLODE", "MakeInfantryOwner", "killer");
	art.WriteString("G6CIVDEATH", "MakeInfantryOwner", "civilian");
	art.WriteString("G6SPECDEATH", "MakeInfantryOwner", "Special");
	art.WriteString("G6NEUDEATH", "MakeInfantryOwner", "neutral");
	art.WriteString("G6VICDEATH", "MakeInfantryOwner", "victim");

	HouseTypeClass & soviet = *new HouseTypeClass("G6OWNSOVIET"); // kept
	HouseTypeClass & villagers = *new HouseTypeClass("G6OWNVILLAGE"); // kept
	HouseTypeClass & neutralLand = *new HouseTypeClass("Neutral"); // kept
	HouseTypeClass & specialLand = *new HouseTypeClass("Special"); // kept
	SideClass sides[2];
	std::strcpy(sides[0].ID, "Soviet");
	std::strcpy(sides[1].ID, "Civilian");
	SideClass * sideItems[2] = {&sides[0], &sides[1]};
	LentArray<SideClass *> lentSides(SideClass::Array, sideItems, 2);
	soviet.SideIndex = 0;
	villagers.SideIndex = 1;
	neutralLand.SideIndex = 1;
	specialLand.SideIndex = 1;
	HouseClass killer;
	HouseClass dead;
	HouseClass village;
	HouseClass neutralHouse;
	HouseClass specialHouse;
	killer.Type = &soviet;
	dead.Type = &soviet;
	village.Type = &villagers;
	neutralHouse.Type = &neutralLand;
	specialHouse.Type = &specialLand;
	HouseClass * houses[5] = {&killer, &dead, &village, &neutralHouse, &specialHouse};
	HouseClass ** const oldItems = HouseClass::ArrayItems;
	int const oldCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 5;

	CoordStruct const where{5 * 256, 5 * 256, 0};
	auto const own = [&](AnimTypeClass & type) {
		AnimClass * const anim = new AnimClass(&type, where, 0, 1, 0x600u, 0, false);
		return Library::Gamma6::Own_Death_Anim(anim, nullptr, &killer, &dead)->Owner;
	};

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	for (AnimTypeClass * type : {&explode, &plain, &civil, &special, &neutral, &victim}) {
		Library::Read_Anim_Type(type, &art);
	}
	Check("gamma5: gamemd's owner", own(explode) == nullptr);
	Check("gamma5: civilian is no value", Library::Gamma1::Make_Infantry_Owner(&civil) == Library::Gamma1::MakeOwner::Invoker);
	Check("gamma5: neutral, the first Civilian house",
		Library::Gamma1::Infantry_Owner(&neutral, nullptr, &killer, &dead) == &village);

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	for (AnimTypeClass * type : {&explode, &plain, &civil, &special, &neutral, &victim}) {
		Library::Read_Anim_Type(type, &art);
	}
	Check("gamma6: killer", own(explode) == &killer);
	Check("gamma6: victim", own(victim) == &dead);
	Check("gamma6: not given (invoker), gamemd's owner", own(plain) == nullptr);
	Check("gamma6: civilian, the first Civilian house", own(civil) == &village);
	Check("gamma6: special, the Special country's", own(special) == &specialHouse);
	Check("gamma6: neutral, the Neutral country's", own(neutral) == &neutralHouse);
	AnimTypeClass & nobody = Anim("G6NOBODY", -1);
	art.WriteString("G6NOBODY", "MakeInfantryOwner", "killer");
	Library::Read_Anim_Type(&nobody, &art);
	Check("gamma6: an animation that makes nobody, gamemd's", own(nobody) == nullptr);
	Check("gamma6: no animation", Library::Gamma6::Own_Death_Anim(nullptr, nullptr, &killer, &dead) == nullptr);
	Library::Clear();

	HouseClass::ArrayItems = oldItems;
	HouseClass::ArrayCount = oldCount;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
