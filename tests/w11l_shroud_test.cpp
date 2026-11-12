// The shroud growing back (wave 11b, lower range).
// VERIFIES 0x4ACAC0 (DisplayClass::GrowShroud (?))
// VERIFIES 0x4ACDA0 (DisplayClass::ShroudCell (?))
// VERIFIES 0x4ADFF0 (DisplayClass::SeeGroundObjects (?))
//
// Expected values by hand from the disassembly, on the wave 10a world (its
// legal cells have 4 < x + y <= 26 and x and y less than 4 apart).
#include "w10a_world.h"

#include "display/displayclass.h"
#include "session/sessionclass.h"

using namespace W10a;

namespace {

unsigned const Mapped = static_cast<unsigned>(AltCellFlag::Mapped);
unsigned const NoFog = static_cast<unsigned>(AltCellFlag::NoFog);
unsigned const ToShroud = static_cast<unsigned>(CellFlag::FlagToShroud);

// A techno that notes what slot 72 (See) was told.
class Seer : public FakeTechno
{
public:
	using FakeTechno::FakeTechno;
	void See(unsigned first, unsigned second) override
	{
		++Seen;
		First = first;
		Second = second;
	}
	int Seen = 0;
	unsigned First = 99;
	unsigned Second = 99;
};

void ClearFlags(World & world)
{
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).AltFlags = 0;
			world.At(x, y).Flags = 0;
		}
	}
}

void Test_ShroudCell(World & world)
{
	ClearFlags(world);
	DisplayClass & map = DisplayClass::Instance;
	// An unmapped cell: nothing.
	world.At(6, 6).AltFlags = NoFog;
	world.At(7, 6).AltFlags = NoFog | Mapped;
	map.ShroudCell(CellStruct{6, 6});
	Check("unmapped: untouched", world.At(6, 6).AltFlags == NoFog && world.At(7, 6).AltFlags == (NoFog | Mapped));

	// A mapped cell loses Mapped and NoFog, its eight neighbours NoFog
	// only.
	world.At(6, 6).AltFlags = NoFog | Mapped | 0x4;
	world.At(5, 5).AltFlags = NoFog | Mapped;
	world.At(8, 8).AltFlags = NoFog | Mapped;
	map.ShroudCell(CellStruct{6, 6});
	Check("mapped: the cell loses Mapped and NoFog", world.At(6, 6).AltFlags == 0x4);
	Check("mapped: a neighbour loses NoFog only", world.At(7, 6).AltFlags == Mapped && world.At(5, 5).AltFlags == Mapped);
	Check("mapped: two cells away untouched", world.At(8, 8).AltFlags == (NoFog | Mapped));

	// An illegal cell: nothing.
	world.At(1, 1).AltFlags = Mapped | NoFog;
	map.ShroudCell(CellStruct{1, 1});
	Check("illegal: untouched", world.At(1, 1).AltFlags == (Mapped | NoFog));
}

void Test_GrowShroud(World & world)
{
	ClearFlags(world);
	DisplayClass & map = DisplayClass::Instance;
	// (5, 5) mapped without NoFog: shrouded, and it takes NoFog from its
	// neighbours. (9, 9) mapped with NoFog: kept unless a shrouded
	// neighbour takes its NoFog. (1, 1) is not legal: not marked.
	world.At(5, 5).AltFlags = Mapped;
	world.At(6, 5).AltFlags = Mapped | NoFog;
	world.At(9, 9).AltFlags = Mapped | NoFog;
	world.At(1, 1).AltFlags = Mapped;
	int const redraws = map.Redraws;
	map.GrowShroud();
	Check("grow: the marked cell is shrouded and unmarked", world.At(5, 5).AltFlags == 0 && (world.At(5, 5).Flags & ToShroud) == 0);
	Check("grow: its neighbour loses NoFog, keeps Mapped", world.At(6, 5).AltFlags == Mapped);
	Check("grow: a cell with NoFog elsewhere is kept", world.At(9, 9).AltFlags == (Mapped | NoFog));
	Check("grow: an illegal cell is not marked", world.At(1, 1).AltFlags == Mapped && (world.At(1, 1).Flags & ToShroud) == 0);
	Check("grow: a redraw (mode 1)", map.Redraws == static_cast<unsigned char>(redraws + 1));
}

void Test_SeeGroundObjects()
{
	DisplayClass & map = DisplayClass::Instance;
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

	Seer own(AbstractType::Unit);
	own.Owner = &mine;
	own.DiscoveredByCurrentPlayer = true;
	Seer hidden(AbstractType::Unit);
	hidden.Owner = &mine;
	Seer ownBuilding(AbstractType::Building);
	ownBuilding.Owner = &mine;
	ownBuilding.DiscoveredByCurrentPlayer = true;
	Seer allyBuilding(AbstractType::Building);
	allyBuilding.Owner = &ally;
	Seer allyUnit(AbstractType::Unit);
	allyUnit.Owner = &ally;
	Seer enemyBuilding(AbstractType::Building);
	enemyBuilding.Owner = &other;
	ObjectClass * items[7] = {&own, &hidden, nullptr, &ownBuilding, &allyBuilding, &allyUnit, &enemyBuilding};
	LayerClass & ground = LayerArray[2];
	ObjectClass ** const oldItems = ground.Items;
	int const oldCount = ground.Count;
	int const oldCapacity = ground.Capacity;
	ground.Items = items;
	ground.Count = 7;
	ground.Capacity = 7;

	RulesClass::Instance->AllyReveal = true;
	map.SeeGroundObjects(false, 5);
	Check("see: one's own discovered unit sees (0, n)", own.Seen == 1 && own.First == 0 && own.Second == 5);
	Check("see: one's own undiscovered unit does not", hidden.Seen == 0);
	Check("see: one's own building too", ownBuilding.Seen == 1 && ownBuilding.First == 0 && ownBuilding.Second == 5);
	Check("see: an ally's building with AllyReveal sees (n, 0)", allyBuilding.Seen == 1 && allyBuilding.First == 5
		&& allyBuilding.Second == 0);
	Check("see: an ally's unit does not", allyUnit.Seen == 0);
	Check("see: an enemy's building does not", enemyBuilding.Seen == 0);

	map.SeeGroundObjects(true, 7);
	Check("see, buildings skipped: the unit only", own.Seen == 2 && own.Second == 7 && ownBuilding.Seen == 1
		&& allyBuilding.Seen == 1);

	RulesClass::Instance->AllyReveal = false;
	map.SeeGroundObjects(false, 3);
	Check("see, no AllyReveal: the ally's building does not", allyBuilding.Seen == 1 && ownBuilding.Seen == 2);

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
	Test_ShroudCell(world);
	Test_GrowShroud(world);
	Test_SeeGroundObjects();
	ClearFlags(world);
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
