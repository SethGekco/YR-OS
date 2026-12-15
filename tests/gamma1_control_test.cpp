// Library Gamma 1 (Ares 0.1), part i3: InfDeathAnim= and [Animation]
// MakeInfantryOwner= (the permanent capture is in w11l_capture_test);
// from Delta 4 on a CreateUnit= animation too.

#include "w10a_world.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "convert/colorscheme.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "object/pointerexpirednotification.h"
#include "side/sideclass.h"
#include "types/warheadtypeclass.h"

#include <cstdio>
#include <cstdlib>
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

// Frees the animations made since (as w11l_capture_test).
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

void TestDeathAnim()
{
	WarheadTypeClass & warhead = *new WarheadTypeClass;
	std::strcpy(warhead.ID, "G1DEATHWH");
	warhead.InfDeath = 4;
	CCINIClass ini;
	ini.WriteString("G1DEATHWH", "InfDeathAnim", "G1DEATHANIM");
	Library::Clear();
	Library::Read_Warhead_Type(&warhead, &ini);
	Check("not chosen: none", Library::Gamma1::Inf_Death_Anim(&warhead, 4) == nullptr);
	Library::Select(Library::Id::Gamma1);
	Library::Read_Warhead_Type(&warhead, &ini);
	int const anims = AnimTypeClass::Array.Count;
	AnimTypeClass * const own = AnimTypeClass::FindOrAllocate("G1DEATHANIM"); // found: made by the read
	Check("the warhead's animation for its InfDeath", AnimTypeClass::Array.Count == anims
		&& Library::Gamma1::Inf_Death_Anim(&warhead, 4) == own);
	Check("another death (a laser fence's, a paradrop's): none", Library::Gamma1::Inf_Death_Anim(&warhead, 5) == nullptr);
	Check("its own animation", Library::Gamma1::Is_Death_Anim(&warhead, own)
		&& !Library::Gamma1::Is_Death_Anim(&warhead, nullptr)
		&& !Library::Gamma1::Is_Death_Anim(nullptr, own));
	CCINIClass none;
	none.WriteString("G1DEATHWH", "Name", "again");
	Library::Read_Warhead_Type(&warhead, &none);
	Check("a read again without it: kept", Library::Gamma1::Inf_Death_Anim(&warhead, 4) == own);
	Library::Clear();
}

