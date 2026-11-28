// A cell's two radar colours (CellClass::GetRadarColors, wave 15b, lower
// range) on the wave 10a world, and the special item of a factory
// (FactoryClass::GetSpecialItem). Expected values by hand from the
// pseudocode: a tree (200, 200, 160); a bridge head frame 0 of overlay
// type 0x18; an overlay that is not ore its frame (frame 1 for the low
// bridges 0x4A to 0x63 and 0xCD to 0xE6); ore its cell animation's frame,
// else (170, 170, 130); the ground its tile
// piece's first colour scaled by the theater's RadarTerrainBrightness and
// halved; (60, 60, 60) for a missing piece. The overlays' frame colours
// come from a shape whose frame headers carry them (green and blue change
// places for the overlay types 0x7F to 0x8A and 0x93 to 0x9E,
// OverlayTypeClass::GetFrameColor).
// VERIFIES 0x47C060
// VERIFIES 0x4CA170
#include "w10a_world.h"
#include "w15l_radartiles.h"

#include "animtype/animtypeclass.h"
#include "factory/factoryclass.h"
#include "graphics/shpstruct.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/fixes.h"
#include "theater/theater.h"
#include "types/tiberiumclass.h"

#include <vector>

using namespace W10a;

namespace {

// A shape in memory, laid out as its file is: the header, then the frames'
// headers, each with its colour.
struct Shape
{
	explicit Shape(int base)
	{
		Header.Type = 0;
		Header.Width = 8;
		Header.Height = 8;
		Header.Frames = 4;
		for (int f = 0; f < 4; ++f) {
			Frames[f] = SHPFrame{};
			Frames[f].Color = ColorStruct{static_cast<unsigned char>(base + f * 10),
				static_cast<unsigned char>(base + f * 10 + 1), static_cast<unsigned char>(base + f * 10 + 2)};
		}
	}
	SHPStruct Header{};
	SHPFrame Frames[4];
};

bool Is(ColorStruct const & color, int r, int g, int b)
{
	return color.R == r && color.G == g && color.B == b;
}

// Both halves of the cell's radar colours.
bool Colors(CellClass & cell, int r, int g, int b)
{
	ColorStruct left{1, 2, 3};
	ColorStruct right{4, 5, 6};
	cell.GetRadarColors(&left, &right);
	return Is(left, r, g, b) && Is(right, r, g, b);
}

} // namespace

