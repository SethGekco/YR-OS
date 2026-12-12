// VERIFIES 0x5F4EC0 (ObjectClass::Unlimbo)
// VERIFIES 0x437050 (BuildingLightClass::Unlimbo)
// VERIFIES 0x5FD270 (OverlayClass::Unlimbo)
// VERIFIES 0x71D000 (TerrainClass::Unlimbo)
// VERIFIES 0x5FC380 (OverlayClass::OverlayClass)
// VERIFIES 0x5FE530 (OverlayTypeClass::SpawnAtMapCoords)
// Expected values by hand, from the pseudocode. Screen positions: an
// object at (1024, 512, 0) is at screen ((1024 * 60) / 2 - (512 * 60) / 2)
// / 256 = 60, ((1024 * 30) / 2 + (512 * 30) / 2) / 256 = 90; with the view
// at (10, 5) that is client (50, 85). The alpha shape is kept in map
// pixels: a picture of 21 x 9 centered on (60, 90) starts at 60 - 10 = 50,
// 90 - 4 = 86; its dirty area is in view pixels again: (40, 81).
#include "fakes.h"

#include "alphashape/alphashapeclass.h"
#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "layer/logicclass.h"
#include "library/library.h"
#include "linetrail/linetrail.h"
#include "map/mapclass.h"
#include "object/pointerexpirednotification.h"
#include "overlay/overlayclass.h"
#include "trigger/destroyedobjects.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"
#include "terraintype/terraintypeclass.h"

#include <cstdio>
#include <vector>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

struct World
{
	World()
	{
		ScenarioClass::Instance = &Scenario;
		RulesClass::Instance = &Rules;
	}
	ScenarioClass Scenario;
	RulesClass Rules;
};

World & TheWorld()
{
	static World world;
	return world;
}

// A 0x40000-entry map with cells only where the test puts them.
struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(16)
	{
		OldItems = MapClass::Instance.Cells.Items;
		OldCapacity = MapClass::Instance.Cells.Capacity;
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
		// The path finder's two arrays the executable makes with the map
		// ((Width + 1 + Height) squared entries: one for this empty
		// MapRect), which CellClass::RecalcAttributes writes unchecked.
		MapClass & map = MapClass::Instance;
		OldLevels = map.LevelAndPassability;
		OldLevels2 = map.LevelAndPassabilityStruct2pointer_70;
		OldValid = map.ValidMapCellCount;
		map.LevelAndPassability = &Levels;
		map.LevelAndPassabilityStruct2pointer_70 = &Levels2;
		map.ValidMapCellCount = 1;
	}
	~Board()
	{
		MapClass::Instance.Cells.Items = OldItems;
		MapClass::Instance.Cells.Capacity = OldCapacity;
		MapClass::Instance.LevelAndPassability = OldLevels;
		MapClass::Instance.LevelAndPassabilityStruct2pointer_70 = OldLevels2;
		MapClass::Instance.ValidMapCellCount = OldValid;
	}
	CellClass & Put(short x, short y)
	{
		CellClass & cell = Storage[Used++]; // never more than the sixteen made
		cell.MapCoords = CellStruct{x, y};
		Cells[y * 0x200 + x] = &cell;
		return cell;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	int Used = 0;
	CellClass ** OldItems;
	int OldCapacity;
	CellLevelPassabilityStruct Levels{};
	LevelAndPassabilityStruct2 Levels2{};
	CellLevelPassabilityStruct * OldLevels = nullptr;
	LevelAndPassabilityStruct2 * OldLevels2 = nullptr;
	int OldValid = 0;
};

// What the tests change, put back at the end.
struct Globals
{
	bool OldActive = Game::IsActive;
	int OldInit = Unsorted::ScenarioInit;
	int OldMode = SessionClass::Instance.GameMode;
	TacticalClass * OldTactical = TacticalClass::Instance;
	int OldDirty = Drawing::DirtyAreas.Count;
	int OldTrails = LineTrail::Array.Count;
	int OldLogic = LogicClass::Instance.Count;
	int OldDetail = GameOptionsClass::Instance.DetailLevel;
	~Globals()
	{
		Game::IsActive = OldActive;
		Unsorted::ScenarioInit = OldInit;
		SessionClass::Instance.GameMode = OldMode;
		TacticalClass::Instance = OldTactical;
		Drawing::DirtyAreas.Count = OldDirty;
		LineTrail::Array.Count = OldTrails;
		LogicClass::Instance.Count = OldLogic;
		GameOptionsClass::Instance.DetailLevel = OldDetail;
	}
};

