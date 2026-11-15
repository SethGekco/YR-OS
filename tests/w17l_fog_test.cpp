// The fog growing back (wave 17b, lower range).
// VERIFIES 0x4ACBC0
// VERIFIES 0x4ACC50
//
// Expected values by hand from the disassembly, on the wave 10a world (its
// legal cells have 4 < x + y <= 26 and x and y less than 4 apart). The fog
// edge pictures a neighbour takes are TacticalClass::GetOcclusion's
// (verified elsewhere), asked again after the call: no cell gains the
// EdgeRevealed bit those pictures read, so they are the ones FogCell saw.
#include "w10a_world.h"

#include "display/displayclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"

#include <set>
#include <utility>

using namespace W10a;

namespace {

unsigned const Center = static_cast<unsigned>(CellFlag::CenterRevealed);
unsigned const Edge = static_cast<unsigned>(CellFlag::EdgeRevealed);
unsigned const Plot = static_cast<unsigned>(CellFlag::IsPlot);
unsigned const Fogged = static_cast<unsigned>(CellFlag::Fogged);
unsigned const Mapped = static_cast<unsigned>(AltCellFlag::Mapped);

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

// Every cell revealed at the edge only, not yet pictured (-1), mapped and
// not looked at this frame.
void Reset(World & world, unsigned flags)
{
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			CellClass & cell = world.At(x, y);
			cell.Flags = flags;
			cell.AltFlags = Mapped;
			cell.Foggedness = -1;
			cell.VisibleFrame = 0;
			cell.VisibilityChanged = false;
			delete cell.FoggedObjects;
			cell.FoggedObjects = nullptr;
		}
	}
}

int Picture(int x, int y)
{
	return TacticalClass::Instance->GetOcclusion(CellStruct{static_cast<short>(x), static_cast<short>(y)}, true);
}

void Test_FogCell(World & world)
{
	DisplayClass & map = DisplayClass::Instance;
	ScenarioClass::Instance->SpecialFlags |= static_cast<unsigned>(ScenarioFlag::FogOfWar);

	// An illegal cell: nothing.
	Reset(world, Center | Edge);
	map.FogCell(CellStruct{1, 1});
	Check("illegal: untouched", world.At(1, 1).Flags == (Center | Edge) && world.At(1, 1).Foggedness == -1
		&& world.At(2, 1).Foggedness == -1);

	Reset(world, Edge);
	world.At(6, 6).Flags = Center | Edge | 0x100;
	world.At(6, 6).Foggedness = 3;
	world.At(7, 6).Flags = Center | Edge; // a centre-revealed neighbour
	world.At(5, 6).Flags = 0;             // hidden completely: fogged in turn
	world.At(6, 7).Foggedness = -2;       // below -1: keeps its picture
	map.FogCell(CellStruct{6, 6});

	CellClass const & centre = world.At(6, 6);
	Check("fog: the cell hidden completely", centre.Foggedness == -2);
	Check("fog: the cell loses both revealed bits, keeps the others", (centre.Flags & ~Fogged) == 0x100);
	Check("fog: the cell noted for the view", centre.VisibleFrame == Unsorted::CurrentFrame);
	Check("fog: a revealed cell falls under the fog (CellClass::FogCell)", (centre.Flags & Fogged) != 0);

	int const east = Picture(7, 6);
	Check("fog: the east neighbour has a picture", east >= 0);
	Check("fog: a centre-revealed neighbour takes its picture", world.At(7, 6).Foggedness == east);
	Check("fog: and loses CenterRevealed, keeps EdgeRevealed", world.At(7, 6).Flags == Edge);
	Check("fog: and is noted", world.At(7, 6).VisibleFrame == Unsorted::CurrentFrame);
	Check("fog: a changed picture is taken", world.At(7, 7).Foggedness == Picture(7, 7));
	Check("fog: a neighbour below -1 keeps its picture", world.At(6, 7).Foggedness == -2 && world.At(6, 7).Flags == Edge
		&& world.At(6, 7).VisibleFrame == 0);

	// (5, 6) was hidden completely and pictured -1: fogged the same way,
	// its own neighbours pictured; it was not revealed, so no fog falls.
	Check("fog: the hidden neighbour is fogged in turn", world.At(5, 6).Foggedness == -2
		&& world.At(5, 6).Flags == 0);
	Check("fog: the hidden neighbour is noted", world.At(5, 6).VisibleFrame == Unsorted::CurrentFrame);
	Check("fog: its own neighbour two cells away is pictured", world.At(4, 6).Foggedness == Picture(4, 6)
		&& world.At(4, 6).VisibleFrame == Unsorted::CurrentFrame);
	Check("fog: a cell outside both rings untouched", world.At(9, 9).Foggedness == -1 && world.At(9, 9).Flags == Edge);

	// A neighbour whose picture is unchanged and that is not centre
	// revealed is left alone.
	Reset(world, Edge);
	map.FogCell(CellStruct{6, 6}); // pictures every neighbour once
	for (int y = 5; y <= 7; ++y) {
		for (int x = 5; x <= 7; ++x) {
			world.At(x, y).VisibleFrame = 0;
		}
	}
	world.At(6, 6).Flags = Edge;
	world.At(6, 6).Foggedness = 0;
	map.FogCell(CellStruct{6, 6});
	Check("again: an unchanged neighbour is not noted", world.At(7, 6).VisibleFrame == 0
		&& world.At(7, 6).Foggedness == Picture(7, 6));
	Check("again: an edge-revealed cell falls under the fog too", (world.At(6, 6).Flags & Fogged) != 0);

	// A cell that was not revealed: no fog falls.
	Reset(world, Edge);
	world.At(6, 6).Flags = 0;
	map.FogCell(CellStruct{6, 6});
	Check("hidden: no fog falls", (world.At(6, 6).Flags & Fogged) == 0 && world.At(6, 6).Foggedness == -2);

	// An unmapped cell is not noted itself (RegisterCellAsVisible refuses
	// it), its neighbours are.
	Reset(world, Edge);
	world.At(6, 6).AltFlags = 0;
	world.At(6, 6).Flags = Center | Edge;
	map.FogCell(CellStruct{6, 6});
	Check("unmapped: the cell is not noted", world.At(6, 6).VisibleFrame == 0);
	Check("unmapped: a neighbour is", world.At(7, 6).VisibleFrame == Unsorted::CurrentFrame);

	ScenarioClass::Instance->SpecialFlags &= ~static_cast<unsigned>(ScenarioFlag::FogOfWar);
}