int main()
{
	static World world;
	W15l::RadarTiles tiles;
	CellClass & cell = world.At(3, 3);

	// 256 overlay types, all showing `frames`; type i has index i.
	static Shape frames(100);
	static Shape animFrames(20);
	std::vector<OverlayTypeClass *> overlays;
	for (int i = 0; i < 256; ++i) {
		auto * type = new OverlayTypeClass; // never deleted: the type destructors need the rules
		type->ArrayIndex = i;
		type->Image = &frames.Header;
		overlays.push_back(type);
	}
	LentArray<OverlayTypeClass *> lent(OverlayTypeClass::Array, overlays.data(), 256);

	// The ground: piece 0's first colour (stored doubled by the helper)
	// halved, at temperate's brightness 1.0.
	tiles.Give(cell, ColorStruct{50, 60, 70});
	Check("ground", Colors(cell, 50, 60, 70));
	// Snow's 0.8: (100, 120, 140) * 0.8 = (80, 96, 112), halved.
	Check("snow's brightness", Theater::Array[1].RadarTerrainBrightness == 0.8f);
	world.Scenario.Theater = 1;
	Check("ground on snow", Colors(cell, 40, 48, 56));
	world.Scenario.Theater = 0;
	// No tile: the clear tile.
	tiles.Clear(ColorStruct{10, 20, 30});
	cell.IsoTileTypeIndex = 0xFFFF;
	Check("clear tile", Colors(cell, 10, 20, 30));
	// A tile past the list, or a piece past the file: missing under FIX
	// CellRadarColorBadTile (the executable reads past them).
	if constexpr (Fixes::Enabled) {
		cell.IsoTileTypeIndex = 500;
		Check("no such tile", Colors(cell, 0x3C, 0x3C, 0x3C));
	}
	tiles.Give(cell, ColorStruct{50, 60, 70});
	if constexpr (Fixes::Enabled) {
		cell.SubTileIndex = 1;
		Check("no such piece", Colors(cell, 0x3C, 0x3C, 0x3C));
		cell.SubTileIndex = 0;
	}

	// A tree, in a running game only; other objects do not count.
	FakeObject tree(AbstractType::Terrain);
	FakeObject unit(AbstractType::Unit);
	cell.FirstObject = &unit;
	unit.NextObject = &tree;
	Check("tree: not in a stopped game", Colors(cell, 50, 60, 70));
	Game::IsActive = true;
	Check("tree", Colors(cell, 200, 200, 160));
	unit.NextObject = nullptr;
	Check("a unit is no tree", Colors(cell, 50, 60, 70));
	Game::IsActive = false;
	cell.FirstObject = nullptr;

	// A bridge head: frame 0 of overlay type 0x18, whatever the overlay.
	cell.Flags |= static_cast<unsigned>(CellFlag::BridgeHead);
	cell.OverlayTypeIndex = 0x20;
	cell.OverlayData = 3;
	Check("bridge head", Colors(cell, 100, 101, 102));
	cell.Flags &= ~static_cast<unsigned>(CellFlag::BridgeHead);

	// An overlay: its frame by OverlayData; the low bridges frame 1.
	Check("overlay: its frame", Colors(cell, 130, 131, 132));
	cell.OverlayTypeIndex = 0x4A;
	Check("low bridge 0x4A: frame 1", Colors(cell, 110, 111, 112));
	cell.OverlayTypeIndex = 0x63;
	Check("low bridge 0x63: frame 1", Colors(cell, 110, 111, 112));
	cell.OverlayTypeIndex = 0xCD;
	Check("low bridge 0xCD: frame 1", Colors(cell, 110, 111, 112));
	cell.OverlayTypeIndex = 0xE6;
	Check("low bridge 0xE6: frame 1", Colors(cell, 110, 111, 112));
	// The quirk: 0x64, 0x65, 0xE7 and 0xE8 are not passed over.
	cell.OverlayTypeIndex = 0x64;
	Check("0x64 is an overlay", Colors(cell, 130, 131, 132));
	cell.OverlayTypeIndex = 0xE8;
	Check("0xE8 is an overlay", Colors(cell, 130, 131, 132));
	// 0xEF is passed over: the ground.
	cell.OverlayTypeIndex = 0xEF;
	Check("0xEF: the ground", Colors(cell, 50, 60, 70));
	// Green and blue swapped for 0x80.
	cell.OverlayTypeIndex = 0x80;
	Check("0x80: green and blue swapped", Colors(cell, 130, 132, 131));

	// Ore: its cell animation's frame (OverlayData); without one, the ore
	// colour (an ore type's images 0x28 to 0x2B, its slopes 0x2C and 0x2D,
	// or none).
	for (int i = 0x28; i <= 0x2E; ++i) {
		overlays[static_cast<std::size_t>(i)]->Tiberium = true;
	}
	AnimTypeClass anim;
	anim.Image = &animFrames.Header;
	overlays[0x28]->CellAnim = &anim;
	cell.OverlayTypeIndex = 0x28;
	cell.OverlayData = 2;
	Check("ore: the animation's frame", Colors(cell, 40, 41, 42));
	overlays[0x28]->CellAnim = nullptr;
	TiberiumClass ore;
	ore.Image = overlays[0x28];
	ore.NumImages = 4;
	ore.NumSlopes = 2;
	ore.ArrayIndex = 0;
	TiberiumClass * oreItems[1] = {&ore};
	{
		LentArray<TiberiumClass *> lentOre(TiberiumClass::Array, oreItems, 1);
		Check("ore: an image", Colors(cell, 0xAA, 0xAA, 0x82));
		cell.OverlayTypeIndex = 0x2D;
		Check("ore: a slope", Colors(cell, 0xAA, 0xAA, 0x82));
		// One no ore type claims is ore type 0 to OverlayClass::GetTiberiumType
		// (only -1 sends ore to the ground, and it answers that for no ore).
		cell.OverlayTypeIndex = 0x2E;
		Check("ore no type claims: still ore", Colors(cell, 0xAA, 0xAA, 0x82));
	}
	ore.Image = nullptr;
	cell.OverlayTypeIndex = -1;
	cell.OverlayData = 0;

	// FactoryClass::GetSpecialItem: the field.
	FactoryClass factory;
	Check("factory: no special item", factory.GetSpecialItem() == factory.SpecialItem);
	factory.SpecialItem = 7;
	Check("factory: special item 7", factory.GetSpecialItem() == 7);
	factory.SpecialItem = -1;
	Check("factory: -1", factory.GetSpecialItem() == -1);

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
