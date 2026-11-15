// Render's range rings (wave 18g), on the wave 10a world, on a surface
// that records its ellipses (Game::DrawRadialIndicator, separately
// verified, draws two a ring: the half sizes and both one less). Expected
// values: the ring sizes and colours by a small Python model of
// DrawRadialIndicator's (radius + 0.5) / sqrt(2) * 60 and of AdjustColor
// (each channel moved ratio/256 toward black, toward zero), the rest by
// hand:
//  - TacticalPos (-300, 0), the view {0, 0, 640, 400}: the centre of cell
//    (5, 5) (1408, 1408, 0) is (300, 165);
//  - the player's colour (200, 100, 40); moved 10/256 toward black and
//    then the ring's own 50/256: (156, 79, 32), 5:6:5 39524; 20/256:
//    37443; 105/256: 22914;
//  - a ring of 3 whole cells is 148 by 74, of 2 106 by 53; rings of 0,
//    0.5, 1 and 1.5 cells 21, 42, 63 and 84 wide.
// VERIFIES 0x6DBE20
#include "w10a_world.h"
#include "fakes.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "game/gameoptionsclass.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "object/objectclass.h"
#include "super/superweapontypeclass.h"
#include "tactical/tacticalclass.h"

#include <cstdio>
#include <initializer_list>
#include <vector>

using namespace W10a;

namespace {

struct Ellipse
{
	int X;
	int Y;
	int Width;
	int Height;
	unsigned Color;
};

struct Rings : Surface
{
	Rings() : Surface(640, 480) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return false; }
	bool DrawEllipse(int x, int y, int radiusX, int radiusY, RectangleStruct, unsigned color) override
	{
		Drawn.push_back(Ellipse{x, y, radiusX, radiusY, color});
		return true;
	}
	std::vector<Ellipse> Drawn;
};

// A building that records what its slot 76 was asked.
struct Ringed : FakeBuilding
{
	Ringed(BuildingTypeClass * type, int x, int y, bool alive = true)
	{
		Type = type;
		Location = CoordStruct{x * 256, y * 256, 0};
		IsAlive = alive;
	}
	~Ringed() { Retire(*this); }
	AbstractType WhatAmI() const override { return Kind; }
	void DrawRadialIndicator(unsigned unknown) override { Asked.push_back(unknown); }
	AbstractType Kind = AbstractType::Building;
	std::vector<unsigned> Asked;
};

// A selected object of any kind.
struct Selected : FakeObject
{
	void DrawRadialIndicator(unsigned unknown) override { Asked.push_back(unknown); }
	std::vector<unsigned> Asked;
};

bool Ring(Rings const & rings, std::size_t first, int x, int y, int width, int height, unsigned color)
{
	if (rings.Drawn.size() < first + 2) {
		return false;
	}
	Ellipse const & a = rings.Drawn[first];
	Ellipse const & b = rings.Drawn[first + 1];
	return a.X == x && a.Y == y && a.Width == width && a.Height == height && a.Color == color && b.X == x && b.Y == y
		&& b.Width == width - 1 && b.Height == height - 1 && b.Color == color;
}

} // namespace

