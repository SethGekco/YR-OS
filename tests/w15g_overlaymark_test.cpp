// OverlayClass::Mark (wave 15g) on the wave 10a world: an overlay put down
// is stamped into its cell (its type's index and data) and then leaves
// (in limbo, off the map, uninitialized: listed in DestroyedObjects).
// Expected values by hand from the disassembly; the span pieces of the
// concrete bridge head are drawn from a copy of the scenario's generator
// (Randomizer, separately verified). The overlay types sit in a lent
// array of 256 (a plain filler type elsewhere), each at its own index.
// The vein hole (0xA7), vein (0x7E), bridge (0x18, 0x19, 0xED, 0xEE) and
// cell animation branches call converted functions with tests of their
// own and are not walked here.
//
// Library Alpha 2 (RockPatch 1.05, TrainBridgeSet): the rail bridge
// overlays 0x3B (along X) and 0x3C (along Y) lay a standing bridge as the
// concrete ones do (CellClass::LayBridge, its own test: here only the
// owner cell's flags and frame) and are placed without the occupancy test.
// VERIFIES 0x5FC570
#include "alpha2_rail.h"
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "display/displayclass.h"
#include "ground/groundtype.h"
#include "overlay/overlayclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "trigger/destroyedobjects.h"

#include <vector>

using namespace W10a;