// An object that says what Unlimbo asks of it.
class Placed : public FakeObject
{
public:
	explicit Placed(AbstractType kind = AbstractType::Bullet) : FakeObject(kind) {}
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override
	{
		++Asked;
		AskedCell = destination;
		AskedFacing = static_cast<int>(facing);
		AskedLevel = level;
		AskedSource = source;
		AskedAlt = alt;
		return Occupied;
	}
	bool Mark(MarkType mark) override
	{
		if (RefuseMark) {
			++Marks;
			LastMark = mark;
			LocationAtMark = Location;
			LimboAtMark = InLimbo;
			return false;
		}
		LocationAtMark = Location;
		LimboAtMark = InLimbo;
		return FakeObject::Mark(mark);
	}
	Layer InWhichLayer() const override { return NoLayer ? Layer::None : FakeObject::InWhichLayer(); }
	int OPENYR_SYSTEM_CALL Fetch_ID() const override { return Id; }

	mutable int Asked = 0;
	mutable CellClass * AskedCell = nullptr;
	mutable int AskedFacing = 0;
	mutable int AskedLevel = 0;
	mutable CellClass * AskedSource = nullptr;
	mutable bool AskedAlt = true;
	int Occupied = 0;
	bool RefuseMark = false;
	bool NoLayer = false;
	int Id = 7;
	CoordStruct LocationAtMark{};
	bool LimboAtMark = false;
};

// A type that moves what stands on it: the answer of slot 27.
class ShiftingType : public AnimTypeClass
{
public:
	CoordStruct * vt_entry_6C(CoordStruct * dest, CoordStruct * source) const override
	{
		Handed = source;
		*dest = CoordStruct{source->X + 11, source->Y - 7, source->Z + 3};
		return dest;
	}
	mutable CoordStruct * Handed = nullptr;
};

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

// Takes an object out of the game again the way the tests need: off its
// layer and the logic list.
void Withdraw(ObjectClass & object)
{
	DisplayClass::Instance.Remove(&object);
	if (object.IsInLogic) {
		LogicClass::Instance.RemoveObject(&object);
	}
}

