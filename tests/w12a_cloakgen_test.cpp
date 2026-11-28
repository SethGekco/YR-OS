// A building's cloak step and its cloak generator (wave 12a).
// VERIFIES 0x454DB0 (BuildingClass::UpdateCloak)
// VERIFIES 0x7BB920 (XSurface::FillCircle)
//
// Expected values by hand from the disassembly (the circles from the
// midpoint steps: d = 3 - 2r, then 6 + 4b while d < 0, else 10 + 4(b - a)
// and one row in). The cloak slots the step calls (168 IsReadyToCloak,
// 169 ShouldNotBeCloaked, 279 Uncloak, 280 Cloak), the look (26) and the
// power (212) are the test building's recorders; the animations'
// translucency (0x452170, inlined) is read on a fake animation; the cells'
// house bits (0x4870B0, 0x487110, 0x487130) and the units told (slot 264)
// are read on the 16 x 16 world.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "anim/animclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "graphics/surface.h"
#include "runtime/fixes.h"

#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

// A building whose cloak, look and power slots are recorders.
class Gen : public FakeBuilding
{
public:
	bool IsReadyToCloak() const override
	{
		++ReadyAsked;
		return Ready;
	}
	bool ShouldNotBeCloaked() const override
	{
		++NotCloakedAsked;
		return NotCloaked;
	}
	void Cloak(bool silent) override
	{
		++Cloaks;
		LastSilent = silent;
	}
	void Uncloak(bool silent) override
	{
		++Uncloaks;
		LastSilent = silent;
	}
	int VisualCharacter(short, HouseClass *) const override { return Look; }
	bool IsPowerOnline() const override { return Online; }
	void Sensed() override { ++Told; }
	bool Ready = false;
	bool NotCloaked = false;
	int Look = 0;
	bool Online = true;
	mutable int ReadyAsked = 0;
	mutable int NotCloakedAsked = 0;
	int Cloaks = 0;
	int Uncloaks = 0;
	bool LastSilent = true;
	int Told = 0;
};

// A unit that counts being told of a sensor or cloak (slot 264).
class Watcher : public FakeUnit
{
public:
	void Sensed() override { ++Told; }
	int Told = 0;
};

// The cell of the world at (x, y), as the map's cells hold it.
CoordStruct Centre(int x, int y)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

// Whether the 11 x 11 picture has `color` exactly where `inside` says.
template<class Inside>
bool Picture(unsigned char const * pixels, int size, unsigned char color, Inside inside)
{
	for (int y = 0; y < size; ++y) {
		for (int x = 0; x < size; ++x) {
			unsigned char const expected = inside(x, y) ? color : 0;
			if (pixels[y * size + x] != expected) {
				std::printf("pixel (%d, %d): %d, expected %d\n", x, y, pixels[y * size + x], expected);
				return false;
			}
		}
	}
	return true;
}

void Test_FillCircle()
{
	unsigned char block[11 * 11];
	BSurface surface(11, 11, 1, block);
	RectangleStruct whole;
	surface.Fill(0);
	// Radius 3 at (5, 5): rows 2 and 8 x 4..6, rows 3 and 7 x 3..7, rows
	// 4 to 6 x 2..8 (a = 3, 3, 2; b = 0, 1, 2).
	surface.FillCircle(5, 5, 3, *surface.GetRect(&whole), 7);
	Check("circle: radius 3", Picture(block, 11, 7, [](int x, int y) {
		int const reach[11] = {-1, -1, 1, 2, 3, 3, 3, 2, 1, -1, -1};
		return reach[y] >= 0 && x >= 5 - reach[y] && x <= 5 + reach[y];
	}));

	// Radius 0: the centre alone.
	surface.Fill(0);
	surface.FillCircle(5, 5, 0, *surface.GetRect(&whole), 3);
	Check("circle: radius 0 is one pixel", Picture(block, 11, 3, [](int x, int y) { return x == 5 && y == 5; }));

	// In the corner: the rows off the surface are cut. Row 0 and row 1
	// x 0..2 (from x -2..2), row 2 x 0..1 (the b = 1 row of -1..1).
	surface.Fill(0);
	surface.FillCircle(0, 0, 2, *surface.GetRect(&whole), 9);
	Check("circle: cut at the edges", Picture(block, 11, 9, [](int x, int y) {
		return (y <= 1 && x <= 2) || (y == 2 && x <= 1);
	}));
}