namespace {

World * theWorld = nullptr;

OverlayTypeClass filler;
OverlayTypeClass * types[256];

// A type at index `index` of the lent array.
void Place(OverlayTypeClass & type, int index)
{
	type.ArrayIndex = index;
	types[index] = &type;
}

// An overlay standing in the middle of cell (x, y), not yet marked.
struct Piece
{
	explicit Piece(OverlayTypeClass & type, int x, int y)
	{
		overlay.Type = &type;
		overlay.Location = CoordStruct{x * 256 + 128, y * 256 + 128, 0};
		overlay.InLimbo = false;
		overlay.IsOnMap = false;
		overlay.IsAlive = true;
	}
	~Piece()
	{
		int const listed = DestroyedObjects.FindItemIndex(static_cast<AbstractClass *>(&overlay));
		if (listed != -1) {
			DestroyedObjects.RemoveItem(listed);
		}
		overlay.IsAlive = true;
	}
	bool Gone() const
	{
		return overlay.InLimbo && !overlay.IsOnMap && !overlay.IsAlive
			&& DestroyedObjects.FindItemIndex(static_cast<AbstractClass *>(const_cast<OverlayClass *>(&overlay))) != -1;
	}
	OverlayClass overlay;
};

void TestRefusals(OverlayTypeClass & plain)
{
	theWorld->Reset();
	CellClass & cell = theWorld->At(6, 6);
	{
		Piece piece(plain, 6, 6);
		piece.overlay.InLimbo = true;
		Check("limbo: refused", !piece.overlay.Mark(MarkType::Down) && cell.OverlayTypeIndex == -1 && piece.overlay.IsAlive);
	}
	{
		// Taken up: ObjectClass's part only.
		Piece piece(plain, 6, 6);
		piece.overlay.IsOnMap = true;
		Check("up: not stamped", !piece.overlay.Mark(MarkType::Up) && !piece.overlay.IsOnMap
			&& cell.OverlayTypeIndex == -1 && piece.overlay.IsAlive);
	}
	{
		// A steep cell takes no overlay but overlay 0xB2.
		cell.SlopeIndex = 5;
		Piece piece(plain, 6, 6);
		Check("slope: refused", !piece.overlay.Mark(MarkType::Down) && cell.OverlayTypeIndex == -1
			&& piece.overlay.IsOnMap && !piece.overlay.InLimbo && piece.overlay.IsAlive);
		OverlayTypeClass steep;
		Place(steep, 0xB2);
		Piece other(steep, 6, 6);
		Unsorted::ScenarioInit = 1;
		Check("slope: overlay 0xB2 stamped", other.overlay.Mark(MarkType::Down) && cell.OverlayTypeIndex == 0xB2
			&& cell.OverlayData == 0 && other.Gone());
		Unsorted::ScenarioInit = 0;
		types[0xB2] = &filler;
		cell.SlopeIndex = 0;
		cell.OverlayTypeIndex = -1;
	}
}

void TestPlain(OverlayTypeClass & plain)
{
	theWorld->Reset();
	CellClass & cell = theWorld->At(6, 6);

	// A railroad: stamped as it is, whatever is there.
	OverlayTypeClass rail;
	rail.Land = LandType::Railroad;
	Place(rail, 7);
	cell.OverlayTypeIndex = 3;
	cell.OverlayData = 9;
	{
		Piece piece(rail, 6, 6);
		Check("railroad: stamped over the old", piece.overlay.Mark(MarkType::Down) && cell.OverlayTypeIndex == 7
			&& cell.OverlayData == 0 && piece.Gone());
	}
	types[7] = &filler;
	cell.OverlayTypeIndex = -1;

	// While a scenario loads nothing is asked: stamped, data 0; ore data 1
	// (the frame left alone: no ore class knows the overlay); a crate 0xFF.
	Unsorted::ScenarioInit = 1;
	cell.OverlayData = 7;
	{
		Piece piece(plain, 6, 6);
		Check("loading: stamped, data 0", piece.overlay.Mark(MarkType::ChangeRedraw) && cell.OverlayTypeIndex == 3
			&& cell.OverlayData == 0 && piece.Gone());
	}
	OverlayTypeClass ore;
	ore.Land = LandType::Tiberium;
	Place(ore, 8);
	{
		Piece piece(ore, 6, 6);
		Check("loading: ore, data 1", piece.overlay.Mark(MarkType::Down) && cell.OverlayTypeIndex == 8
			&& cell.OverlayData == 1);
	}
	OverlayTypeClass crate;
	crate.Crate = true;
	Place(crate, 9);
	{
		Piece piece(crate, 6, 6);
		Check("loading: a crate, data 0xFF", piece.overlay.Mark(MarkType::Down) && cell.OverlayTypeIndex == 9
			&& cell.OverlayData == 0xFF);
	}
	Unsorted::ScenarioInit = 0;

	// In a game the cell is asked whether it is clear (speed type 1, here
	// passable on clear ground), infantry and vehicles ignored; an overlay
	// there that overrides stays.
	float const savedCost = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1];
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = 1.0f;
	OverlayTypeClass stubborn;
	stubborn.Overrides = true;
	Place(stubborn, 4);
	cell.OverlayTypeIndex = 4;
	cell.OverlayData = 5;
	{
		Piece piece(plain, 6, 6);
		Check("game: an overriding overlay stays", piece.overlay.Mark(MarkType::Down) && cell.OverlayTypeIndex == 4
			&& cell.OverlayData == 5 && piece.Gone());
	}
	stubborn.Overrides = false;
	{
		Piece piece(plain, 6, 6);
		Check("game: another overlay replaced", piece.overlay.Mark(MarkType::Down) && cell.OverlayTypeIndex == 3
			&& cell.OverlayData == 0);
	}
	cell.OverlayTypeIndex = -1;
	cell.OccupationFlags = 0x40; // neither infantry (0xE0 kept) nor vehicle (0x5F kept) alone
	{
		Piece piece(plain, 6, 6);
		Check("game: an occupied cell, not stamped but gone", piece.overlay.Mark(MarkType::Down)
			&& cell.OverlayTypeIndex == -1 && piece.Gone());
	}
	cell.OccupationFlags = 0x01; // infantry only: ignored
	{
		Piece piece(plain, 6, 6);
		Check("game: infantry ignored", piece.overlay.Mark(MarkType::Down) && cell.OverlayTypeIndex == 3);
	}
	cell.OccupationFlags = 0;
	cell.OverlayTypeIndex = -1;
	// A crate asks without ignoring anything.
	RulesClass::Instance->CrateImg = &crate;
	cell.OccupationFlags = 0x01;
	{
		Piece piece(crate, 6, 6);
		Check("game: a crate not onto infantry", piece.overlay.Mark(MarkType::Down) && cell.OverlayTypeIndex == -1);
	}
	cell.OccupationFlags = 0;
	{
		Piece piece(crate, 6, 6);
		Check("game: a crate onto a free cell", piece.overlay.Mark(MarkType::Down) && cell.OverlayTypeIndex == 9
			&& cell.OverlayData == 0xFF);
	}
	RulesClass::Instance->CrateImg = nullptr;
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = savedCost;
	for (int index : {4, 8, 9}) {
		types[index] = &filler;
	}
	cell.OverlayTypeIndex = -1;
}