void TestObjectUnlimbo(TacticalClass & tactical)
{
	// Placed, an object without a type reaches the executable's read of
	// its trail flag, a fault (FIX ObjectUnlimboNoType); library Alpha 3
	// passes it, as the fix does, so the typeless objects here are placed
	// with it chosen. (Objects with a type are not affected.)
	Library::Select(Library::Id::Alpha3);
	TheWorld();
	Globals globals;
	Board board;
	CellClass & cell = board.Put(4, 2);
	LayerClass & ground = LayerArray[static_cast<int>(Layer::Ground)];
	int const oldGround = ground.Count;
	int const logicBefore = LogicClass::Instance.Count;
	SessionClass::Instance.GameMode = 0;
	TacticalClass::Instance = nullptr;
	Drawing::DirtyAreas.Count = 0;
	Unsorted::ScenarioInit = 0;
	Game::IsActive = true;
	CoordStruct const where{1024, 512, 0};

	// Refusals: nowhere, no game, not in limbo, on the map, the cell taken.
	{
		Placed object;
		Check("unlimbo: not to the zero position", !object.ObjectClass::Unlimbo(CoordStruct{0, 0, 0}, DirType::North)
			&& object.Asked == 0 && object.InLimbo);
		Game::IsActive = false;
		Check("unlimbo: not while the game is inactive", !object.ObjectClass::Unlimbo(where, DirType::North)
			&& object.Asked == 0 && object.InLimbo && object.Marks == 0);
		Game::IsActive = true;
		object.InLimbo = false;
		Check("unlimbo: only from limbo", !object.ObjectClass::Unlimbo(where, DirType::North) && object.Asked == 0
			&& object.Marks == 0);
		object.InLimbo = true;
		object.IsOnMap = true;
		Check("unlimbo: not when on the map", !object.ObjectClass::Unlimbo(where, DirType::North) && object.Asked == 0
			&& object.Marks == 0);
		object.IsOnMap = false;
		object.Occupied = 3;
		object.NeedsRedraw = true;
		Check("unlimbo: not into a taken cell", !object.ObjectClass::Unlimbo(where, DirType::North));
		Check("unlimbo: the cell under the position was asked about", object.Asked == 1 && object.AskedCell == &cell
			&& object.AskedFacing == -1 && object.AskedLevel == -1 && object.AskedSource == nullptr && !object.AskedAlt);
		Check("unlimbo: a refused object is untouched", object.InLimbo && object.NeedsRedraw && object.Marks == 0
			&& Same(object.Location, CoordStruct{0, 0, 0}));

		// While the scenario is being set up nobody is asked.
		Unsorted::ScenarioInit = 1;
		object.NeedsRedraw = false;
		Check("unlimbo: during the scenario's setup the cell is not asked about",
			object.ObjectClass::Unlimbo(where, DirType::North) && object.Asked == 1);
		Check("unlimbo: placed at the position", !object.InLimbo && object.IsOnMap && Same(object.Location, where));
		Check("unlimbo: marked down once, after leaving limbo, at the new place", object.Marks == 1
			&& object.LastMark == MarkType::Down && !object.LimboAtMark && Same(object.LocationAtMark, where));
		Check("unlimbo: in the ground layer", object.LastLayer == Layer::Ground && ground.Count == oldGround + 1);
		Check("unlimbo: no type, no logic, no trail", !object.IsInLogic && LogicClass::Instance.Count == logicBefore
			&& object.LineTrailer == nullptr);
		Withdraw(object);
		Unsorted::ScenarioInit = 0;
	}

	// The mark refused: back in limbo, at the new place all the same.
	{
		Placed object;
		object.RefuseMark = true;
		object.NeedsRedraw = true;
		Check("unlimbo: refused by the mark", !object.ObjectClass::Unlimbo(where, DirType::East));
		Check("unlimbo: then in limbo again, moved, the redraw flag gone", object.InLimbo && object.Marks == 1
			&& !object.LimboAtMark && Same(object.Location, where) && !object.NeedsRedraw
			&& object.LastLayer == Layer::None && ground.Count == oldGround);
	}

	// A dead object is placed and nothing more.
	{
		static ShiftingType type;
		type.IsLogic = true;
		type.UseLineTrail = true;
		Placed object;
		object.TypePtr = &type;
		object.IsAlive = false;
		CoordStruct asked = where;
		Check("unlimbo: a dead object is placed", object.ObjectClass::Unlimbo(asked, DirType::North) && !object.InLimbo
			&& object.IsOnMap);
		Check("unlimbo: the type decides the place, from the caller's own position", type.Handed == &asked
			&& Same(object.Location, CoordStruct{1035, 505, 3}));
		Check("unlimbo: but a dead object joins nothing", object.LastLayer == Layer::None && ground.Count == oldGround
			&& !object.IsInLogic && object.LineTrailer == nullptr);
		object.IsAlive = true;
		type.IsLogic = false;
		type.UseLineTrail = false;
	}

	// An object that belongs to no layer is not handed to the display.
	{
		Placed object;
		object.NoLayer = true;
		Check("unlimbo: no layer", object.ObjectClass::Unlimbo(where, DirType::North) && object.LastLayer == Layer::None
			&& ground.Count == oldGround);
	}

	// The logic list: an object of a logic type joins it; in a multiplayer
	// game not one whose id is -2.
	{
		static AnimTypeClass type;
		type.IsLogic = true;
		struct Case
		{
			int Mode;
			int Id;
			bool Joins;
		};
		Case const cases[] = {
			{0, 7, true}, {0, -2, true}, {5, -2, true}, {3, -2, false}, {3, 7, true}, {1, -2, false},
		};
		bool ok = true;
		for (Case const & one : cases) {
			Placed object;
			object.TypePtr = &type;
			object.Id = one.Id;
			SessionClass::Instance.GameMode = one.Mode;
			bool const placed = object.ObjectClass::Unlimbo(where, DirType::North);
			bool const joined = object.IsInLogic && LogicClass::Instance.Count == logicBefore + 1;
			bool const stayedOut = !object.IsInLogic && LogicClass::Instance.Count == logicBefore;
			ok = ok && placed && (one.Joins ? joined : stayedOut);
			Withdraw(object);
		}
		Check("unlimbo: the logic list by game mode and id", ok);
		SessionClass::Instance.GameMode = 0;

		// A type that is not logic: never.
		type.IsLogic = false;
		{
			Placed object;
			object.TypePtr = &type;
			Check("unlimbo: not a logic type", object.ObjectClass::Unlimbo(where, DirType::North) && !object.IsInLogic);
			Withdraw(object);
		}
		type.IsLogic = true;
	}

	// A terrain object joins only when its type spawns ore.
	{
		static TerrainTypeClass tree;
		tree.IsLogic = true;
		{
			Placed object(AbstractType::Terrain);
			object.TypePtr = &tree;
			Check("unlimbo: a plain tree stays out of the logic list", object.ObjectClass::Unlimbo(where, DirType::North)
				&& !object.IsInLogic && LogicClass::Instance.Count == logicBefore);
			Withdraw(object);
		}
		tree.SpawnsTiberium = true;
		{
			Placed object(AbstractType::Terrain);
			object.TypePtr = &tree;
			Check("unlimbo: an ore tree joins it", object.ObjectClass::Unlimbo(where, DirType::North) && object.IsInLogic
				&& LogicClass::Instance.Count == logicBefore + 1);
			Withdraw(object);
		}
	}

	// A type with an alpha picture: a shape in map pixels, and its area in
	// view pixels dirty unless the scenario is being set up.
	{
		static AnimTypeClass type;
		SHPStruct image;
		image.Type = 0;
		image.Width = 21;
		image.Height = 9;
		image.Frames = 1;
		type.AlphaImage = &image;
		TacticalClass::Instance = &tactical;
		Point2D const oldPos = tactical.TacticalPos;
		tactical.TacticalPos = Point2D{10, 5};
		DynamicVectorClass<AlphaShapeClass *> & shapes = AlphaShapeClass::Array;
		DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidObject.Array;
		for (int init = 0; init < 2; ++init) {
			Unsorted::ScenarioInit = init;
			int const before = shapes.Count;
			Placed object;
			object.TypePtr = &type;
			Check("unlimbo: with an alpha picture", object.ObjectClass::Unlimbo(where, DirType::North));
			bool const made = shapes.Count == before + 1;
			Check("unlimbo: an alpha shape is made", made);
			if (made) {
				AlphaShapeClass * const shape = shapes.Items[before];
				Check("unlimbo: the shape is the object's, in map pixels", shape->AttachedTo == &object
					&& shape->Rect.X == 50 && shape->Rect.Y == 86 && shape->Rect.Width == 21 && shape->Rect.Height == 9);
				shapes.RemoveItem(before);
				int const index = listeners.FindItemIndex(shape);
				if (index != -1) {
					listeners.RemoveItem(index);
				}
				delete shape;
			}
			if (init == 0) {
				Check("unlimbo: the picture's area is dirty", Drawing::DirtyAreas.Count == 1
					&& Drawing::DirtyAreas.Items[0] == DirtyAreaStruct{RectangleStruct{40, 81, 21, 9}, true});
			} else {
				Check("unlimbo: no dirty area during the scenario's setup", Drawing::DirtyAreas.Count == 0);
			}
			Drawing::DirtyAreas.Count = 0;
			Withdraw(object);
		}
		Unsorted::ScenarioInit = 0;
		tactical.TacticalPos = oldPos;
		type.AlphaImage = nullptr;
		TacticalClass::Instance = nullptr;
	}

	// A type with a line trail: the type's color unless the rules force
	// one (any color but black).
	{
		static AnimTypeClass type;
		type.UseLineTrail = true;
		type.LineTrailColor = ColorStruct{10, 20, 30};
		type.LineTrailColorDecrement = 5;
		GameOptionsClass::Instance.DetailLevel = 2;
		RulesClass & rules = TheWorld().Rules;
		ColorStruct const oldForced = rules.LineTrailColorOverride;
		ColorStruct const forcedCases[] = {{0, 0, 0}, {0, 0, 9}, {7, 0, 0}, {0, 8, 0}};
		for (ColorStruct const & forced : forcedCases) {
			rules.LineTrailColorOverride = forced;
			int const before = LineTrail::Array.Count;
			Placed object;
			object.TypePtr = &type;
			Check("unlimbo: with a line trail", object.ObjectClass::Unlimbo(where, DirType::North));
			LineTrail * const trail = object.LineTrailer;
			bool const made = trail != nullptr && LineTrail::Array.Count == before + 1
				&& LineTrail::Array.Items[before] == trail;
			Check("unlimbo: a trail is made", made);
			if (made) {
				bool const black = forced.R == 0 && forced.G == 0 && forced.B == 0;
				ColorStruct const want = black ? type.LineTrailColor : forced;
				Check("unlimbo: the trail's color", trail->Color.R == want.R && trail->Color.G == want.G
					&& trail->Color.B == want.B);
				Check("unlimbo: the trail's decrement and owner", trail->Decrement == 5 && trail->Owner == &object);
				LineTrail::Array.RemoveItem(before);
				delete trail; // lets go of its owner
				Check("unlimbo: (the trail let go)", object.LineTrailer == nullptr);
			}
			Withdraw(object);
		}
		rules.LineTrailColorOverride = oldForced;
	}
	Check("unlimbo: the layers are as before", ground.Count == oldGround && LogicClass::Instance.Count == logicBefore);
	Library::Clear();
}