struct Site
{
	Site()
	{
		world.Reset();
		House.ArrayIndex = 2;
		Type.Shape = Foundation::_1x1;
		Building.Type = &Type;
		Building.Owner = &House;
		Building.Location = Centre(8, 8);
		Building.Anims[0] = &Anim;
		Building.Anims[20] = &Last;
	}
	~Site()
	{
		Building.Anims[0] = nullptr;
		Building.Anims[20] = nullptr;
		Retire(Building); // the destructor is real (tests/fakes.h)
		Game::IsActive = false;
		BuildingClass::CloakMask = nullptr;
		world.Reset();
	}
	HouseClass House;
	BuildingTypeClass Type;
	FakeAnim Anim;
	FakeAnim Last;
	Gen Building;
};

// One step from `state` and `level`.
void Step(Site & site, int state, int level)
{
	site.Building.CloakState = state;
	site.Building.Translucency = static_cast<char>(level);
	site.Building.NeedsRedraw = false;
	site.Building.BuildingClass::UpdateCloak(false);
}

void Test_States()
{
	Site site;
	Gen & building = site.Building;

	// No type: nothing at all.
	building.Type = nullptr;
	Step(site, 1, 3);
	Check("no type: nothing", building.Translucency == 3 && building.CloakState == 1 && !building.NeedsRedraw);
	building.Type = &site.Type;

	// Cloaking: one level more a step, a redraw at 1, 6 and 11.
	Step(site, 1, 0);
	Check("cloaking: 0 to 1, redrawn", building.Translucency == 1 && building.NeedsRedraw && building.CloakState == 1
		&& site.Anim.TranslucencyLevel == 1 && site.Last.TranslucencyLevel == 1);
	Step(site, 1, 6);
	Check("cloaking: 6 to 7, not redrawn", building.Translucency == 7 && !building.NeedsRedraw
		&& site.Anim.TranslucencyLevel == 7);
	Step(site, 1, 10);
	Check("cloaking: 10 to 11, redrawn", building.Translucency == 11 && building.NeedsRedraw);
	Check("cloaking: the slots are not asked", building.ReadyAsked == 0 && building.NotCloakedAsked == 0);
	// The last level: cloaked; hidden from view (look 5) the animations
	// take 16. Cloaked, the building is asked whether it should not be.
	building.Look = 5;
	Step(site, 1, 14);
	Check("cloaking: 14 to 15, cloaked", building.Translucency == 15 && building.CloakState == 2
		&& site.Anim.TranslucencyLevel == 16 && site.Last.TranslucencyLevel == 16);
	Check("cloaked: asked whether it should not be; it may be", building.NotCloakedAsked == 1
		&& building.Uncloaks == 0);
	building.Look = 0;
	// Quirk: cloaking at 15 already stays cloaking.
	site.Anim.TranslucencyLevel = 0;
	Step(site, 1, 15);
	Check("cloaking at 15: left so", building.Translucency == 15 && building.CloakState == 1
		&& site.Anim.TranslucencyLevel == 0 && !building.NeedsRedraw);

	// Uncloaking: one level less a step, a redraw at 10, 5 and 0.
	Step(site, 3, 15);
	Check("uncloaking: 15 to 14, not redrawn", building.Translucency == 14 && !building.NeedsRedraw
		&& building.CloakState == 3 && site.Anim.TranslucencyLevel == 14);
	Step(site, 3, 6);
	Check("uncloaking: 6 to 5, redrawn", building.Translucency == 5 && building.NeedsRedraw);
	int const asked = building.ReadyAsked;
	Step(site, 3, 1);
	Check("uncloaking: 1 to 0, uncloaked, redrawn", building.Translucency == 0 && building.CloakState == 0
		&& building.NeedsRedraw && site.Anim.TranslucencyLevel == 0);
	Check("uncloaked: asked whether it is ready to cloak, it is not", building.ReadyAsked == asked + 1
		&& building.Cloaks == 0);
	Step(site, 3, 0);
	Check("uncloaking at 0: stays 0, uncloaked, redrawn", building.Translucency == 0 && building.CloakState == 0
		&& building.NeedsRedraw);
	Step(site, 3, -1);
	Check("uncloaking below 0: nothing", building.Translucency == -1 && building.CloakState == 3 && !building.NeedsRedraw);

	// The slots.
	building.NotCloaked = true;
	Step(site, 2, 15);
	Check("cloaked and should not be: Uncloak(false)", building.Uncloaks == 1 && !building.LastSilent
		&& building.Cloaks == 0);
	building.NotCloaked = false;
	Step(site, 2, 15);
	Check("cloaked and may be: nothing", building.Uncloaks == 1 && building.Cloaks == 0);
	building.Ready = true;
	building.LastSilent = true;
	Step(site, 0, 0);
	Check("uncloaked and ready: Cloak(false)", building.Cloaks == 1 && !building.LastSilent);
	building.Ready = false;
	building.NotCloaked = true;
	Step(site, 1, 14);
	Check("cloaked this step and should not be: Uncloak at once", building.CloakState == 2 && building.Uncloaks == 2);
	building.NotCloaked = false;
}

