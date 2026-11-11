// VERIFIES 0x6FB170 (TechnoClass::CreateGap, slot 261),
// VERIFIES 0x6FB470 (TechnoClass::DestroyGap, slot 262),
// VERIFIES 0x5F4B10 (ObjectClass::DrawIfVisible, slot 65),
// VERIFIES 0x422C70 (AnimClass::DrawIfVisible) and
// VERIFIES 0x749B20 (VoxelAnimClass::DrawIfVisible).
// Expected values worked out by hand from the pseudocode and the
// disassembly. RadarClass::sub_657CE0 (0x657CE0) is converted (pinned in
// w11a_seams_test): without a game window it copies the terrain picture
// onto the radar's surface once, so the tests count those copies.
#include "w10a_world.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "display/displayclass.h"
#include "session/sessionclass.h"
#include "unittype/unittypeclass.h"
#include "voxelanim/voxelanimclass.h"

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

// A gap generator: a techno whose power can be switched.
class Gapper : public FakeTechno
{
public:
	using FakeTechno::FakeTechno;
	bool IsPowerOnline() const override { return Powered; }
	bool Powered = true;
};

// The nine cells within radius 1 + 1 of (6, 6): squared distance below 4.
bool Covered(int x, int y)
{
	int const dx = x - 6;
	int const dy = y - 6;
	return dx * dx + dy * dy < 4;
}

// Whether exactly the covered cells hold `inside` in `field` and every
// other cell `outside`.
template<class F>
bool Field(F field, int inside, int outside)
{
	for (int y = 1; y < 12; ++y) {
		for (int x = 1; x < 12; ++x) {
			int const want = Covered(x, y) ? inside : outside;
			if (field(world.At(x, y)) != want) {
				std::printf("  cell %d,%d holds %d, expected %d\n", x, y, field(world.At(x, y)), want);
				return false;
			}
		}
	}
	return true;
}

void ClearGapFields()
{
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			CellClass & cell = world.At(x, y);
			cell.ShroudCounter = 0;
			cell.GapsCoveringThisCell = 0;
			cell.unknown_13C = 0;
			cell.AltFlags = static_cast<unsigned>(AltCellFlag::Mapped) | static_cast<unsigned>(AltCellFlag::NoFog)
				| static_cast<unsigned>(AltCellFlag::ContainsBuilding);
		}
	}
}

