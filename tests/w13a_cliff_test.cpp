// VERIFIES 0x581140
// MapClass::DestroyCliff: a destroyable cliff collapses into a slope.
// Expected values by hand from the disassembly: the tile's first cell from
// the cell's number in its tile (6 across for the first cliff, 4 for the
// second), the lifted cliff object and the two slope pieces, the cells
// whose pictures exist (radar queue), the redraw rectangle (cell centres
// through TacticalClass::CoordsToClient, worked out by hand) and the dust:
// 30 animations, their random draws predicted with a copy of the scenario's
// generator (model).
#include "w12n_common.h"

#include "animtype/animtypeclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "runtime/gamenew.h"

#include <cstring>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

// What became of the object the cliff tile made: it is deleted inside the
// call, so its destructor reports.
struct Lifted
{
	int Deleted = 0;
	CoordStruct Location{};
	bool InLimbo = true;
	bool OnMap = false;
	int Marks = 0;
	MarkType LastMark = MarkType::Down;
	int Located = 0;
};

Lifted lifted;

// The object a tile type makes: records being placed, set and marked.
struct Piece : FakeObject
{
	explicit Piece(int tile) : Tile(tile) {}
	~Piece()
	{
		if (Reports) {
			++lifted.Deleted;
			lifted.Location = Location;
			lifted.InLimbo = InLimbo;
			lifted.OnMap = IsOnMap;
			lifted.Marks = MarksMade;
			lifted.LastMark = LastMarkMade;
			lifted.Located = Located;
		}
	}
	void SetLocation(CoordStruct const & coords) override
	{
		++Located;
		Location = coords;
	}
	bool Mark(MarkType mark) override
	{
		++MarksMade;
		LastMarkMade = mark;
		return true;
	}
	bool Unlimbo(CoordStruct const & coords, DirType facing) override
	{
		++Placed;
		LastPlaced = coords;
		LastFacing = facing;
		return true;
	}
	int Tile;
	bool Reports = true;
	int Located = 0;
	int MarksMade = 0;
	MarkType LastMarkMade = MarkType::Down;
	int Placed = 0;
	CoordStruct LastPlaced{};
	DirType LastFacing = DirType::East;
};

// A tile type whose objects are Pieces (IsometricTileTypeClass's own
// CreateObject, 0x549AE0, is not converted).
struct TileType : IsometricTileTypeClass
{
	ObjectClass * CreateObject(HouseClass *) override
	{
		Piece * const piece = new Piece(Index);
		Made.push_back(piece);
		return piece;
	}
	int Index = 0;
	std::vector<Piece *> Made;
};

TileType tiles[8];
IsometricTileTypeClass * tileItems[8];

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

