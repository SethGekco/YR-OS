// Wave 21b (middle range): HouseClass's alliance changes by an object's
// owner (house/houseowner). Expected values by hand from the disassembly:
// the owner is the object's slot 15 (GetOwningHouse), then MakeAlly /
// MakeEnemy (0x4F9B70 / 0x4F9F90, verified by w11m tests) as
// w11m_houseevents_test and w16m_houseini_test call them; a null object
// changes nothing. Four houses of indices 0 .. 3 are lent to HouseClass's
// array; the objects are a test class whose owner is set by hand.
// VERIFIES 0x502100
// VERIFIES 0x502130
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "abstract/abstractclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

World * worldPointer = nullptr;

unsigned Bit(int index) { return 1u << index; }

struct Four
{
	Four()
	{
		for (int i = 0; i < 4; ++i) {
			House[i].Type = &Country[i];
			House[i].ArrayIndex = i;
			Items[i] = &House[i];
		}
		SavedItems = HouseClass::ArrayItems;
		SavedCount = HouseClass::ArrayCount;
		HouseClass::ArrayItems = Items;
		HouseClass::ArrayCount = 4;
		HouseClass::CurrentPlayer = &House[0];
		SessionClass::Instance.GameMode = 0;
		Unsorted::ScenarioInit = 0;
	}
	~Four()
	{
		HouseClass::CurrentPlayer = nullptr;
		HouseClass::ArrayItems = SavedItems;
		HouseClass::ArrayCount = SavedCount;
	}
	HouseTypeClass Country[4];
	HouseClass House[4];
	HouseClass * Items[4];
	HouseClass ** SavedItems;
	int SavedCount;
};

// An object owned by `Owner` (slot 15).
struct Owned final : AbstractClass
{
	HouseClass * Owner = nullptr;
	AbstractType WhatAmI() const override { return AbstractType::None; }
	HouseClass * GetOwningHouse() const override { return Owner; }
};

void TestAlly()
{
	worldPointer->Reset();
	Four four;
	Owned object;
	object.Owner = &four.House[2];
	four.House[0].MakeAllyOfOwner(&object, false);
	Check("ally: the owner's bit", four.House[0].Allies == Bit(2));
	object.Owner = &four.House[3];
	four.House[0].MakeAllyOfOwner(nullptr, false);
	Check("ally: no object, nothing", four.House[0].Allies == Bit(2));
	four.House[0].MakeAllyOfOwner(&object, false);
	Check("ally: a second owner", four.House[0].Allies == (Bit(2) | Bit(3)));
}

void TestEnemy()
{
	worldPointer->Reset();
	Four four;
	HouseClass & a = four.House[0];
	HouseClass & b = four.House[1];
	a.Allies = Bit(1) | Bit(2);
	b.Allies = Bit(0);
	a.AngerNodes.AddItem(AngerStruct{&b, 5});
	Owned object;
	object.Owner = &b;
	a.MakeEnemyOfOwner(nullptr, false);
	Check("enemy: no object, nothing", a.Allies == (Bit(1) | Bit(2)) && b.Allies == Bit(0)
		&& a.AngerNodes.Items[0].AngerLevel == 5);
	a.MakeEnemyOfOwner(&object, false);
	// As MakeEnemy(1) in w16m_houseini_test: both ways, and angrier.
	Check("enemy: the alliance goes both ways", a.Allies == Bit(2) && b.Allies == 0);
	Check("enemy: angrier", a.AngerNodes.Count == 1 && a.AngerNodes.Items[0].AngerLevel == 6);
}

} // namespace

int main()
{
	RulesToTheEnd(); // the type destructors announce themselves to the rules
	static World theWorld;
	worldPointer = &theWorld;
	TestAlly();
	TestEnemy();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