unsigned const Bit = 1u << 2; // house 2

bool Cloaked(int x, int y)
{
	return (world.At(x, y).CloakedByHouses & Bit) != 0;
}

// Whether exactly the cells `inside` says carry the house's bit.
template<class Inside>
bool Cover(Inside inside)
{
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			if (Cloaked(x, y) != inside(x, y)) {
				std::printf("cell (%d, %d): %d\n", x, y, Cloaked(x, y) ? 1 : 0);
				return false;
			}
		}
	}
	return true;
}

// Around (8, 8): the plus of radius 1 and the disc of radius 2 (rows 6 and
// 10 x 7..9, rows 7 to 9 x 6..10).
bool Plus(int x, int y)
{
	return (y == 8 && x >= 7 && x <= 9) || (x == 8 && (y == 7 || y == 9));
}

bool Disc(int x, int y)
{
	if (y == 6 || y == 10) {
		return x >= 7 && x <= 9;
	}
	return y >= 7 && y <= 9 && x >= 6 && x <= 10;
}

// Another generator of the same type at (x, y).
void Stand(Gen & other, BuildingTypeClass & type, int x, int y)
{
	other.Type = &type;
	other.Location = Centre(x, y);
	other.IsAlive = true;
	other.HasCloakingData = 0;
}