void TestBuildingLight()
{
	TheWorld();
	Globals globals;
	Board board;
	board.Put(4, 2);
	LayerClass & air = LayerArray[static_cast<int>(Layer::Air)];
	int const oldAir = air.Count;
	int const logicBefore = LogicClass::Instance.Count;
	Game::IsActive = true;
	Unsorted::ScenarioInit = 0;
	SessionClass::Instance.GameMode = 3;
	{
		// (The typeless light passes the executable's trail read, a fault,
		// with library Alpha 3: RockPatch 1.06's "spotlights work again".)
		Library::Select(Library::Id::Alpha3);
		static FakeBuildingLight light;
		ObjectClass & slot = light;
		Check("light: refused with ObjectClass's answer", !slot.Unlimbo(CoordStruct{0, 0, 0}, DirType::North)
			&& !light.IsInLogic && LogicClass::Instance.Count == logicBefore && light.InLimbo);
		Check("light: placed", light.BuildingLightClass::Unlimbo(CoordStruct{1024, 512, 0}, DirType::North)
			&& !light.InLimbo && light.IsOnMap);
		Check("light: in the air layer", light.LastLayer == Layer::Air && air.Count == oldAir + 1);
		Check("light: in the logic list although it has no type", light.IsInLogic
			&& LogicClass::Instance.Count == logicBefore + 1);
		Check("light: no trail for the typeless object", light.LineTrailer == nullptr);
		Withdraw(light);
		light.InLimbo = true;
		light.IsOnMap = false;
		Library::Clear();
	}
	Check("light: the layers are as before", air.Count == oldAir && LogicClass::Instance.Count == logicBefore);
}