void TestWall()
{
	theWorld->Reset();
	CellClass & cell = theWorld->At(6, 6);
	OverlayTypeClass wall;
	wall.Wall = true;
	Place(wall, 5);
	// In a game a cell with an overlay already cannot hold a wall: the
	// overlay is uninitialized and Mark answers false.
	cell.OverlayTypeIndex = 3;
	{
		Piece piece(wall, 6, 6);
		Check("wall: refused, uninitialized", !piece.overlay.Mark(MarkType::Down) && cell.OverlayTypeIndex == 3
			&& !piece.overlay.IsAlive && !piece.overlay.InLimbo);
	}
	cell.OverlayTypeIndex = -1;
	// Loading: stamped, joined to no wall (data 0), owned by the placing
	// house when one is placing, every neighbour one more blocked.
	Unsorted::ScenarioInit = 1;
	int const savedOwner = OverlayClass::PlacingOwnerIndex;
	OverlayClass::PlacingOwnerIndex = 4;
	DisplayClass::Instance.CurrentBuildingOwnerArrayIndex = 2;
	theWorld->At(7, 7).BlockedNeighbours = 3;
	{
		Piece piece(wall, 6, 6);
		Check("wall: stamped", piece.overlay.Mark(MarkType::Down) && cell.OverlayTypeIndex == 5 && cell.OverlayData == 0
			&& piece.Gone());
		Check("wall: the placing house's", cell.WallOwnerIndex == 2);
		Check("wall: the neighbours blocked once more", theWorld->At(5, 5).BlockedNeighbours == 1
			&& theWorld->At(6, 5).BlockedNeighbours == 1 && theWorld->At(7, 6).BlockedNeighbours == 1
			&& theWorld->At(7, 7).BlockedNeighbours == 4 && theWorld->At(5, 7).BlockedNeighbours == 1
			&& cell.BlockedNeighbours == 0 && theWorld->At(8, 6).BlockedNeighbours == 0);
	}
	OverlayClass::PlacingOwnerIndex = -1;
	cell.OverlayTypeIndex = -1;
	cell.WallOwnerIndex = -1;
	{
		Piece piece(wall, 6, 6);
		Check("wall: no house placing, no owner", piece.overlay.Mark(MarkType::Down) && cell.WallOwnerIndex == -1);
	}
	OverlayClass::PlacingOwnerIndex = savedOwner;
	Unsorted::ScenarioInit = 0;
	types[5] = &filler;
}