void TestGaps()
{
	world.Reset();
	static UnitTypeClass type;
	type.GapRadiusInCells = 1;
	type.GapGenerator = true;
	static HouseClass player, enemy;
	player.ArrayIndex = 0;
	enemy.ArrayIndex = 1;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 3; // the player's house is CurrentPlayer
	// One whole-picture copy per radar redraw (RadarClass::sub_657CE0
	// with no game window).
	static int redraws;
	redraws = 0;
	struct RadarSurface : Surface
	{
		void * Lock(int, int) override { return nullptr; }
		bool Unlock() override { return true; }
		bool CopyFromPart(RectangleStruct const *, Surface *, RectangleStruct const *, bool, bool) override
		{
			++redraws;
			return true;
		}
	};
	static RadarSurface radarPicture;
	static RadarSurface terrainPicture;
	Surface * const savedRadarSurface = RadarClass::Instance.unknown_121C;
	Surface * const savedTerrainSurface = RadarClass::Instance.unknown_1220;
	void * const savedWindow = Game::hWnd;
	RadarClass::Instance.unknown_121C = &radarPicture;
	RadarClass::Instance.unknown_1220 = &terrainPicture;
	Game::hWnd = nullptr;
	unsigned const clear = static_cast<unsigned>(AltCellFlag::Mapped) | static_cast<unsigned>(AltCellFlag::NoFog);
	unsigned const other = static_cast<unsigned>(AltCellFlag::ContainsBuilding);
	auto const shroud = [](CellClass const & cell) { return cell.ShroudCounter; };
	auto const gaps = [](CellClass const & cell) { return cell.GapsCoveringThisCell; };
	auto const own = [](CellClass const & cell) { return cell.unknown_13C; };
	auto const flags = [](CellClass const & cell) { return static_cast<int>(cell.AltFlags); };

	Gapper gapper;
	gapper.TypePtr = &type;
	gapper.Owner = &enemy;
	gapper.Location = CoordStruct{6 * 256 + 128, 6 * 256 + 128, 0};

	// Nothing without a player, for a generator at work, or without power.
	ClearGapFields();
	HouseClass::CurrentPlayer = nullptr;
	gapper.CreateGap();
	Check("create: no player at this computer", !gapper.GeneratingGap && redraws == 0);
	HouseClass::CurrentPlayer = &player;
	gapper.GeneratingGap = true;
	gapper.CreateGap();
	Check("create: already generating", redraws == 0 && Field(gaps, 0, 0));
	gapper.GeneratingGap = false;
	gapper.Powered = false;
	gapper.CreateGap();
	Check("create: no power", !gapper.GeneratingGap && redraws == 0 && gapper.GapRadius == 0);
	gapper.Powered = true;

	// An enemy's generator covers the nine cells around it.
	player.Visionary = 1;
	world.At(6, 5).ShroudCounter = 1;  // a counter of 1 stays 1
	world.At(5, 6).ShroudCounter = -1; // a negative one stays, and the cell keeps its flags
	gapper.CreateGap();
	Check("create: generating, the radius from the type", gapper.GeneratingGap && gapper.GapRadius == 1);
	Check("create: every cell within radius + 1 counts a gap more", Field(gaps, 1, 0));
	world.At(6, 5).ShroudCounter = 1;
	Check("create: a counter of 1 stays 1, a negative one stays", world.At(6, 5).ShroudCounter == 1 && world.At(5, 6).ShroudCounter == -1);
	world.At(5, 6).ShroudCounter = 1; // for the field check
	Check("create: the shroud counters go up", Field(shroud, 1, 0));
	Check("create: a negative counter keeps the cell's flags", world.At(5, 6).AltFlags == (clear | other));
	world.At(5, 6).AltFlags = other;
	Check("create: covered cells lose Mapped and NoFog only", Field(flags, static_cast<int>(other), static_cast<int>(clear | other)));
	Check("create: an enemy's gap does not count for the player's side", Field(own, 0, 0));
	Check("create: the player's Visionary flag is cleared, the radar redrawn once", player.Visionary == 0 && redraws == 1);

	// DestroyGap without a spy satellite: only the gap count goes down.
	gapper.DestroyGap();
	Check("destroy: no longer generating", !gapper.GeneratingGap && redraws == 2);
	Check("destroy: the gap counts go down", Field(gaps, 0, 0));
	Check("destroy: without a spy satellite the shroud stays", Field(shroud, 1, 0)
		&& Field(flags, static_cast<int>(other), static_cast<int>(clear | other)));
	gapper.DestroyGap();
	Check("destroy: not generating, nothing", redraws == 2 && Field(gaps, 0, 0));

	// With a spy satellite the cells come back; a cell another gap still
	// covers does not.
	ClearGapFields();
	gapper.CreateGap();
	world.At(6, 6).GapsCoveringThisCell = 2;
	player.SpySatActive = true;
	gapper.DestroyGap();
	Check("destroy: with a spy satellite an uncovered cell is clear again", world.At(5, 6).ShroudCounter == 0
		&& world.At(5, 6).AltFlags == (clear | other) && world.At(5, 6).GapsCoveringThisCell == 0);
	Check("destroy: a cell under another gap stays covered", world.At(6, 6).GapsCoveringThisCell == 1
		&& world.At(6, 6).ShroudCounter == 1 && world.At(6, 6).AltFlags == other);
	player.SpySatActive = false;

	// The player's own generator: only the +0x13C count.
	ClearGapFields();
	gapper.Owner = &player;
	gapper.CreateGap();
	Check("create: the player's own gap counts in +0x13C only", Field(own, 1, 0) && Field(gaps, 0, 0) && Field(shroud, 0, 0)
		&& Field(flags, static_cast<int>(clear | other), static_cast<int>(clear | other)));
	gapper.DestroyGap();
	Check("destroy: the player's own gap", Field(own, 0, 0) && Field(gaps, 0, 0));
	// A defeated player sees everything: an enemy's gap counts the same way.
	gapper.Owner = &enemy;
	player.Defeated = true;
	gapper.CreateGap();
	Check("create: for a defeated player", Field(own, 1, 0) && Field(gaps, 0, 0));
	gapper.DestroyGap();
	Check("destroy: for a defeated player", Field(own, 0, 0));
	player.Defeated = false;

	// Height moves the centre down the screen: a cell for every 30 pixels.
	ClearGapFields();
	int const shift = TacticalClass::AdjustForZ(1000) / -30;
	Check("the test's height moves the centre", shift != 0);
	gapper.Location = CoordStruct{(6 - shift) * 256 + 128, (6 - shift) * 256 + 128, 1000};
	gapper.CreateGap();
	Check("create: the centre is moved by the height", Field(gaps, 1, 0));
	gapper.DestroyGap();
	gapper.Location = CoordStruct{6 * 256 + 128, 6 * 256 + 128, 0};

	// A radius set already is not taken from the type again.
	ClearGapFields();
	gapper.GapRadius = 0;
	type.GapRadiusInCells = 0;
	gapper.CreateGap();
	// Radius 0: squared distance below 1: the centre cell alone.
	Check("create: radius 0 covers the centre cell alone", world.At(6, 6).GapsCoveringThisCell == 1
		&& world.At(5, 6).GapsCoveringThisCell == 0 && world.At(6, 7).GapsCoveringThisCell == 0);
	gapper.DestroyGap();
	type.GapRadiusInCells = 1;

	// DisplayClass::UpdateAllSight / RemoveAllSight call the two slots of
	// gap generators that are not the player's (and of the player's own
	// discovered ones).
	{
		ClearGapFields();
		Gapper listed;
		listed.TypePtr = &type;
		listed.Owner = &enemy;
		listed.InLimbo = false;
		listed.Location = CoordStruct{6 * 256 + 128, 6 * 256 + 128, 0};
		int const before = redraws;
		DisplayClass::Instance.UpdateAllSight(false, false);
		Check("UpdateAllSight: an enemy gap generator starts its gap", listed.GeneratingGap && redraws == before + 1);
		DisplayClass::Instance.RemoveAllSight(false, false);
		Check("RemoveAllSight: and stops it", !listed.GeneratingGap && redraws == before + 2);
		type.GapGenerator = false;
		DisplayClass::Instance.UpdateAllSight(false, false);
		Check("UpdateAllSight: not for a type that is no gap generator", !listed.GeneratingGap && redraws == before + 2);
		type.GapGenerator = true;
	}

	HouseClass::CurrentPlayer = nullptr;
	SessionClass::Instance.GameMode = savedMode;
	RadarClass::Instance.unknown_121C = savedRadarSurface;
	RadarClass::Instance.unknown_1220 = savedTerrainSurface;
	Game::hWnd = savedWindow;
}

