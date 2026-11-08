// VERIFIES 0x50B6F0 (HouseClass::IsControlledByCurrentPlayer),
// VERIFIES 0x50B730 (HouseClass::IsControlledByHuman), VERIFIES 0x4F9A50 and
// VERIFIES 0x4F9A90 (HouseClass::IsAlliedWith), VERIFIES 0x502D30
// (HouseClass::FindByCountryIndex) and VERIFIES 0x510F60
// (HouseClass::Index_IsMP). Expected values worked out by hand from the
// pseudocode. The session game mode and the house array are set by the test.
#include "house/houseclass.h"

#include "housetype/housetypeclass.h"
#include "object/objectclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

class OwnedObject : public ObjectClass
{
public:
	explicit OwnedObject(HouseClass * owner) : Owner(owner) {}
	AbstractType WhatAmI() const override { return AbstractType::Unit; }
	HouseClass * GetOwningHouse() const override { return Owner; }
	ObjectTypeClass * GetType() const override { return nullptr; }
	HouseClass * Owner;
};

} // namespace

int main()
{
	HouseClass a;
	HouseClass b;
	HouseClass c;
	a.ArrayIndex = 0;
	b.ArrayIndex = 1;
	c.ArrayIndex = -1;
	a.Allies = 1u << 1;

	// IsAlliedWith(HouseClass const *)
	Check("allied by bit", a.IsAlliedWith(&b));
	Check("alliance is one way", !b.IsAlliedWith(&a));
	Check("allied with itself", a.IsAlliedWith(&a));
	Check("not allied with null", !a.IsAlliedWith(static_cast<HouseClass const *>(nullptr)));
	Check("index -1 is never allied", !a.IsAlliedWith(&c));
	Check("index -1 still allied with itself", c.IsAlliedWith(&c));
	HouseClass sameIndex;
	sameIndex.ArrayIndex = 0;
	Check("same index counts as the same house", a.IsAlliedWith(&sameIndex));
	HouseClass high;
	high.ArrayIndex = 33;
	Check("quirk: index 33 tests bit 1", a.IsAlliedWith(&high));
	high.ArrayIndex = 34;
	Check("quirk: index 34 tests bit 2", !a.IsAlliedWith(&high));

	// IsAlliedWith(ObjectClass const *)
	OwnedObject ofB(&b);
	OwnedObject ofA(&a);
	OwnedObject ownerless(nullptr);
	Check("allied with an ally's object", a.IsAlliedWith(&ofB));
	Check("allied with own object", a.IsAlliedWith(&ofA));
	Check("not allied with an enemy's object", !b.IsAlliedWith(&ofA));
	Check("object without owner", !a.IsAlliedWith(&ownerless));
	Check("null object", !a.IsAlliedWith(static_cast<ObjectClass const *>(nullptr)));

	// IsControlledByCurrentPlayer / IsControlledByHuman
	HouseClass human;
	human.IsHumanPlayer = true;
	HouseClass controlled;
	controlled.IsInPlayerControl = true;
	HouseClass ai;

	SessionClass::Instance.GameMode = 0; // campaign
	HouseClass::CurrentPlayer = &ai;
	Check("campaign: human player is controlled", human.IsControlledByCurrentPlayer());
	Check("campaign: in player control is controlled", controlled.IsControlledByCurrentPlayer());
	Check("campaign: ai is not, even as CurrentPlayer", !ai.IsControlledByCurrentPlayer());
	Check("campaign: human", human.IsControlledByHuman());
	Check("campaign: in player control counts as human", controlled.IsControlledByHuman());
	Check("campaign: ai is not human", !ai.IsControlledByHuman());

	SessionClass::Instance.GameMode = 1; // anything but campaign
	HouseClass::CurrentPlayer = &ai;
	Check("multiplayer: only CurrentPlayer is controlled", ai.IsControlledByCurrentPlayer());
	Check("multiplayer: a human house elsewhere is not", !human.IsControlledByCurrentPlayer());
	Check("multiplayer: human flag", human.IsControlledByHuman());
	Check("multiplayer: player control alone is not human", !controlled.IsControlledByHuman());
	HouseClass::CurrentPlayer = nullptr;
	SessionClass::Instance.GameMode = 0;

	// FindByCountryIndex
	HouseTypeClass countryA;
	HouseTypeClass countryB;
	countryA.ArrayIndex = 5;
	countryB.ArrayIndex = 7;
	a.Type = &countryA;
	b.Type = &countryB;
	HouseClass * houses[] = {&a, &b};
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 2;
	Check("find country 7", HouseClass::FindByCountryIndex(7) == &b);
	Check("find country 5", HouseClass::FindByCountryIndex(5) == &a);
	Check("find missing country", HouseClass::FindByCountryIndex(9) == nullptr);
	HouseClass::ArrayCount = 0;
	Check("find in empty array", HouseClass::FindByCountryIndex(5) == nullptr);
	HouseClass::ArrayItems = nullptr;

	// Index_IsMP
	Check("below PlayerAtA", !HouseClass::Index_IsMP(4474));
	Check("PlayerAtA", HouseClass::Index_IsMP(4475));
	Check("PlayerAtH", HouseClass::Index_IsMP(4482));
	Check("above PlayerAtH", !HouseClass::Index_IsMP(4483));
	Check("ordinary index", !HouseClass::Index_IsMP(0));

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