void TestOwners(World & world)
{
	Cleanup cleanup;
	AnimTypeClass & invoker = Anim("G1MAKEINV", 0);
	AnimTypeClass & killer = Anim("G1MAKEKIL", 0);
	AnimTypeClass & victim = Anim("G1MAKEVIC", 0);
	AnimTypeClass & neutral = Anim("G1MAKENEU", 0);
	AnimTypeClass & random = Anim("G1MAKERND", 0);
	AnimTypeClass & odd = Anim("G1MAKEODD", 0);
	AnimTypeClass & plain = Anim("G1MAKENOT", -1);
	CCINIClass art;
	art.WriteString("G1MAKEINV", "MakeInfantryOwner", "Invoker");
	art.WriteString("G1MAKEKIL", "MakeInfantryOwner", "killer");
	art.WriteString("G1MAKEVIC", "MakeInfantryOwner", "VICTIM");
	art.WriteString("G1MAKENEU", "MakeInfantryOwner", "neutral");
	art.WriteString("G1MAKERND", "MakeInfantryOwner", "random");
	art.WriteString("G1MAKEODD", "MakeInfantryOwner", "nobody");
	art.WriteString("G1MAKENOT", "MakeInfantryOwner", "killer");

	HouseTypeClass soviet;
	HouseTypeClass civil;
	soviet.SideIndex = 0;
	civil.SideIndex = 1;
	HouseClass a;
	HouseClass b;
	HouseClass c;
	HouseClass civilian;
	a.Type = &soviet;
	b.Type = &soviet;
	c.Type = &soviet;
	civilian.Type = &civil;
	SideClass sides[2];
	std::strcpy(sides[0].ID, "Soviet");
	std::strcpy(sides[1].ID, "Civilian");
	SideClass * sideItems[2] = {&sides[0], &sides[1]};
	LentArray<SideClass *> lentSides(SideClass::Array, sideItems, 2);
	HouseClass * houses[4] = {&a, &b, &c, &civilian};
	HouseClass ** const oldItems = HouseClass::ArrayItems;
	int const oldCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 4;
	ColorScheme * const scheme = new ColorScheme; // kept: the schemes are never destroyed
	char const name[] = "G1MakeOwnerScheme";
	scheme->ID = static_cast<char *>(std::malloc(sizeof name));
	std::strcpy(scheme->ID, name);
	scheme->LightConvert = reinterpret_cast<LightConvertClass *>(&sides[0]); // a mark, never read through
	b.ColorSchemeIndex = ColorScheme::Array.Count - 1;
	a.ColorSchemeIndex = -1;

	Library::Clear();
	for (AnimTypeClass * type : {&invoker, &killer, &victim, &neutral, &random, &odd, &plain}) {
		Library::Read_Anim_Type(type, &art);
	}
	Check("not chosen: the invoker", Library::Gamma1::Infantry_Owner(&killer, &a, &b, &c) == &a);
	Library::Select(Library::Id::Gamma1);
	for (AnimTypeClass * type : {&invoker, &killer, &victim, &neutral, &random, &odd, &plain}) {
		Library::Read_Anim_Type(type, &art);
	}
	Check("invoker (any case)", Library::Gamma1::Infantry_Owner(&invoker, &a, &b, &c) == &a);
	Check("killer", Library::Gamma1::Infantry_Owner(&killer, &a, &b, &c) == &b);
	Check("victim", Library::Gamma1::Infantry_Owner(&victim, &a, &b, &c) == &c);
	Check("neutral: the first Civilian house", Library::Gamma1::Infantry_Owner(&neutral, &a, &b, &c) == &civilian);
	Check("not a value: the invoker", Library::Gamma1::Make_Infantry_Owner(&odd) == Library::Gamma1::MakeOwner::Invoker
		&& Library::Gamma1::Infantry_Owner(&odd, &a, &b, &c) == &a);
	bool any = true;
	for (int i = 0; i < 20; ++i) {
		HouseClass * const picked = Library::Gamma1::Infantry_Owner(&random, &a, &b, &c);
		any = any && (picked == &a || picked == &b || picked == &c || picked == &civilian);
	}
	Check("random: a house of the game", any);

	// On an animation: the house and its colours, only for one that makes
	// infantry.
	CoordStruct const where{5 * 256, 5 * 256, 0};
	AnimClass * const made = new AnimClass(&killer, where, 0, 1, 0x600u, 0, false);
	LightConvertClass * const before = made->LightConvert;
	Library::Gamma1::Own_Mutation(made, &a, &b, &c);
	Check("own: the killer's, its colours", made->Owner == &b
		&& made->LightConvert == reinterpret_cast<LightConvertClass *>(&sides[0]) && before != made->LightConvert);
	AnimClass * const inv = new AnimClass(&invoker, where, 0, 1, 0x600u, 0, false);
	LightConvertClass * const kept = inv->LightConvert;
	Library::Gamma1::Own_Mutation(inv, &a, &b, &c);
	Check("own: a house without a scheme keeps the palette", inv->Owner == &a && inv->LightConvert == kept);
	AnimClass * const none = new AnimClass(&plain, where, 0, 1, 0x600u, 0, false);
	HouseClass * const owner = none->Owner;
	Library::Gamma1::Own_Mutation(none, &a, &b, &c);
	Check("own: none for an animation that makes nobody", none->Owner == owner);
	Library::Gamma1::Own_Mutation(nullptr, &a, &b, &c);

	// Gamma 2 (Ares 0.2): the owner named on a Next= chain's first.
	plain.Next = &invoker;
	AnimClass * const first = new AnimClass(&plain, where, 0, 1, 0x600u, 0, false);
	Library::Gamma1::Own_Mutation(first, &a, &b, &c);
	Check("gamma1: a chain's first owns nothing", first->Owner == owner);
	Library::Select(Library::Id::Gamma2);
	for (AnimTypeClass * type : {&invoker, &killer, &victim, &neutral, &random, &odd, &plain}) {
		Library::Read_Anim_Type(type, &art);
	}
	AnimClass * const chained = new AnimClass(&plain, where, 0, 1, 0x600u, 0, false);
	Library::Gamma1::Own_Mutation(chained, &a, &b, &c);
	Check("gamma2: the chain's first names the owner", chained->Owner == &b);
	plain.Next = &plain;
	AnimClass * const loop = new AnimClass(&plain, where, 0, 1, 0x600u, 0, false);
	Library::Gamma1::Own_Mutation(loop, &a, &b, &c);
	Check("gamma2: a loop that makes nobody: nothing", loop->Owner == owner);
	plain.Next = nullptr;

	// Delta 4 (Phobos 0.4): one with CreateUnit= is owned too; Delta 3 not.
	AnimTypeClass & vehicle = Anim("G1MAKEVEH", -1);
	art.WriteString("G1MAKEVEH", "MakeInfantryOwner", "killer");
	art.WriteString("G1MAKEVEH", "CreateUnit", "G1NOSUCHUNIT");
	Library::Select(Library::Id::Delta3);
	Library::Read_Anim_Type(&vehicle, &art);
	AnimClass * const early = new AnimClass(&vehicle, where, 0, 1, 0x600u, 0, false);
	Library::Gamma1::Own_Mutation(early, &a, &b, &c);
	Check("delta3: a CreateUnit= animation: nothing", early->Owner == owner);
	Library::Select(Library::Id::Delta4);
	Library::Read_Anim_Type(&vehicle, &art);
	AnimClass * const owned = new AnimClass(&vehicle, where, 0, 1, 0x600u, 0, false);
	Library::Gamma1::Own_Mutation(owned, &a, &b, &c);
	Check("delta4: a CreateUnit= animation: the killer's", owned->Owner == &b);
	AnimClass * const bare = new AnimClass(&plain, where, 0, 1, 0x600u, 0, false);
	Library::Gamma1::Own_Mutation(bare, &a, &b, &c);
	Check("delta4: without CreateUnit=: nothing", bare->Owner == owner);
	Library::Clear();
	AnimClass * const out = new AnimClass(&killer, where, 0, 1, 0x600u, 0, false);
	Library::Gamma1::Own_Mutation(out, &a, &b, &c);
	Check("own: not chosen, nothing", out->Owner == nullptr);

	HouseClass::ArrayItems = oldItems;
	HouseClass::ArrayCount = oldCount;
	(void)world;
}

} // namespace

int main()
{
	static World world;
	TestDeathAnim();
	TestOwners(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
