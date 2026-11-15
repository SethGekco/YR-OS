// The map object's input round (GScreenClass::GetInputAndUpdate), the
// display layer's update and scroll entries, and the fog marks the main
// loop puts under fogged objects before drawing (wave 17b lower).
// Expected values by hand from the disassembly.
// VERIFIES 0x4F4320
// VERIFIES 0x4A9700
// VERIFIES 0x4A9840
// VERIFIES 0x4D2370
#include "w10a_world.h"
#include "w12a_typerules.h"
#include "w18g_layerupdate.h"

#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "foggedobject/foggedobjectclass.h"
#include "ui/gadgetclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"

#include <cstdio>

using namespace W10a;

namespace {

World * world = nullptr;

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	int GetX() const override { return X; }
	int GetY() const override { return Y; }
	int X = 0;
	int Y = 0;
};

// A button list head whose input round and redraw question the test
// answers; the round records the surface it ran on.
struct Head : GadgetClass
{
	unsigned Input() override
	{
		++Inputs;
		SurfaceSeen = DSurface::Temp;
		return Answer;
	}
	bool IsListToRedraw() override { return Redraw; }
	unsigned Answer = 0;
	bool Redraw = false;
	int Inputs = 0;
	Surface * SurfaceSeen = nullptr;
};

// The scroll layer's update reached with the mouse at `x`, `y`: the
// bottom strip put there (W18gLayers::Quiet), the tab layer's look at it
// shows the cursor (DisplayClass::CursorShown, cleared first).
void StripAt(W18gLayers::Quiet & layers, int x, int y)
{
	layers.Strip = RectangleStruct{x, y, 640, 32};
	DisplayClass::CursorShown = false;
}

void TestInput()
{
	DisplayClass & map = DisplayClass::Instance;
	Mouse mouse;
	mouse.X = 123;
	mouse.Y = 45;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	static InputManagerClass manager;
	InputManagerClass * const savedManager = InputManagerClass::Instance;
	InputManagerClass::Instance = &manager;
	GadgetClass * const savedButtons = DisplayClass::Buttons;

	// The map object's update (MouseClass::Update, 0x5BDDC0) is real: with
	// the cursor at rest it hands the key and the position to the scroll
	// layer's (0x6922E0, real since wave 18g), whose chain is held to what
	// shows them (W18gLayers::Quiet, the mouse not tracked): the position
	// by the bottom strip put under it (StripAt: the cursor shown), the key
	// by the options button's key (0x80F3: Game::SpecialDialog 1).
	W18gLayers::Quiet layers(true);
	int const savedCursor = map.MouseCursorIndex;
	map.MouseCursorIndex = 0;
	bool const savedShown = DisplayClass::CursorShown;

	// No button list, an empty queue: key 0, the mouse's position, the
	// update with both.
	DisplayClass::Buttons = nullptr;
	unsigned key = 99;
	int x = 0;
	int y = 0;
	StripAt(layers, 123, 45);
	Game::SpecialDialog = 0;
	map.GetInputAndUpdate(key, x, y);
	Check("no buttons, empty queue: key 0", key == 0);
	Check("no buttons: the mouse's position", x == 123 && y == 45);
	Check("no buttons: the update with the position, no key", DisplayClass::CursorShown && Game::SpecialDialog == 0);
	StripAt(layers, 124, 45);
	map.GetInputAndUpdate(key, x, y);
	Check("no buttons: the strip just right of the mouse, no cursor", !DisplayClass::CursorShown);

	// A queued key is taken (Check, then Get) and handed on.
	manager.Put(W18gLayers::OptionsKey);
	map.GetInputAndUpdate(key, x, y);
	Check("no buttons, a key queued: taken, handed on", key == 0x80F3 && Game::SpecialDialog == 1
		&& manager.Check() == 0);

	// A button list: its round's whole answer, the hidden surface as the
	// temporary one meanwhile, and the queue left alone.
	Surface * const savedTemp = DSurface::Temp;
	Surface * const savedHidden = DSurface::Hidden;
	Surface * const temp = reinterpret_cast<Surface *>(0x1000);
	Surface * const hidden = reinterpret_cast<Surface *>(0x2000);
	DSurface::Temp = temp;
	DSurface::Hidden = hidden;
	Head head;
	head.Answer = W18gLayers::OptionsKey;
	DisplayClass::Buttons = &head;
	manager.Put(0x41);
	unsigned char const redraws = map.Redraws;
	TacticalClass::Instance->Redrawing = false;
	mouse.X = -7;
	mouse.Y = 900;
	StripAt(layers, -7, 900);
	Game::SpecialDialog = 0;
	map.GetInputAndUpdate(key, x, y);
	Check("buttons: the round's whole answer, handed on", key == 0x80F3u && Game::SpecialDialog == 1);
	Check("buttons: run on the hidden surface, the temporary one back", head.Inputs == 1 && head.SurfaceSeen == hidden
		&& DSurface::Temp == temp);
	Check("buttons: the queue untouched", manager.Check() == 0x41);
	Check("buttons: the position", x == -7 && y == 900 && DisplayClass::CursorShown);
	Check("buttons: no redraw asked, none", !TacticalClass::Instance->Redrawing && map.Redraws == redraws);

	// A list that needs drawing asks for a redraw of mode 0: the tactical
	// view flagged, nothing counted.
	head.Redraw = true;
	Game::SpecialDialog = 0;
	map.GetInputAndUpdate(key, x, y);
	Check("buttons to redraw: the view flagged, no count", TacticalClass::Instance->Redrawing && map.Redraws == redraws
		&& head.Inputs == 2 && Game::SpecialDialog == 1);

	DSurface::Temp = savedTemp;
	DSurface::Hidden = savedHidden;
	DisplayClass::Buttons = savedButtons;
	map.MouseCursorIndex = savedCursor;
	DisplayClass::CursorShown = savedShown;
	manager.Get();
	InputManagerClass::Instance = savedManager;
	WWMouseClass::Instance = savedMouse;
}