void Test_GrowFog(World & world)
{
	DisplayClass & map = DisplayClass::Instance;
	// The cells the map walk visits.
	std::set<std::pair<int, int>> walked;
	map.CellIteratorReset();
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) {
		walked.insert({cell->MapCoords.X, cell->MapCoords.Y});
	}
	Check("walk: (6, 6) and (9, 9) and (6, 9) are walked", walked.count({6, 6}) == 1 && walked.count({9, 9}) == 1
		&& walked.count({6, 9}) == 1);

	Reset(world, Center | Edge);
	world.At(6, 6).Flags = Edge;                // edge only: fogged
	world.At(9, 9).Flags = Center | Edge | Plot; // an old mark: fogged too
	world.At(6, 9).Flags = Center;              // centre only: kept

	HouseClass mine;
	mine.ArrayIndex = 0;
	int const oldMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 1;
	HouseClass * const oldPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &mine;
	Seer own(AbstractType::Unit);
	own.Owner = &mine;
	own.DiscoveredByCurrentPlayer = true;
	ObjectClass * items[1] = {&own};
	LayerClass & ground = LayerArray[2];
	ObjectClass ** const oldItems = ground.Items;
	int const oldCount = ground.Count;
	int const oldCapacity = ground.Capacity;
	ground.Items = items;
	ground.Count = 1;
	ground.Capacity = 1;

	map.GrowFog();

	Check("grow: the ground objects seen (0, 1)", own.Seen == 1 && own.First == 0 && own.Second == 1);
	Check("grow: an edge-only cell is fogged and unmarked", world.At(6, 6).Foggedness == -2
		&& (world.At(6, 6).Flags & (Center | Edge | Plot)) == 0);
	Check("grow: an old mark is fogged and unmarked", world.At(9, 9).Foggedness == -2
		&& (world.At(9, 9).Flags & (Center | Edge | Plot)) == 0);
	Check("grow: a centre-only cell is not fogged", world.At(6, 9).Foggedness != -2
		&& (world.At(6, 9).Flags & Plot) == 0);
	bool marks = false;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			marks = marks || (world.At(x, y).Flags & Plot) != 0;
		}
	}
	Check("grow: no marks left", !marks);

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
	// RegisterCellAsVisible notes nothing during a full redraw (the
	// default 2).
	int const oldRedraw = MapClass::Instance.RedrawBitfield;
	MapClass::Instance.RedrawBitfield = 0;
	Test_FogCell(world);
	Test_GrowFog(world);
	MapClass::Instance.RedrawBitfield = oldRedraw;
	Reset(world, 0);
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).AltFlags = 0;
		}
	}
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