void TestTerrain(TacticalClass & tactical)
{
	TheWorld();
	Globals globals;
	Board board;
	CellClass & under = board.Put(4, 2);
	CellClass * around[8];
	for (int i = 0; i < 8; ++i) {
		CellStruct const offset = Unsorted::AdjacentCell[i];
		around[i] = &board.Put(static_cast<short>(4 + offset.X), static_cast<short>(2 + offset.Y));
	}
	CellClass & far = board.Put(6, 2);
	Game::IsActive = true;
	Unsorted::ScenarioInit = 0;
	SessionClass::Instance.GameMode = 0;
	TacticalClass::Instance = &tactical;
	Point2D const oldPos = tactical.TacticalPos;
	tactical.TacticalPos = Point2D{10, 5};

	static OverlayTypeClass overlays[2];
	overlays[1].Tiberium = true;
	OverlayTypeClass::Array.Clear();
	OverlayTypeClass::Array.AddItem(&overlays[0]);
	OverlayTypeClass::Array.AddItem(&overlays[1]);

	static TerrainTypeClass type;
	{
		// Refused by ObjectClass: nothing counted.
		static FakeTerrain tree;
		tree.Type = &type;
		Check("terrain: refused with ObjectClass's answer", !tree.TerrainClass::Unlimbo(CoordStruct{0, 0, 0}, DirType::North));
		bool untouched = true;
		for (CellClass * cell : around) {
			untouched = untouched && cell->BlockedNeighbours == 0;
		}
		Check("terrain: then no neighbour is counted", untouched);

		// Placed on ore: the eight cells around count it, its screen
		// position is kept, the ore is gone.
		under.OverlayTypeIndex = 1;
		under.OverlayData = 9;
		tree.unknown_rect_D0 = RectangleStruct{1, 2, 3, 4};
		Check("terrain: placed", tree.TerrainClass::Unlimbo(CoordStruct{1024 + 255, 512 + 255, 0}, DirType::North)
			&& !tree.InLimbo && tree.IsOnMap);
		bool counted = true;
		for (CellClass * cell : around) {
			counted = counted && cell->BlockedNeighbours == 1;
		}
		Check("terrain: each of the eight cells around counts it", counted && under.BlockedNeighbours == 0
			&& far.BlockedNeighbours == 0);
		// (1279, 767, 0): ((1279 * 60) / 2 - (767 * 60) / 2) / 256 = (38370 -
		// 23010) / 256 = 60; ((1279 * 30) / 2 + (767 * 30) / 2) / 256 =
		// (19185 + 11505) / 256 = 119.
		Check("terrain: the map-pixel position is kept in the rectangle's last two words",
			tree.unknown_rect_D0.X == 1 && tree.unknown_rect_D0.Y == 2 && tree.unknown_rect_D0.Width == 60
			&& tree.unknown_rect_D0.Height == 119);
		Check("terrain: ore under it is removed", under.OverlayTypeIndex == -1 && under.OverlayData == 0);
		Withdraw(tree);
		tree.InLimbo = true;
		tree.IsOnMap = false;

		// Another overlay stays; the count is a byte and wraps.
		under.OverlayTypeIndex = 0;
		under.OverlayData = 9;
		around[3]->BlockedNeighbours = 255;
		Check("terrain: placed again", tree.TerrainClass::Unlimbo(CoordStruct{1024, 512, 0}, DirType::North));
		Check("terrain: an overlay that is not ore stays", under.OverlayTypeIndex == 0 && under.OverlayData == 9);
		Check("terrain: the count wraps as a byte", around[3]->BlockedNeighbours == 0 && around[0]->BlockedNeighbours == 2);
		Check("terrain: the position again", tree.unknown_rect_D0.Width == 60 && tree.unknown_rect_D0.Height == 90);
		Withdraw(tree);
		tree.InLimbo = true;
		tree.IsOnMap = false;
		tree.Type = nullptr;
	}
	OverlayTypeClass::Array.Clear();
	tactical.TacticalPos = oldPos;
}