void Test_Generator()
{
	Site site;
	Gen & building = site.Building;
	BuildingTypeClass & type = site.Type;
	type.CloakGenerator = true;
	type.CloakRadiusInCells = 2;
	building.IsAlive = true;
	building.InLimbo = false;
	// Cloaking at 15: no cloak slot is asked.
	building.CloakState = 1;
	building.Translucency = 15;
	Game::IsActive = true; // the cells' GetBuilding answers only in a game

	unsigned char block[9 * 9];
	BSurface mask(9, 9, 1, block);
	BuildingClass::CloakMask = &mask;

	// On the map: the generator at (8, 8), a unit on (7, 8), another
	// building of the house centred on (10, 8) and one of another house on
	// (6, 9).
	static HouseClass stranger;
	stranger.ArrayIndex = 5;
	BuildingTypeClass plain;
	plain.Shape = Foundation::_1x1;
	Gen neighbour;
	neighbour.Type = &plain;
	neighbour.Owner = &site.House;
	neighbour.Location = Centre(10, 8);
	Gen foreign;
	foreign.Type = &plain;
	foreign.Owner = &stranger;
	foreign.Location = Centre(6, 9);
	Watcher watcher;
	world.At(8, 8).FirstObject = &building;
	world.At(7, 8).FirstObject = &watcher;
	world.At(10, 8).FirstObject = &neighbour;
	world.At(6, 9).FirstObject = &foreign;

	// Nothing to do: no cloaking data, or (only under FIX
	// CloakGeneratorNoMask: the executable calls through it) no mask.
	building.HasCloakingData = 0;
	building.BuildingClass::UpdateCloak(false);
	if constexpr (Fixes::Enabled) {
		BuildingClass::CloakMask = nullptr;
		building.HasCloakingData = 1;
		building.BuildingClass::UpdateCloak(false);
		BuildingClass::CloakMask = &mask;
	}
	building.HasCloakingData = 1;
	Check("no data, no mask: nothing", building.CloakRadius == 0 && Cover([](int, int) { return false; }));

	// Growing. Radius 1, the plus, walked by rows: (8, 7), (7, 8), then the
	// generator's own centre (8, 8), where a building of the house stands
	// centred: the step is taken back there.
	building.BuildingClass::UpdateCloak(false);
	Check("grow 1: up to its own centre, then back to 0", building.CloakRadius == 0 && building.HasCloakingData == 1
		&& Cover([](int x, int y) { return (x == 8 && y == 7) || (y == 8 && (x == 7 || x == 8)); }));
	Check("grow 1: the unit on a new cell is told", watcher.Told == 1);
	building.BuildingClass::UpdateCloak(false);
	Check("grow 1 again: the rest of the plus", building.CloakRadius == 1 && Cover(Plus) && watcher.Told == 1);
	// Radius 2: the disc, until the neighbour's centre (10, 8) on row 8.
	building.BuildingClass::UpdateCloak(false);
	Check("grow 2: up to the neighbour's centre, back to 1", building.CloakRadius == 1 && Cover([](int x, int y) {
		return (Disc(x, y) && y <= 8) || Plus(x, y);
	}));
	// Again: the rest; the other house's building is no reason to stop.
	building.BuildingClass::UpdateCloak(false);
	Check("grow 2 again: the disc", building.CloakRadius == 2 && Cover(Disc));
	Check("buildings are not told", neighbour.Told == 0 && foreign.Told == 0 && building.Told == 0 && watcher.Told == 1);
	building.BuildingClass::UpdateCloak(false);
	Check("full size: done", building.HasCloakingData == 0 && building.CloakRadius == 2 && Cover(Disc));
	// Quirk: each step that walked locked the mask and never unlocked it.
	Check("the mask locked once a walking step", mask.LockLevel == 4);

	// Shrinking (not forced). Radius 1: the ring goes, until the
	// neighbour's centre: back to 2.
	building.HasCloakingData = static_cast<char>(-1);
	building.BuildingClass::UpdateCloak(false);
	Check("shrink 1: the ring up to the neighbour, back to 2", building.CloakRadius == 2 && Cover([](int x, int y) {
		return Plus(x, y) || (Disc(x, y) && y >= 9);
	}));
	building.BuildingClass::UpdateCloak(false);
	Check("shrink 1 again: the plus left", building.CloakRadius == 1 && Cover(Plus));

	// The generators nearby, for when the cloak is gone: within
	// (2 + 2) * 2 cells (squared distance below 64) and ready, they grow
	// theirs again.
	Gen near, nearSmall, far, dead, offline, busy;
	Stand(near, type, 12, 8);      // 16: restarted, its full radius from 0
	near.CloakRadius = 2;
	Stand(nearSmall, type, 8, 12); // 16: restarted, radius 1 less
	nearSmall.CloakRadius = 1;
	Stand(far, type, 8, 0);        // 64: too far
	Stand(dead, type, 9, 9);
	dead.IsAlive = false;
	Stand(offline, type, 9, 9);
	offline.Online = false;
	Stand(busy, type, 9, 9);
	busy.HasCloakingData = 1;
	busy.CloakRadius = 1;
	BuildingClass * items[9] = {&building, &neighbour, &foreign, &near, &nearSmall, &far, &dead, &offline, &busy};
	LentArray<BuildingClass *> lent(BuildingClass::Array, items, 9);

	// Radius 0: the whole disc goes, up to its own centre: back to 1.
	building.BuildingClass::UpdateCloak(false);
	Check("shrink 0: up to its own centre, back to 1", building.CloakRadius == 1 && Cover([](int x, int y) {
		return (x == 9 && y == 8) || (x == 8 && y == 9);
	}));
	Check("shrink 0: the unit told again", watcher.Told == 2);
	Check("shrink 0: not gone yet, nobody restarted", near.HasCloakingData == 0);
	building.BuildingClass::UpdateCloak(false);
	Check("shrink 0 again: gone", building.CloakRadius == 0 && Cover([](int, int) { return false; }));
	Check("restarted: a near one at full size from 0", near.HasCloakingData == 1 && near.CloakRadius == 0
		&& near.NeedsRedraw);
	Check("restarted: a near one, one step less", nearSmall.HasCloakingData == 1 && nearSmall.CloakRadius == 0);
	Check("not restarted: too far, dead, offline or busy", far.HasCloakingData == 0 && dead.HasCloakingData == 0
		&& offline.HasCloakingData == 0 && busy.HasCloakingData == 1 && busy.CloakRadius == 1);
	Check("not restarted: no generator", neighbour.HasCloakingData == 0 && foreign.HasCloakingData == 0);
	building.BuildingClass::UpdateCloak(false);
	Check("shrunk to nothing: done", building.HasCloakingData == 0);

	// Forced (as the destructor does): its own centre does not stop it.
	for (int y = 7; y <= 9; ++y) {
		for (int x = 7; x <= 9; ++x) {
			if (Plus(x, y)) {
				world.At(x, y).CloakedByHouses |= Bit;
			}
		}
	}
	building.HasCloakingData = static_cast<char>(-1);
	building.CloakRadius = 1;
	{
		LentArray<BuildingClass *> none(BuildingClass::Array, items, 0);
		building.BuildingClass::UpdateCloak(true);
	}
	Check("forced: gone in one step", building.CloakRadius == 0 && Cover([](int, int) { return false; }));

	world.At(8, 8).FirstObject = nullptr;
	world.At(7, 8).FirstObject = nullptr;
	world.At(10, 8).FirstObject = nullptr;
	world.At(6, 9).FirstObject = nullptr;
	for (Gen * one : {&neighbour, &foreign, &near, &nearSmall, &far, &dead, &offline, &busy}) {
		Retire(*one); // the destructor is real (tests/fakes.h)
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World instance;
	worldPointer = &instance;
	Test_FillCircle();
	Test_States();
	Test_Generator();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
