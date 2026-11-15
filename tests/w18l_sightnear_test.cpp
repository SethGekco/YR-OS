// The ground layer's objects that sight a place seen again (wave 18, lower
// range): DisplayClass::SeeGroundObjectsNear.
//
// Expected values by hand from the disassembly, on the wave 10a world: the
// distances are whole (3-4-5 and 5-12-13 triangles) or truncated (the
// square root of 2 is 1).
// VERIFIES 0x4AE0B0
#include "w10a_world.h"

#include "display/displayclass.h"
#include "session/sessionclass.h"
#include "unittype/unittypeclass.h"

using namespace W10a;

namespace {

// A techno at a place of the test's, with a type of the test's, that
// notes what slot 72 (See) was told.
class Seer : public FakeTechno
{
public:
	Seer(AbstractType kind, HouseClass * owner, CoordStruct where, int sight) : FakeTechno(kind), Where(where)
	{
		Owner = owner;
		Type.Sight = sight;
	}
	~Seer() { Owner = nullptr; }
	TechnoTypeClass * GetTechnoType() const override { return const_cast<UnitTypeClass *>(&Type); }
	CoordStruct * GetCoords(CoordStruct * coords) const override
	{
		*coords = Where;
		return coords;
	}
	void See(unsigned first, unsigned second) override
	{
		++Seen;
		First = first;
		Second = second;
	}
	CoordStruct Where;
	UnitTypeClass Type;
	int Seen = 0;
	unsigned First = 99;
	unsigned Second = 99;
};

void TestNear()
{
	HouseClass mine;
	HouseClass ally;
	HouseClass other;
	mine.ArrayIndex = 0;
	ally.ArrayIndex = 1;
	other.ArrayIndex = 2;
	ally.Allies = 1u << 0;
	int const oldMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 1; // not a campaign: the current player is the one
	HouseClass * const oldPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &mine;

	CoordStruct const place{1000, 2000, 100};
	// One's own unit 500 away (300, 400, 0), Sight 1: 256 + extra.
	Seer own(AbstractType::Unit, &mine, CoordStruct{1300, 2400, 100}, 1);
	own.DiscoveredByCurrentPlayer = true;
	// One's own, undiscovered, on the place: never.
	Seer hidden(AbstractType::Unit, &mine, place, 9);
	// An ally's building 1,300 away (0, -1,200, 500), Sight 4: 1,024 + extra.
	// The game's square root of 1,690,000 is 1,299.99..., truncated 1,299.
	Seer allyBuilding(AbstractType::Building, &ally, CoordStruct{1000, 800, 600}, 4);
	// An ally's unit and an enemy's building on the place: never.
	Seer allyUnit(AbstractType::Unit, &ally, place, 9);
	Seer enemyBuilding(AbstractType::Building, &other, place, 9);
	// One's own building the square root of 2 away (1.41, truncated 1),
	// Sight 0.
	Seer near(AbstractType::Building, &mine, CoordStruct{1001, 2001, 100}, 0);
	near.DiscoveredByCurrentPlayer = true;
	ObjectClass * items[7] = {&own, &hidden, nullptr, &allyBuilding, &allyUnit, &enemyBuilding, &near};
	LayerClass & ground = LayerArray[2];
	ObjectClass ** const oldItems = ground.Items;
	int const oldCount = ground.Count;
	int const oldCapacity = ground.Capacity;
	ground.Items = items;
	ground.Count = 7;
	ground.Capacity = 7;
	RulesClass::Instance->AllyReveal = true;

	// extra 276: the ally's building at 1,299 <= 1,300; one's own unit at
	// 500 <= 532; the near building at 1 <= 276.
	DisplayClass::SeeGroundObjectsNear(place, 276);
	Check("near: one's own unit sees (0, 0)", own.Seen == 1 && own.First == 0 && own.Second == 0);
	Check("near: the ally's building sees (0, 0)", allyBuilding.Seen == 1 && allyBuilding.First == 0
		&& allyBuilding.Second == 0);
	Check("near: one's own building", near.Seen == 1);
	Check("near: the undiscovered, the ally's unit, the enemy's building: none", hidden.Seen == 0 && allyUnit.Seen == 0
		&& enemyBuilding.Seen == 0);

	// extra 275: the ally's building at 1,299 <= 1,299 still sees; 274: not.
	DisplayClass::SeeGroundObjectsNear(place, 275);
	Check("near: the game's square root short of 1,300", allyBuilding.Seen == 2 && own.Seen == 2);
	allyBuilding.Seen = 1;
	own.Seen = 1;
	near.Seen = 1;
	DisplayClass::SeeGroundObjectsNear(place, 274);
	Check("near: one short for the ally", allyBuilding.Seen == 1 && own.Seen == 2);
	// extra 244: one's own unit at 500 <= 500; 243: not.
	DisplayClass::SeeGroundObjectsNear(place, 244);
	Check("near: the unit at its edge", own.Seen == 3);
	DisplayClass::SeeGroundObjectsNear(place, 243);
	Check("near: the unit one short", own.Seen == 3);
	// extra 1: the square root of 2 truncates to 1 <= 1; extra 0: not.
	Check("near: the truncated distance", near.Seen == 4);
	DisplayClass::SeeGroundObjectsNear(place, 1);
	Check("near: 1 <= 1", near.Seen == 5);
	DisplayClass::SeeGroundObjectsNear(place, 0);
	Check("near: 1 > 0", near.Seen == 5);
	// A negative extra: one's own unit with Sight 1 and extra -100 reaches 156.
	own.Where = CoordStruct{1000 + 156, 2000, 100};
	DisplayClass::SeeGroundObjectsNear(place, -100);
	Check("near: a negative extra", own.Seen == 4);

	// Without AllyReveal the ally's building does not see.
	RulesClass::Instance->AllyReveal = false;
	DisplayClass::SeeGroundObjectsNear(place, 100000);
	Check("near: no AllyReveal", allyBuilding.Seen == 1 && own.Seen == 5);

	ground.Items = oldItems;
	ground.Count = oldCount;
	ground.Capacity = oldCapacity;
	HouseClass::CurrentPlayer = oldPlayer;
	SessionClass::Instance.GameMode = oldMode;
}

} // namespace

int main()
{
	static World world;
	TestNear();
	if (failures == 0) {
		std::printf("w18l_sightnear: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