bool Same(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

// The pieces made so far are freed (silently) and forgotten; the cliff
// tiles' own objects (2 and 3) were deleted by the call.
void Clear()
{
	for (TileType & tile : tiles) {
		if (tile.Index == 2 || tile.Index == 3) {
			tile.Made.clear();
			continue;
		}
		for (Piece * piece : tile.Made) {
			piece->Reports = false;
			delete piece;
		}
		tile.Made.clear();
	}
	lifted = Lifted{};
}

// The draws of `count` dust animations (model): each its kind, then 8, 12
// and the delay.
struct Dust
{
	int Kind;
	int Down;
	int Across;
	int Delay;
};

std::vector<Dust> Predict(Randomizer & random, int count)
{
	std::vector<Dust> dust;
	for (int i = 0; i < count; ++i) {
		Dust d{};
		d.Kind = random.RandomRanged(0, 2);
		if (GameNewWorks<AnimClass>) { // the other draws only for a block
			d.Down = random.RandomRanged(-8, 8);
			d.Across = random.RandomRanged(-12, 12);
			d.Delay = random.RandomRanged(0, 2);
		}
		dust.push_back(d);
	}
	return dust;
}

void TestWide()
{
	// The first cliff, three cells across with no picture for the middle
	// one; the cell hit is the second of the tile (number 1), so the tile
	// starts at (5, 5).
	TileFile file(3);
	file.Cells[1] = nullptr;
	tiles[2].CellsAcross = 3;
	tiles[2].CellsDown = 1;
	tiles[2].Image = file.AsImage();
	CellClass & hit = world->At(6, 5);
	hit.IsoTileTypeIndex = 2;
	hit.SubTileIndex = 1;
	World::Forget();
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;
	Randomizer const copy = world->Scenario.Random;

	MapClass::Instance.DestroyCliff(&hit);

	Check("wide: the cliff tile made one object", tiles[2].Made.size() == 1 && lifted.Deleted == 1);
	Check("wide: set at the tile's first cell", lifted.Located == 1 && Same(lifted.Location, Centre(5, 5)));
	Check("wide: on the map, then taken off it", !lifted.InLimbo && lifted.OnMap && lifted.Marks == 1
		&& lifted.LastMark == MarkType::Up);
	Check("wide: slope piece 0 at the first cell", tiles[4].Made.size() == 1 && tiles[4].Made[0]->Placed == 1
		&& Same(tiles[4].Made[0]->LastPlaced, Centre(5, 5)) && tiles[4].Made[0]->LastFacing == static_cast<DirType>(0));
	Check("wide: slope piece 1 three cells east", tiles[5].Made.size() == 1 && tiles[5].Made[0]->Placed == 1
		&& Same(tiles[5].Made[0]->LastPlaced, Centre(8, 5)));
	Check("wide: no other pieces", tiles[3].Made.empty() && tiles[6].Made.empty() && tiles[7].Made.empty());
	Check("wide: the radar redraws the pictured cells", World::RadarHas(5, 5) && World::RadarHas(7, 5) && !World::RadarHas(6, 5));
	// (5, 5) shows at (0, 165), (10, 8) at (60, 285).
	CheckIs("wide: one redraw area", World::DirtyCount(), 1);
	if (World::DirtyCount() == 1) {
		Check("wide: the redraw area", Same(World::Dirty(0), RectangleStruct{-120, 105, 300, 240}));
	}
	// Five by three cells, two animations each; no types are registered,
	// so each is made without one (and goes again at once).
	CheckIs("wide: 30 dust animations", AnimClass::Array.Count - anims, GameNewWorks<AnimClass> ? 30 : 0);
	Randomizer after = copy;
	Predict(after, 30);
	CheckIs("wide: the scenario's draws (model)", world->Scenario.Random.Random(), after.Random());
	DropAnims(anims, destroyed);
	hit.IsoTileTypeIndex = 0xFFFF;
	hit.SubTileIndex = 0;
	tiles[2].Image = nullptr;
	Clear();
	World::Forget();
}

void TestNarrow(bool withTypes)
{
	// The second cliff, one cell across and two down; the cell hit is the
	// tile's number 5, four across, so the tile starts at (6 - 1, 6 - 1).
	TileFile file(2);
	tiles[3].CellsAcross = 1;
	tiles[3].CellsDown = 2;
	tiles[3].Image = file.AsImage();
	CellClass & hit = world->At(6, 6);
	hit.IsoTileTypeIndex = 3;
	hit.SubTileIndex = 5;
	World::Forget();
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;
	Randomizer copy = world->Scenario.Random;
	std::vector<Dust> const dust = Predict(copy, 30);

	static AnimTypeClass kinds[3];
	AnimTypeClass * items[3] = {&kinds[0], &kinds[1], &kinds[2]};
	static char const * const names[3] = {"XGRYMED1", "XGRYMED2", "XGRYSML1"};
	for (int i = 0; i < 3; ++i) {
		std::strcpy(kinds[i].ID, names[i]);
		kinds[i].End = 10;
		kinds[i].LoopEnd = 8;
		kinds[i].Rate = 3;
	}
	AnimTypeClass ** const oldItems = AnimTypeClass::ArrayItems;
	int const oldCount = AnimTypeClass::ArrayCount;
	if (withTypes) {
		AnimTypeClass::ArrayItems = items;
		AnimTypeClass::ArrayCount = 3;
	}

	// With types the animations go on the map (ObjectClass::Unlimbo needs
	// a running game).
	Game::IsActive = withTypes;
	MapClass::Instance.DestroyCliff(&hit);
	Game::IsActive = false;

	AnimTypeClass::ArrayItems = oldItems;
	AnimTypeClass::ArrayCount = oldCount;
	if (!withTypes) {
		Check("narrow: the cliff tile made one object", tiles[3].Made.size() == 1 && lifted.Deleted == 1
			&& Same(lifted.Location, Centre(5, 5)) && lifted.LastMark == MarkType::Up);
		Check("narrow: slope piece 3 at the first cell", tiles[7].Made.size() == 1
			&& Same(tiles[7].Made[0]->LastPlaced, Centre(5, 5)));
		Check("narrow: slope piece 2 three cells south", tiles[6].Made.size() == 1
			&& Same(tiles[6].Made[0]->LastPlaced, Centre(5, 8)));
		Check("narrow: no other pieces", tiles[2].Made.empty() && tiles[4].Made.empty() && tiles[5].Made.empty());
		Check("narrow: the radar redraws both cells", World::RadarHas(5, 5) && World::RadarHas(5, 6));
		// (5, 5) shows at (0, 165), (8, 10) at (-60, 285): the rectangle
		// starts from the far corner's X.
		CheckIs("narrow: one redraw area", World::DirtyCount(), 1);
		if (World::DirtyCount() == 1) {
			Check("narrow: the redraw area", Same(World::Dirty(0), RectangleStruct{-180, 105, 300, 240}));
		}
	} else if (GameNewWorks<AnimClass>) {
		// Three across, five down, row by row: the first animation over
		// (5, 5), the last over (7, 9).
		bool made = AnimClass::Array.Count - anims == 30;
		Check("narrow: 30 dust animations", made);
		if (made) {
			AnimClass const * const first = AnimClass::Array.Items[anims];
			Check("narrow: the first's kind (model)", first->Type == items[dust[0].Kind]);
			CheckIs("narrow: the first's delay (model)", first->LoopDelay, dust[0].Delay);
			Check("narrow: the first's place (model)", Same(first->Location,
				CoordStruct{1408 + dust[0].Across, 1408 + dust[0].Down, 0}));
			AnimClass const * const last = AnimClass::Array.Items[anims + 29];
			Check("narrow: the last's kind (model)", last->Type == items[dust[29].Kind]);
			Check("narrow: the last's place (model)", Same(last->Location,
				CoordStruct{7 * 256 + 128 + dust[29].Across, 9 * 256 + 128 + dust[29].Down, 0}));
		}
	}
	DropAnims(anims, destroyed);
	hit.IsoTileTypeIndex = 0xFFFF;
	hit.SubTileIndex = 0;
	tiles[3].Image = nullptr;
	Clear();
	World::Forget();
}

void TestOther()
{
	// Any other tile is left alone.
	CellClass & hit = world->At(6, 6);
	hit.IsoTileTypeIndex = 4;
	World::Forget();
	int const anims = AnimClass::Array.Count;
	MapClass::Instance.DestroyCliff(&hit);
	Check("other: nothing made", tiles[2].Made.empty() && tiles[4].Made.empty() && AnimClass::Array.Count == anims
		&& World::DirtyCount() == 0 && World::RadarCount() == 0);
	hit.IsoTileTypeIndex = 0xFFFF;
}

} // namespace

int main()
{
	world = new World;
	for (int i = 0; i < 8; ++i) {
		tiles[i].Index = i;
		tileItems[i] = &tiles[i];
	}
	LentArray<IsometricTileTypeClass *> lent(IsometricTileTypeClass::Array, tileItems, 8);
	int const oldCliffs = IsometricTileTypeClass::DestroyableCliffs;
	int const oldPieces = IsometricTileTypeClass::SlopeSetPieces;
	IsometricTileTypeClass::DestroyableCliffs = 2;
	IsometricTileTypeClass::SlopeSetPieces = 4;
	TestWide();
	TestNarrow(false);
	TestNarrow(true);
	TestOther();
	IsometricTileTypeClass::DestroyableCliffs = oldCliffs;
	IsometricTileTypeClass::SlopeSetPieces = oldPieces;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