// Drops the overlays made since `count` from the array (the class's
// destructor is not converted).
void DropOverlays(int count)
{
	while (OverlayClass::Array.Count > count) {
		OverlayClass * const last = OverlayClass::Array.Items[OverlayClass::Array.Count - 1];
		OverlayClass::Array.RemoveItem(OverlayClass::Array.Count - 1);
		Withdraw(*last);
		delete last;
	}
}

void TestOverlay()
{
	World & world = TheWorld();
	Globals globals;
	Board board;
	CellClass & cell = board.Put(4, 2);
	CellClass & wooded = board.Put(5, 2);
	static FakeTerrain tree;
	wooded.FirstObject = &tree;
	Game::IsActive = true;
	Unsorted::ScenarioInit = 0;
	SessionClass::Instance.GameMode = 0;
	int const before = OverlayClass::Array.Count;
	static OverlayTypeClass type;
	(void)cell;

	// Slot 54: a cell with a terrain object refuses.
	{
		static OverlayClass overlay;
		overlay.Type = &type;
		Check("overlay: not onto a tree", !overlay.Unlimbo(CoordStruct{5 * 256 + 255, 2 * 256 + 255, 0}, DirType::North)
			&& overlay.InLimbo);
		// OverlayClass::Mark (0x5FC570, converted in wave 15) stamps the
		// overlay into the cell (its type's index, data 0) and the object
		// then leaves: in limbo, off the map, not alive and listed in
		// DestroyedObjects (UnInit). The place is kept. While a scenario
		// loads (ScenarioInit) the cell is not asked IsClearToMove first.
		int const oldIndex = type.ArrayIndex;
		OverlayTypeClass::Array.AddItem(&type); // the cell reads its overlay's type back
		int const stamped = OverlayTypeClass::Array.Count - 1;
		type.ArrayIndex = stamped;
		Unsorted::ScenarioInit = 1;
		Check("overlay: onto a free cell, stamped into it and gone",
			overlay.Unlimbo(CoordStruct{4 * 256 + 255, 2 * 256 + 255, 0}, DirType::North) && overlay.InLimbo
				&& !overlay.IsOnMap && !overlay.IsAlive && overlay.Location.X == 4 * 256 + 255
				&& cell.OverlayTypeIndex == stamped && cell.OverlayData == 0
				&& DestroyedObjects.FindItemIndex(static_cast<AbstractClass *>(&overlay)) != -1);
		Unsorted::ScenarioInit = 0;
		type.ArrayIndex = oldIndex;
		cell.OverlayTypeIndex = -1;
		OverlayTypeClass::Array.RemoveItem(stamped);
		int const listed = DestroyedObjects.FindItemIndex(static_cast<AbstractClass *>(&overlay));
		if (listed != -1) {
			DestroyedObjects.RemoveItem(listed);
		}
		overlay.IsAlive = true;
		Withdraw(overlay);
		overlay.InLimbo = true;
		overlay.IsOnMap = false;
	}

	// The constructor: a new id, the array, and the middle of the cell.
	{
		int const oldId = world.Scenario.UniqueID;
		world.Scenario.UniqueID = 500;
		CellStruct const where{4, 2};
		OverlayClass * const overlay = new OverlayClass(&type, where, 3);
		Check("overlay ctor: the type and a new id", overlay->Type == &type && overlay->UniqueID == 501
			&& world.Scenario.UniqueID == 501);
		world.Scenario.UniqueID = oldId;
		Check("overlay ctor: listed", OverlayClass::Array.Count == before + 1
			&& OverlayClass::Array.Items[before] == overlay);
		// Placed (and, by OverlayClass::Mark, stamped into the cell and gone).
		Check("overlay ctor: placed in the middle of the cell", overlay->InLimbo && !overlay->IsOnMap && !overlay->IsAlive
			&& overlay->Location.X == 4 * 256 + 128 && overlay->Location.Y == 2 * 256 + 128 && overlay->Location.Z == 0);
		Check("overlay ctor: the owner being placed for is forgotten again", OverlayClass::PlacingOwnerIndex == -1);

		// Onto a tree: made and listed, but left in limbo.
		CellStruct const tree_cell{5, 2};
		OverlayClass * const refused = new OverlayClass(&type, tree_cell, -1);
		Check("overlay ctor: refused by a tree, listed all the same", refused->InLimbo && !refused->IsOnMap
			&& OverlayClass::Array.Count == before + 2 && OverlayClass::PlacingOwnerIndex == -1);

		// The zero cell: not placed at all.
		CellStruct const nowhere{0, 0};
		OverlayClass * const limbo = new OverlayClass(&type, nowhere, 2);
		Check("overlay ctor: the zero cell leaves it in limbo", limbo->InLimbo && !limbo->IsOnMap
			&& limbo->Location.X == 0 && limbo->Location.Y == 0 && OverlayClass::Array.Count == before + 3);
		// A cell with only one zero coordinate is a place.
		CellStruct const edge{4, 0};
		board.Put(4, 0);
		OverlayClass * const onEdge = new OverlayClass(&type, edge, -1);
		Check("overlay ctor: only the zero cell is nowhere", !onEdge->IsAlive && onEdge->Location.X == 4 * 256 + 128
			&& onEdge->Location.Y == 128);
		DropOverlays(before);
	}

	// The type's slot 32 makes one, for no house, and answers true.
	{
		CellStruct where{4, 2};
		OverlayTypeClass & slot = type;
		Check("overlay type: spawns", slot.SpawnAtMapCoords(&where, nullptr));
		bool const made = OverlayClass::Array.Count == before + 1;
		Check("overlay type: one overlay more", made);
		if (made) {
			OverlayClass * const overlay = OverlayClass::Array.Items[before];
			Check("overlay type: of this type, on the cell", overlay->Type == &type && overlay->InLimbo && !overlay->IsAlive
				&& overlay->Location.X == 4 * 256 + 128 && overlay->Location.Y == 2 * 256 + 128);
		}
		// Onto a tree: an overlay is made (and stays in limbo); true anyway.
		CellStruct treeCell{5, 2};
		Check("overlay type: true even when the overlay is refused", slot.SpawnAtMapCoords(&treeCell, nullptr)
			&& OverlayClass::Array.Count == before + 2 && OverlayClass::Array.Items[before + 1]->InLimbo);
		DropOverlays(before);
	}
	wooded.FirstObject = nullptr;
}

} // namespace

int main()
{
	// A static: zeroed before its constructor runs.
	static TacticalClass tactical;
	CellStruct const oldInvalid = MapClass::InvalidCell.MapCoords;

	TestObjectUnlimbo(tactical);
	TestBuildingLight();
	TestTerrain(tactical);
	TestOverlay();

	MapClass::InvalidCell.MapCoords = oldInvalid;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