void TestUpdateAndScroll()
{
	DisplayClass & map = DisplayClass::Instance;
	// Update is the GScreen part's: on an even frame the shake settles.
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 12;
	map.ScreenShakeX = 5;
	map.ScreenShakeY = -3;
	int const key = 0;
	Point2D const where{1, 2};
	map.Update(key, where);
	Check("update: the shake settles", map.ScreenShakeX == -4 && map.ScreenShakeY == 2);
	Unsorted::CurrentFrame = 13;
	map.Update(key, where);
	Check("update: odd frame, nothing", map.ScreenShakeX == -4 && map.ScreenShakeY == 2);
	map.ScreenShakeX = 0;
	map.ScreenShakeY = 0;
	Unsorted::CurrentFrame = savedFrame;

	// Scrolling: the clamp box of the scan test's map (MapRect 10 wide,
	// VisibleRect {1, 1, 8, 8}, a 100 x 50 view).
	TacticalClass & tactical = *TacticalClass::Instance;
	RectangleStruct const savedMapRect = map.MapRect;
	RectangleStruct const savedVisible = map.VisibleRect;
	RectangleStruct const savedView = DSurface::ViewBounds;
	map.MapRect = RectangleStruct{0, 0, 10, 10};
	map.VisibleRect = RectangleStruct{1, 1, 8, 8};
	DSurface::ViewBounds = RectangleStruct{0, 0, 100, 50};
	tactical.TacticalCoord1 = Point2D{0, 200};
	tactical.TacticalCoord2 = Point2D{7, 9};

	int distance = 0;
	Check("scroll test: no distance, false", !map.ScrollMap(2, &distance, false));
	distance = 5;
	Check("scroll test: east possible", map.ScrollMap(2, &distance, false));
	tactical.TacticalCoord1 = Point2D{-190, 200};
	Check("scroll test: west at the edge, not possible", !map.ScrollMap(6, &distance, false));
	Check("scroll test: the view not moved", tactical.TacticalCoord2.X == 7 && tactical.TacticalCoord2.Y == 9);

	// Really: scrolled by the distance, true, even at the edge or for 0.
	tactical.TacticalCoord1 = Point2D{0, 200};
	Check("scroll: south-east by 5, true", map.ScrollMap(3, &distance, true));
	Check("scroll: the target moved", tactical.TacticalCoord2.X == 12 && tactical.TacticalCoord2.Y == 14);
	distance = 0;
	Check("scroll: no distance, still true", map.ScrollMap(3, &distance, true));
	Check("scroll: no distance, not moved", tactical.TacticalCoord2.X == 12 && tactical.TacticalCoord2.Y == 14);

	map.MapRect = savedMapRect;
	map.VisibleRect = savedVisible;
	DSurface::ViewBounds = savedView;
}