void TestBridgeHead()
{
	theWorld->Reset();
	// A concrete bridge head of the first kind (0x7A) at (8, 6): its three
	// cells run south from (8, 5) and get overlay 92 with data 0, 1, 2;
	// the other head (overlay 94 with data 1) is looked for to the west:
	// (5, 6). From the cell after it, (6, 6), back east max(|6 - 5|,
	// |6 - 8|) = 2 columns of three cells (north to south) get span pieces
	// 74 to 77 (the generator & 3) with data 0, 1, 2.
	OverlayTypeClass head;
	Place(head, 0x7A);
	theWorld->At(5, 6).OverlayTypeIndex = 94;
	theWorld->At(5, 6).OverlayData = 1;
	Randomizer expected = theWorld->Scenario.Random;
	{
		Piece piece(head, 8, 6);
		Check("head: true", piece.overlay.Mark(MarkType::Down) && piece.Gone());
	}
	bool heads = true;
	for (int i = 0; i < 3; ++i) {
		CellClass const & cell = theWorld->At(8, 5 + i);
		heads = heads && cell.OverlayTypeIndex == 92 && cell.OverlayData == i;
	}
	Check("head: the three head cells", heads);
	bool spans = true;
	for (int x = 6; x <= 7; ++x) {
		for (int i = 0; i < 3; ++i) {
			CellClass const & cell = theWorld->At(x, 5 + i);
			int const piece = static_cast<int>(expected.Random() & 3) + 74;
			spans = spans && cell.OverlayTypeIndex == piece && cell.OverlayData == i;
		}
	}
	Check("head: the span, east from the other head", spans);
	Check("head: the other head kept", theWorld->At(5, 6).OverlayTypeIndex == 94 && theWorld->At(4, 6).OverlayTypeIndex == -1);

	// The head cells taken already: nothing laid.
	theWorld->Reset();
	theWorld->At(8, 7).OverlayTypeIndex = 3;
	theWorld->At(5, 6).OverlayTypeIndex = 94;
	theWorld->At(5, 6).OverlayData = 1;
	{
		Piece piece(head, 8, 6);
		Check("head: blocked, nothing laid but gone", piece.overlay.Mark(MarkType::Down) && piece.Gone()
			&& theWorld->At(8, 5).OverlayTypeIndex == -1 && theWorld->At(7, 6).OverlayTypeIndex == -1);
	}
	// No other head: the head cells only.
	theWorld->Reset();
	{
		Piece piece(head, 8, 6);
		Check("head: no other head, the head cells only", piece.overlay.Mark(MarkType::Down)
			&& theWorld->At(8, 6).OverlayTypeIndex == 92 && theWorld->At(7, 6).OverlayTypeIndex == -1);
	}
	types[0x7A] = &filler;
	theWorld->Reset();
}

void TestRailBridge()
{
	// The cell occupied (by neither infantry nor vehicles alone, as in
	// TestPlain): a plain overlay is refused it in a game; a bridge overlay
	// is not asked.
	float const savedCost = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1];
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = 1.0f;
	unsigned const laid = 0x80u | 0x100u; // BridgeOwner, BridgeHead
	for (int index : {0x3B, 0x3C}) {
		OverlayTypeClass rail;
		Place(rail, index);
		bool const alongX = index == 0x3B;
		for (bool library : {false, true}) {
			theWorld->Reset();
			CellClass & cell = theWorld->At(8, 6);
			cell.OccupationFlags = 0x40;
			if (library) {
				Alpha2Rail::Choose(-1);
			}
			{
				Piece piece(rail, 8, 6);
				Check("rail: gone", piece.overlay.Mark(MarkType::Down) && piece.Gone());
			}
			Library::Clear();
			cell.OccupationFlags = 0;
			if (library) {
				Check("rail alpha2: a standing bridge laid", (cell.Flags & laid) == laid
					&& ((cell.Flags & 0x800u) != 0) == alongX && cell.OverlayData == (alongX ? 0 : 9));
				Check("rail alpha2: stamped without the occupancy test", cell.OverlayTypeIndex == index);
			} else {
				Check("rail: without the library no bridge, the occupancy test refuses",
					(cell.Flags & laid) == 0 && cell.OverlayTypeIndex == -1);
			}
		}
		types[index] = &filler;
	}
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = savedCost;
	theWorld->Reset();
}

} // namespace

int main()
{
	static World world;
	theWorld = &world;
	RulesToTheEnd();
	for (OverlayTypeClass *& entry : types) {
		entry = &filler;
	}
	LentArray<OverlayTypeClass *> lent(OverlayTypeClass::Array, types, 256);
	OverlayTypeClass plain;
	Place(plain, 3);
	TestRefusals(plain);
	TestPlain(plain);
	TestWall();
	TestBridgeHead();
	TestRailBridge();
	types[3] = &filler;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