int main()
{
	static World world;
	world.Tactical.TacticalPos = Point2D{-300, 0};
	Rings rings;
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Temp = &rings;
	int const shifts[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	bool const savedLines = GameOptionsClass::Instance.UnitActionLines;
	DisplayClass & display = DisplayClass::Instance;
	display.CurrentFoundation_CenterCell = CellStruct{5, 5};
	display.CurrentBuilding = nullptr;
	display.CurrentSWTypeIndex = -1;

	HouseClass player;
	player.Color = ColorStruct{200, 100, 40};
	player.ArrayIndex = 0;
	HouseClass::CurrentPlayer = &player;
	HouseClass * houses[1] = {&player};
	HouseClass ** const savedHouses = HouseClass::ArrayItems;
	int const savedHouseCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 1;

	BuildingTypeClass sensor;
	sensor.PsychicDetectionRadius = 3;
	BuildingTypeClass plain;
	BuildingTypeClass ringedType;
	ringedType.HasRadialIndicator = true;

	// The selected objects first, whatever the option: those whose type has
	// a ring draw it with 1.
	{
		Selected ringedOne;
		ringedOne.TypePtr = &ringedType;
		Selected plainOne;
		plainOne.TypePtr = &plain;
		Selected typeless;
		ObjectClass::CurrentObjects.AddItem(&ringedOne);
		ObjectClass::CurrentObjects.AddItem(&plainOne);
		ObjectClass::CurrentObjects.AddItem(&typeless);
		GameOptionsClass::Instance.UnitActionLines = false;
		world.Tactical.DrawRadialIndicators();
		Check("selected: the ringed type's drawn with 1", ringedOne.Asked.size() == 1 && ringedOne.Asked[0] == 1);
		Check("selected: no ring type, none", plainOne.Asked.empty() && typeless.Asked.empty());
		Check("selected: no option, no placement ring", rings.Drawn.empty());
		ObjectClass::CurrentObjects.Clear();
	}
	GameOptionsClass::Instance.UnitActionLines = true;

	// A building being placed with a range of 3.
	Ringed placing(&sensor, 5, 5);
	placing.Owner = &player;
	display.CurrentBuilding = &placing;
	PlacementPulse::Building = 0;
	PlacementPulse::BuildingStep = 1;
	{
		// The player's: like it at 2 cells east and west (a tie), 3 south,
		// 7 north (past twice the range); another type at 1; one like it
		// that is not alive at 1; and the placed one itself.
		Ringed east(&sensor, 7, 5);
		Ringed south(&sensor, 5, 8);
		Ringed west(&sensor, 3, 5);
		Ringed far(&sensor, 5, 12);
		Ringed other(&plain, 6, 5);
		Ringed dead(&sensor, 5, 6, false);
		for (BuildingClass * b : {static_cast<BuildingClass *>(&placing), static_cast<BuildingClass *>(&east),
				 static_cast<BuildingClass *>(&south), static_cast<BuildingClass *>(&west),
				 static_cast<BuildingClass *>(&far), static_cast<BuildingClass *>(&other),
				 static_cast<BuildingClass *>(&dead)}) {
			player.Buildings.AddItem(b);
		}
		world.Tactical.DrawRadialIndicators();
		Check("building: its ring", rings.Drawn.size() == 2 && Ring(rings, 0, 300, 165, 148, 74, 39524));
		Check("building: the pulse moved", PlacementPulse::Building == 10 && PlacementPulse::BuildingStep == 1);
		Check("building: the nearest two draw with 0", east.Asked.size() == 1 && east.Asked[0] == 0
			&& west.Asked.size() == 1 && west.Asked[0] == 0);
		Check("building: the others not", south.Asked.empty() && far.Asked.empty() && other.Asked.empty()
			&& dead.Asked.empty() && placing.Asked.empty());

		// Without those two the one south is nearest; without it too, the
		// one north is past twice the range: none.
		east.IsAlive = false;
		west.IsAlive = false;
		rings.Drawn.clear();
		world.Tactical.DrawRadialIndicators();
		Check("building: then the one south", south.Asked.size() == 1 && east.Asked.size() == 1);
		Check("building: the second pulse", Ring(rings, 0, 300, 165, 148, 74, 37443));
		south.IsAlive = false;
		world.Tactical.DrawRadialIndicators();
		Check("building: none within twice the range", far.Asked.empty() && south.Asked.size() == 1);
		player.Buildings.Clear();
	}

	// The pulse turns at 100 and at 0.
	PlacementPulse::Building = 95;
	rings.Drawn.clear();
	world.Tactical.DrawRadialIndicators();
	Check("pulse: past 100 turns down", PlacementPulse::Building == 105 && PlacementPulse::BuildingStep == -1);
	Check("pulse: its colour", Ring(rings, 0, 300, 165, 148, 74, 22914));
	PlacementPulse::Building = 5;
	world.Tactical.DrawRadialIndicators();
	Check("pulse: to 0 turns up", PlacementPulse::Building == -5 && PlacementPulse::BuildingStep == 1);

	// No range: nothing, not even a superweapon's.
	SuperWeaponTypeClass super;
	SuperWeaponTypeClass * supers[1] = {&super};
	LentArray<SuperWeaponTypeClass *> lent(SuperWeaponTypeClass::Array, supers, 1);
	super.Range = 2.0f;
	display.CurrentSWTypeIndex = 0;
	sensor.PsychicDetectionRadius = 0;
	rings.Drawn.clear();
	world.Tactical.DrawRadialIndicators();
	Check("building: no range, nothing", rings.Drawn.empty());

	// Not a building: the superweapon's ring, 126 leptons up and left of
	// the centre: (1282, 1282, 0) is (300, 150).
	placing.Kind = AbstractType::Unit;
	PlacementPulse::Super = 0;
	PlacementPulse::SuperStep = 1;
	rings.Drawn.clear();
	world.Tactical.DrawRadialIndicators();
	Check("super: one ring of 2", rings.Drawn.size() == 2 && Ring(rings, 0, 300, 150, 106, 53, 39524));
	Check("super: the pulse moved", PlacementPulse::Super == 10 && PlacementPulse::SuperStep == 1);
	display.CurrentBuilding = nullptr;

	// LineMultiplier 2, Range 1.5: rings of 0, 0.5, 1 and 1.5 cells, each a
	// pulse step on (20 to 50); the kept pulse moves once.
	super.LineMultiplier = 2;
	super.Range = 1.5f;
	PlacementPulse::Super = 0;
	rings.Drawn.clear();
	world.Tactical.DrawRadialIndicators();
	Check("super: four rings", rings.Drawn.size() == 8);
	if (rings.Drawn.size() == 8) {
		Check("super: the first, from the centre", Ring(rings, 0, 300, 150, 21, 10, 37443));
		Check("super: the second", Ring(rings, 2, 300, 150, 42, 21, 35395));
		Check("super: the third", Ring(rings, 4, 300, 150, 63, 31, 35363));
		Check("super: the last, the whole range", Ring(rings, 6, 300, 150, 84, 42, 33283));
	}
	Check("super: the kept pulse moved once", PlacementPulse::Super == 10 && PlacementPulse::SuperStep == 1);

	// No range, or none aimed: nothing.
	super.Range = 0.0f;
	rings.Drawn.clear();
	world.Tactical.DrawRadialIndicators();
	Check("super: no range, nothing", rings.Drawn.empty() && PlacementPulse::Super == 10);
	super.Range = 1.5f;
	display.CurrentSWTypeIndex = -1;
	world.Tactical.DrawRadialIndicators();
	Check("super: none aimed, nothing", rings.Drawn.empty());

	display.CurrentFoundation_CenterCell = CellStruct{0, 0};
	GameOptionsClass::Instance.UnitActionLines = savedLines;
	HouseClass::ArrayItems = savedHouses;
	HouseClass::ArrayCount = savedHouseCount;
	HouseClass::CurrentPlayer = nullptr;
	Drawing::RedShiftLeft = shifts[0];
	Drawing::RedShiftRight = shifts[1];
	Drawing::GreenShiftLeft = shifts[2];
	Drawing::GreenShiftRight = shifts[3];
	Drawing::BlueShiftLeft = shifts[4];
	Drawing::BlueShiftRight = shifts[5];
	DSurface::Temp = savedTemp;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