void TestFoggedCells()
{
	world->Reset();
	unsigned const fogged = static_cast<unsigned>(CellFlag::Fogged);
	int const before = FoggedObjectClass::Array.Count;

	// A building whose type covers (0,0), (1,0) and (0,1) from (3, 4).
	BuildingTypeClass * const type = new BuildingTypeClass();
	static CellStruct three[4] = {{0, 0}, {1, 0}, {0, 1}, {0x7FFF, 0x7FFF}};
	type->FoundationData = three;
	FoggedObjectClass * const building = new FoggedObjectClass();
	building->CoveredType = AbstractType::Building;
	building->Location = CoordStruct{3 * 256 + 128, 4 * 256 + 128, 0};
	building->DrawRecords.AddItem(FoggedObjectClass::DrawRecord{type, 0, false, 0});

	// A building whose type has no foundation (the terminator alone):
	// nothing, not even its own cell.
	BuildingTypeClass * const bare = new BuildingTypeClass();
	FoggedObjectClass * const flat = new FoggedObjectClass();
	flat->CoveredType = AbstractType::Building;
	flat->Location = CoordStruct{9 * 256 + 10, 9 * 256 + 10, 0};
	flat->DrawRecords.AddItem(FoggedObjectClass::DrawRecord{bare, 0, false, 0});

	// Anything else: the cell under its position.
	FoggedObjectClass * const tree = new FoggedObjectClass();
	tree->CoveredType = AbstractType::Terrain;
	tree->Location = CoordStruct{7 * 256 + 255, 2 * 256, 0};

	// A building without a picture: the executable reads past the empty
	// vector; here it takes the position's cell (deliberate change).
	FoggedObjectClass * const empty = new FoggedObjectClass();
	empty->CoveredType = AbstractType::Building;
	empty->Location = CoordStruct{12 * 256, 12 * 256, 0};

	Check("fogged: all four listed", FoggedObjectClass::Array.Count == before + 4);
	FoggedObjectClass::MarkFoggedCells();
	Check("fogged: the building's three cells", (world->At(3, 4).Flags & fogged) != 0
		&& (world->At(4, 4).Flags & fogged) != 0 && (world->At(3, 5).Flags & fogged) != 0);
	Check("fogged: not beyond the foundation", (world->At(4, 5).Flags & fogged) == 0
		&& (world->At(2, 4).Flags & fogged) == 0);
	Check("fogged: a building without foundation cells, nothing", (world->At(9, 9).Flags & fogged) == 0);
	Check("fogged: the terrain object's cell", (world->At(7, 2).Flags & fogged) != 0
		&& (world->At(8, 2).Flags & fogged) == 0);
	Check("fogged: no picture, the position's cell", (world->At(12, 12).Flags & fogged) != 0);
	int marked = 0;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			if ((world->At(x, y).Flags & fogged) != 0) {
				++marked;
			}
		}
	}
	CheckIs("fogged: five cells in all", marked, 5);
	// The other flags stay.
	world->At(3, 4).Flags = 0x100;
	FoggedObjectClass::MarkFoggedCells();
	Check("fogged: or-ed in", world->At(3, 4).Flags == (0x100u | fogged));

	for (FoggedObjectClass * made : {building, flat, tree, empty}) {
		delete made;
	}
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world->At(x, y).Flags &= ~fogged;
		}
	}
	type->FoundationData = nullptr;
	delete type;
	delete bare;
}

} // namespace

int main()
{
	RulesToTheEnd(); // building types die announcing themselves to the rules
	world = new World;
	TestInput();
	TestUpdateAndScroll();
	TestFoggedCells();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