// --- slot 65 ---------------------------------------------------------------

// An object that records being drawn (slot 69).
class Drawn : public FakeObject
{
public:
	using FakeObject::FakeObject;
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override
	{
		++Draws;
		At = *location;
		Clip = *bounds;
	}
	mutable int Draws = 0;
	mutable Point2D At{};
	mutable RectangleStruct Clip{};
};

struct TestVoxelAnim : VoxelAnimClass
{
	void Update() override {}
	void DrawIt(Point2D const *, RectangleStruct const *) const override { ++Draws; }
	DamageState ReceiveDamage(int *, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *) override { return DamageState::Unaffected; }
	mutable int Draws = 0;
};

bool Is(RectangleStruct const & rect, int x, int y, int width, int height)
{
	if (rect.X == x && rect.Y == y && rect.Width == width && rect.Height == height) {
		return true;
	}
	std::printf("  got {%d, %d, %d, %d}\n", rect.X, rect.Y, rect.Width, rect.Height);
	return false;
}

void TestDrawIfVisible()
{
	world.Reset();
	void * const savedWindow = Game::hWnd;
	int window = 0;
	DSurface::ViewBounds = RectangleStruct{8, 16, 640, 400};
	CoordStruct const where{6 * 256 + 128, 6 * 256 + 128, 0};
	Point2D client;
	CoordStruct probe = where;
	Check("the test's position is on the view", world.Tactical.CoordsToClient(&probe, &client));
	CoordStruct const far{6 * 256 + 128, 200 * 256, 0};
	Point2D farClient;
	probe = far;
	Check("the far position is off the view", !world.Tactical.CoordsToClient(&probe, &farClient));

	Drawn object;
	object.Location = where;
	RectangleStruct bounds{0, 0, 700, 500};

	// With a window: only an object flagged for a redraw (or forced) that
	// is not in limbo.
	Game::hWnd = &window;
	object.InLimbo = false;
	object.NeedsRedraw = false;
	Check("draw: not flagged, not forced", !object.ObjectClass::DrawIfVisible(&bounds, false, 0) && object.Draws == 0
		&& Is(bounds, 0, 0, 700, 500));
	object.NeedsRedraw = true;
	object.InLimbo = true;
	Check("draw: in limbo", !object.ObjectClass::DrawIfVisible(&bounds, false, 0) && object.Draws == 0 && object.NeedsRedraw);
	Check("draw: in limbo, forced", !object.ObjectClass::DrawIfVisible(&bounds, true, 0) && object.Draws == 0);
	object.InLimbo = false;
	Check("draw: flagged", object.ObjectClass::DrawIfVisible(&bounds, false, 7) && object.Draws == 1 && !object.NeedsRedraw);
	// The bounds were cut to the view; nothing was cut off the view's
	// corner, so the position is the client position.
	Check("draw: the bounds cut to the view", Is(bounds, 8, 16, 640, 400) && Is(object.Clip, 8, 16, 640, 400));
	Check("draw: at the client position", object.At.X == client.X && object.At.Y == client.Y);
	bounds = RectangleStruct{0, 0, 700, 500};
	Check("draw: forced without the flag", object.ObjectClass::DrawIfVisible(&bounds, true, 0) && object.Draws == 2);

	// Without a window, or in Armageddon mode, flag and limbo do not count.
	Game::hWnd = nullptr;
	object.InLimbo = true;
	bounds = RectangleStruct{0, 0, 700, 500};
	Check("draw: without a window anything is drawn", object.ObjectClass::DrawIfVisible(&bounds, false, 0) && object.Draws == 3);
	Game::hWnd = &window;
	Unsorted::ArmageddonMode = true;
	bounds = RectangleStruct{0, 0, 700, 500};
	Check("draw: in Armageddon mode too", object.ObjectClass::DrawIfVisible(&bounds, false, 0) && object.Draws == 4);
	Unsorted::ArmageddonMode = false;
	Game::hWnd = nullptr;

	// Off the view: not drawn, but the flag is gone; a particle system is
	// drawn all the same.
	object.Location = far;
	object.NeedsRedraw = true;
	bounds = RectangleStruct{0, 0, 700, 500};
	Check("draw: off the view", !object.ObjectClass::DrawIfVisible(&bounds, false, 0) && object.Draws == 4 && !object.NeedsRedraw
		&& Is(bounds, 0, 0, 700, 500));
	Drawn system(AbstractType::ParticleSystem);
	system.Location = far;
	Check("draw: a particle system off the view is drawn", system.ObjectClass::DrawIfVisible(&bounds, false, 0) && system.Draws == 1
		&& system.At.X == farClient.X && system.At.Y == farClient.Y);
	object.Location = where;

	// The cut: bounds inside the view move the position by what was cut
	// off the view's left and top.
	bounds = RectangleStruct{100, 50, 200, 100};
	object.ObjectClass::DrawIfVisible(&bounds, false, 0);
	Check("cut: bounds inside the view stay", Is(bounds, 100, 50, 200, 100));
	Check("cut: the position moves by the view's corner less the bounds'", object.At.X == client.X + (8 - 100)
		&& object.At.Y == client.Y + (16 - 50));
	// Overlapping the view's left and top edge: -10 .. 90 by 0 .. 100
	// against 8 .. 648 by 16 .. 416.
	bounds = RectangleStruct{-10, 0, 100, 100};
	object.ObjectClass::DrawIfVisible(&bounds, false, 0);
	Check("cut: an overlap at the view's corner", Is(bounds, 8, 16, 82, 84) && object.At.X == client.X && object.At.Y == client.Y);
	// Overlapping the right and bottom edge.
	bounds = RectangleStruct{600, 400, 100, 100};
	object.ObjectClass::DrawIfVisible(&bounds, false, 0);
	Check("cut: an overlap at the far corner", Is(bounds, 600, 400, 48, 16) && object.At.X == client.X - 592
		&& object.At.Y == client.Y - 384);
	// No overlap, or empty bounds: all zero, and still drawn.
	int const draws = object.Draws;
	bounds = RectangleStruct{700, 50, 20, 20};
	Check("cut: bounds beside the view give an empty rectangle", object.ObjectClass::DrawIfVisible(&bounds, false, 0)
		&& Is(bounds, 0, 0, 0, 0) && object.Draws == draws + 1 && object.At.X == client.X);
	bounds = RectangleStruct{100, 500, 20, 20};
	object.ObjectClass::DrawIfVisible(&bounds, false, 0);
	Check("cut: bounds below the view", Is(bounds, 0, 0, 0, 0));
	bounds = RectangleStruct{100, 50, 0, 20};
	object.ObjectClass::DrawIfVisible(&bounds, false, 0);
	Check("cut: empty bounds", Is(bounds, 0, 0, 0, 0));
	DSurface::ViewBounds = RectangleStruct{8, 16, 0, 400};
	bounds = RectangleStruct{100, 50, 20, 20};
	object.ObjectClass::DrawIfVisible(&bounds, false, 0);
	Check("cut: an empty view", Is(bounds, 0, 0, 0, 0));
	DSurface::ViewBounds = RectangleStruct{8, 16, 640, 400};

	// AnimClass: nothing while it waits out its loop delay.
	{
		static AnimTypeClass animType;
		animType.End = 4;
		animType.LoopEnd = 4;
		animType.MiddleFrameIndex = 2;
		int const anims = AnimClass::Array.Count;
		AnimClass * const anim = new AnimClass(&animType, where, 3, 1, 0x600u, 0, false);
		anim->Location = where;
		anim->NeedsRedraw = true;
		bounds = RectangleStruct{0, 0, 700, 500};
		Check("anim: waiting out its delay, nothing", !anim->DrawIfVisible(&bounds, true, 0) && anim->NeedsRedraw
			&& Is(bounds, 0, 0, 700, 500));
		anim->LoopDelay = 0;
		Check("anim: no delay, ObjectClass's body", anim->DrawIfVisible(&bounds, true, 0) && !anim->NeedsRedraw
			&& Is(bounds, 8, 16, 640, 400));
		AnimClass::Array.Count = anims;
		delete anim;
	}

	// VoxelAnimClass: flagged for a redraw over a cell the player sees
	// without fog.
	{
		Game::hWnd = &window;
		TestVoxelAnim voxel;
		voxel.InLimbo = false;
		voxel.Location = where;
		CellClass & under = world.At(6, 6);
		under.AltFlags = 0;
		voxel.NeedsRedraw = false;
		bounds = RectangleStruct{0, 0, 700, 500};
		Check("voxel anim: over a fogged cell and not flagged, nothing", !voxel.DrawIfVisible(&bounds, false, 5) && voxel.Draws == 0);
		under.AltFlags = static_cast<unsigned>(AltCellFlag::NoFog);
		Check("voxel anim: over a clear cell it is flagged and drawn", voxel.DrawIfVisible(&bounds, false, 5) && voxel.Draws == 1
			&& !voxel.NeedsRedraw);
		under.AltFlags = 0;
		Game::hWnd = nullptr;
	}

	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
	Game::hWnd = savedWindow;
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;

	TestGaps();
	TestDrawIfVisible();

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
