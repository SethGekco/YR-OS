// VERIFIES 0x5F4730 (ObjectClass::GetDimensions, slot 74),
// VERIFIES 0x5F4870 (ObjectClass::GetRenderDimensions, slot 75),
// VERIFIES 0x4D0EF0 (FoggedObjectClass building constructor),
// VERIFIES 0x457AA0 (BuildingClass::FreezeInFog),
// VERIFIES 0x4870B0 (CellClass::CloakGen_InclHouse),
// VERIFIES 0x6FBDC0 (TechnoClass::IsReadyToCloak, slot 168),
// VERIFIES 0x7036C0 (TechnoClass::Uncloak, slot 279),
// VERIFIES 0x703770 (TechnoClass::Cloak, slot 280),
// VERIFIES 0x6F4EB0 (TechnoClass::Sensed, slot 264),
// VERIFIES 0x4DE7B0 (FootClass::AddSensorsAt, slot 314),
// VERIFIES 0x4DE940 (FootClass::RemoveSensorsAt, slot 315),
// VERIFIES 0x455820 (BuildingClass::SensorArrayActivate, slot 317),
// VERIFIES 0x4556D0 (BuildingClass::SensorArrayDeactivate, slot 318) and
// VERIFIES 0x40DD20 (the second copy of AbstractClass::AsTechno).
// Expected values worked out by hand from the pseudocode and the
// disassembly (screen positions: x = 30 X - 30 Y over 256, y = 15 X + 15 Y
// over 256, less the view's corner).
#include "fakes.h"

#include "animtype/animtypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "foggedobject/foggedobjectclass.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "locomotion/jumpjetlocomotionclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "tactical/tacticalclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <vector>
#include "w12a_typerules.h"

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Same(RectangleStruct const & r, int x, int y, int w, int h)
{
	return r.X == x && r.Y == y && r.Width == w && r.Height == h;
}

std::vector<CellClass *> cells(0x40000, nullptr);

// A plain shape of `count` frames in static storage: the 8-byte header
// and the 0x18-byte frame headers.
struct Shape
{
	Shape(short width, short height, short count)
	{
		std::memset(Bytes, 0, sizeof(Bytes));
		Get()->Type = 0;
		Get()->Width = width;
		Get()->Height = height;
		Get()->Frames = count;
	}
	SHPStruct * Get() { return reinterpret_cast<SHPStruct *>(Bytes); }
	void Frame(int index, short left, short top, short width, short height)
	{
		SHPFrame * const frame = reinterpret_cast<SHPFrame *>(Bytes + 8) + index;
		frame->Left = left;
		frame->Top = top;
		frame->Width = width;
		frame->Height = height;
	}
	alignas(8) unsigned char Bytes[8 + 40 * 0x18];
};

struct View
{
	View()
		: SavedInstance(TacticalClass::Instance), SavedBound(TacticalClass::view_bound), SavedSurface(DSurface::ViewBounds)
	{
		static TacticalClass tactical;
		TacticalClass::Instance = &tactical;
		TacticalClass::view_bound = RectangleStruct{0, 0, 800, 600};
		tactical.TacticalPos = Point2D{100, 50};
		DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
	}
	~View()
	{
		TacticalClass::Instance = SavedInstance;
		TacticalClass::view_bound = SavedBound;
		DSurface::ViewBounds = SavedSurface;
	}
	TacticalClass * SavedInstance;
	RectangleStruct SavedBound;
	RectangleStruct SavedSurface;
};

void TestDimensions()
{
	View view;
	static Shape shape(60, 48, 4);
	shape.Frame(0, 5, 6, 20, 30);
	shape.Frame(2, 0, 10, 40, 10);
	static AnimTypeClass type;
	type.Image = shape.Get();
	static FakeObject object(AbstractType::Overlay);
	object.TypePtr = &type;
	// (2560, 1024, 0) is at screen (180, 210): 80, 160 in the view.
	object.Location = CoordStruct{2560, 1024, 0};
	RectangleStruct r{9, 9, 9, 9};

	// Slot 74: frame 0's bounds, less half the image, at the position.
	Check("dimensions: answers the buffer", object.GetDimensions(&r) == &r);
	Check("dimensions: frame 0 at the position", Same(r, 55, 142, 20, 30));
	// The view test: strictly inside on each side.
	TacticalClass::Instance->TacticalPos.X = 175; // x = -20: the right edge is at 0
	object.GetDimensions(&r);
	Check("dimensions: ending at the left edge is outside", Same(r, 0, 0, 0, 0));
	TacticalClass::Instance->TacticalPos.X = 174;
	object.GetDimensions(&r);
	Check("dimensions: one pixel inside on the left", Same(r, -19, 142, 20, 30));
	TacticalClass::Instance->TacticalPos.X = 100;
	DSurface::ViewBounds = RectangleStruct{7, 3, 55, 400};
	object.GetDimensions(&r);
	Check("dimensions: starting at the view's width is outside", Same(r, 0, 0, 0, 0));
	DSurface::ViewBounds = RectangleStruct{7, 3, 56, 400};
	object.GetDimensions(&r);
	Check("dimensions: the corner does not move the answer", Same(r, 55, 142, 20, 30));
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 142};
	object.GetDimensions(&r);
	Check("dimensions: starting at the view's height is outside", Same(r, 0, 0, 0, 0));
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
	TacticalClass::Instance->TacticalPos.Y = 50 + 172; // y = -30: the bottom edge is at 0
	object.GetDimensions(&r);
	Check("dimensions: ending at the top edge is outside", Same(r, 0, 0, 0, 0));
	TacticalClass::Instance->TacticalPos.Y = 50;
	type.Image = nullptr;
	r = RectangleStruct{9, 9, 9, 9};
	object.GetDimensions(&r);
	Check("dimensions: no image, the empty rectangle", Same(r, 0, 0, 0, 0));
	type.Image = shape.Get();

	// Slot 75: the union of the first and the middle frame, with the
	// union's extra pixel on the right: (5,6,20,30) and (0,10,40,10) give
	// (0,6,41,30).
	r = RectangleStruct{9, 9, 9, 9};
	Check("render: answers the buffer", object.ObjectClass::GetRenderDimensions(&r) == &r);
	Check("render: both frames", Same(r, 50, 142, 41, 30));
	// Not tested against the view.
	DSurface::ViewBounds = RectangleStruct{0, 0, 10, 10};
	object.ObjectClass::GetRenderDimensions(&r);
	Check("render: no view test", Same(r, 50, 142, 41, 30));
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
	// An odd count halves toward zero: 3 frames use frame 1 (empty here),
	// so only frame 0 counts.
	shape.Get()->Frames = 3;
	object.ObjectClass::GetRenderDimensions(&r);
	Check("render: an empty middle frame", Same(r, 55, 142, 20, 30));
	shape.Get()->Frames = 4;
	// An empty first frame gives the middle one.
	shape.Frame(0, 5, 6, 0, 30);
	object.ObjectClass::GetRenderDimensions(&r);
	Check("render: an empty first frame", Same(r, 50, 146, 40, 10));
	shape.Frame(0, 5, 6, 20, 30);
	type.Image = nullptr;
	object.ObjectClass::GetRenderDimensions(&r);
	Check("render: no image, the empty rectangle", Same(r, 0, 0, 0, 0));

	// A building: a firestorm wall uses frames 15 and 15 + half the
	// count; the bib's frame 0 joins.
	static Shape wall(20, 10, 34);
	wall.Frame(0, 1, 1, 1, 1);
	wall.Frame(15, 2, 3, 4, 5);
	wall.Frame(32, 2, 3, 6, 5);
	static Shape bib(8, 8, 1);
	bib.Frame(0, -4, 3, 3, 9);
	static BuildingTypeClass wallType;
	wallType.Image = wall.Get();
	FakeBuilding building;
	building.Type = &wallType;
	// A building is drawn half a cell up and left of its position.
	building.Location = CoordStruct{2560 + 128, 1024 + 128, 0};
	building.ObjectClass::GetRenderDimensions(&r);
	// Not a firestorm wall: frames 0 and 17 (empty): (1,1,1,1).
	Check("render: a building's frame 0", Same(r, 1 - 10 + 80, 1 - 5 + 160, 1, 1));
	wallType.FirestormWall = true;
	building.ObjectClass::GetRenderDimensions(&r);
	// (2,3,4,5) and (2,3,6,5): the right side grows to 6 + 1.
	Check("render: a firestorm wall's frames 15 and 32", Same(r, 2 - 10 + 80, 3 - 5 + 160, 7, 5));
	wallType.BibShape = bib.Get();
	building.ObjectClass::GetRenderDimensions(&r);
	// With (-4,3,3,9): left to -4 (width 7 + 6 = 13), bottom 12 > 8 gives
	// height 12 - 3 + 1 = 10.
	Check("render: the bib joins", Same(r, -4 - 10 + 80, 3 - 5 + 160, 13, 10));
	wallType.BibShape = nullptr;
	wallType.FirestormWall = false;
	wallType.Image = nullptr;
}

void TestFog()
{
	View view;
	bool const savedActive = Game::IsActive;
	Game::IsActive = true;
	MapClass::Instance.Cells.Items = cells.data();
	MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
	static CellClass home, east, south;
	home.MapCoords = CellStruct{20, 22};
	east.MapCoords = CellStruct{21, 22};
	south.MapCoords = CellStruct{20, 23};
	home.Level = 3;
	cells[22 * 0x200 + 20] = &home;
	cells[22 * 0x200 + 21] = &east;
	cells[23 * 0x200 + 20] = &south;
	int const dirtyBefore = Drawing::DirtyAreas.Count;

	static HouseClass owner;
	static BuildingTypeClass type;
	static CellStruct foundation[] = {{0, 0}, {1, 0}, {0, 1}, {0x7FFF, 0x7FFF}};
	type.FoundationData = foundation;
	type.LaserFence = true;
	static Shape picture(10, 10, 8);
	picture.Frame(0, 0, 0, 10, 10);
	static AnimTypeClass animType;
	animType.Image = picture.Get();
	animType.Start = 5;
	static FakeAnim anim, hidden;
	anim.Type = &animType;
	anim.Animation.Value = 2;
	anim.ZAdjust = -7;
	// At screen (180, 210): its picture is (75, 155, 10, 10) in the view.
	anim.Location = CoordStruct{2560, 1024, 0};
	hidden.Type = &animType;
	hidden.Animation.Value = 0;
	hidden.Location = CoordStruct{2560, 1024, 0};

	int const listed = FoggedObjectClass::Array.Count;
	int const indexed = FoggedObjectClass::Index.IndexCount;
	{
		FakeBuilding building;
		building.Type = &type;
		building.Owner = &owner;
		building.InLimbo = false;
		building.Location = CoordStruct{20 * 256 + 128, 22 * 256 + 128, 0};
		building.LaserFenceFrame = 12;
		building.RenderDimensions = RectangleStruct{70, 150, 10, 10};
		building.Anims[2] = &anim;
		home.FirstObject = &building;

		FoggedObjectClass * const fogged = new FoggedObjectClass(&building, true);
		Check("fog: the building's facts", fogged->Owner == &owner && fogged->CoveredType == AbstractType::Building
			&& fogged->Location.X == 20 * 256 + 128 && fogged->Location.Y == 22 * 256 + 128 && fogged->Level == 3
			&& fogged->unknown_24 == -1 && fogged->unknown_2C == 0 && fogged->unknown_54 == -1 && fogged->unknown_58 == 0
			&& fogged->unknown_74);
		Check("fog: listed and indexed", FoggedObjectClass::Array.Count == listed + 1
			&& FoggedObjectClass::Array.Items[listed] == fogged && FoggedObjectClass::Index.IndexCount == indexed + 1
			&& FoggedObjectClass::Index[FoggedObjectClass::IndexKey(CellStruct{20, 22}, AbstractType::Building)] == fogged);
		Check("fog: the building and its animation are marked", building.IsFogged && anim.IsFogged && !hidden.IsFogged);
		// The building's picture first (a laser fence in frame 12 is
		// flagged), then the animation's: stage 2 plus Start 5.
		Check("fog: two pictures", fogged->DrawRecords.Count == 2);
		if (fogged->DrawRecords.Count == 2) {
			FoggedObjectClass::DrawRecord const & first = fogged->DrawRecords.Items[0];
			FoggedObjectClass::DrawRecord const & second = fogged->DrawRecords.Items[1];
			Check("fog: the building's picture", first.Type == &type && first.Frame == 12 && first.Flag08 && first.Unknown0C == 0);
			Check("fog: the animation's picture", second.Type == &animType && second.Frame == 7 && !second.Flag08
				&& second.Unknown0C == -7);
		}
		// (70,150,10,10) joined with (75,155,10,10): right and bottom grow
		// with the extra pixel: 16 x 16; then moved by the view's corner.
		Check("fog: the rectangle on the map", Same(fogged->Bounds, 170, 200, 16, 16));
		Check("fog: registered as dirty", Drawing::DirtyAreas.Count == dirtyBefore + 1
			&& Same(Drawing::DirtyAreas.Items[Drawing::DirtyAreas.Count - 1].Rect, 70, 150, 16, 16));
		delete fogged; // clears the marks of the building on its cell
		Check("fog: the destructor lifts the marks", !building.IsFogged && !anim.IsFogged);

		// The flag: fence frames 8 and 12 only; a firestorm wall always.
		building.Anims[2] = nullptr;
		building.LaserFenceFrame = 5;
		FoggedObjectClass * plain = new FoggedObjectClass(&building, false);
		Check("fog: another fence frame is not flagged", plain->DrawRecords.Count == 1 && plain->DrawRecords.Items[0].Frame == 5
			&& !plain->DrawRecords.Items[0].Flag08 && !plain->unknown_74 && Same(plain->Bounds, 170, 200, 10, 10));
		delete plain;
		building.LaserFenceFrame = 8;
		plain = new FoggedObjectClass(&building, false);
		Check("fog: fence frame 8 is flagged", plain->DrawRecords.Items[0].Frame == 8 && plain->DrawRecords.Items[0].Flag08);
		delete plain;
		type.LaserFence = false;
		type.FirestormWall = true;
		building.FirestormWallFrame = 3;
		plain = new FoggedObjectClass(&building, false);
		Check("fog: a firestorm wall is flagged", plain->DrawRecords.Items[0].Frame == 3 && plain->DrawRecords.Items[0].Flag08);
		delete plain;
		// Without a view nothing is registered and the rectangle stays.
		TacticalClass * const tactical = TacticalClass::Instance;
		TacticalClass::Instance = nullptr;
		int const dirty = Drawing::DirtyAreas.Count;
		plain = new FoggedObjectClass(&building, false);
		Check("fog: without a view", Drawing::DirtyAreas.Count == dirty && Same(plain->Bounds, 70, 150, 10, 10));
		delete plain;
		TacticalClass::Instance = tactical;
		type.FirestormWall = false;
		type.LaserFence = true;

		// FreezeInFog: deselected; one fogged object, entered on every
		// foundation cell: in the caller's list for `cell`, else in the
		// cell's own (made with room for one, growing by one).
		building.Anims[2] = &anim;
		building.IsSelected = true;
		ObjectClass::CurrentObjects.AddItem(&building);
		DynamicVectorClass<FoggedObjectClass *> list;
		int const before = FoggedObjectClass::Array.Count;
		building.FreezeInFog(&list, &east, true);
		Check("freeze: deselected", !building.IsSelected);
		Check("freeze: one fogged object", FoggedObjectClass::Array.Count == before + 1 && building.IsFogged);
		FoggedObjectClass * const made = FoggedObjectClass::Array.Count == before + 1 ? FoggedObjectClass::Array.Items[before] : nullptr;
		Check("freeze: the flag is handed on", made != nullptr && made->unknown_74);
		Check("freeze: the named cell goes to the caller's list", list.Count == 1 && list.Items[0] == made
			&& east.FoggedObjects == nullptr);
		Check("freeze: the other cells get their own list", home.FoggedObjects != nullptr && home.FoggedObjects->Count == 1
			&& home.FoggedObjects->Items[0] == made && home.FoggedObjects->Capacity == 1
			&& home.FoggedObjects->CapacityIncrement == 1 && south.FoggedObjects != nullptr
			&& south.FoggedObjects->Count == 1 && south.FoggedObjects->Items[0] == made);
		// Again without a cell: every cell's own list, the existing ones
		// grow by one.
		building.FreezeInFog(&list, nullptr, false);
		FoggedObjectClass * const second = FoggedObjectClass::Array.Count == before + 2 ? FoggedObjectClass::Array.Items[before + 1] : nullptr;
		Check("freeze: no cell named", list.Count == 1 && second != nullptr && !second->unknown_74
			&& east.FoggedObjects != nullptr && east.FoggedObjects->Count == 1 && east.FoggedObjects->Items[0] == second
			&& home.FoggedObjects->Count == 2 && home.FoggedObjects->Items[1] == second && home.FoggedObjects->Capacity == 2);
		for (CellClass * cell : {&home, &east, &south}) {
			delete cell->FoggedObjects;
			cell->FoggedObjects = nullptr;
		}
		delete made;
		delete second;
		building.Anims[2] = nullptr;
		home.FirstObject = nullptr;
		Retire(building); // the destructor is real (tests/fakes.h)
	}
	while (Drawing::DirtyAreas.Count > dirtyBefore) {
		Drawing::DirtyAreas.RemoveItem(Drawing::DirtyAreas.Count - 1);
	}
	cells[22 * 0x200 + 20] = nullptr;
	cells[22 * 0x200 + 21] = nullptr;
	cells[23 * 0x200 + 20] = nullptr;
	MapClass::Instance.Cells.Items = nullptr;
	MapClass::Instance.Cells.Capacity = 0;
	Game::IsActive = savedActive;
}

void TestCloak()
{
	MapClass::Instance.Cells.Items = cells.data();
	MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
	RulesClass * const savedRules = RulesClass::Instance;
	static RulesClass rules;
	RulesClass::Instance = &rules;
	rules.CloakingStages = 9;
	rules.CloakSound = -1;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 1000;

	static CellClass under;
	under.MapCoords = CellStruct{30, 31};
	cells[31 * 0x200 + 30] = &under;

	// The cell's cloak bits: five bits of the index.
	Check("cloak bit: none", !under.CloakGen_InclHouse(0) && !under.CloakGen_InclHouse(31));
	under.CloakedByHouses = 0x80000004u;
	Check("cloak bit: by index", under.CloakGen_InclHouse(2) && under.CloakGen_InclHouse(31) && !under.CloakGen_InclHouse(3));
	Check("cloak bit: the index wraps at 32", under.CloakGen_InclHouse(34) && !under.CloakGen_InclHouse(32));
	under.CloakedByHouses = 0;

	static HouseClass house, other;
	house.ArrayIndex = 2;
	other.ArrayIndex = 5;
	static UnitTypeClass type;
	type.CloakingSpeed = 4;
	{
		FakeUnit unit;
		unit.Type = &type;
		unit.Owner = &house;
		unit.InLimbo = false;
		unit.Location = CoordStruct{30 * 256 + 10, 31 * 256 + 200, 0};

		// Able to cloak at all?
		Check("ready: nothing makes it cloak", !unit.TechnoClass::IsReadyToCloak());
		unit.Cloakable = true;
		Check("ready: Cloakable", unit.TechnoClass::IsReadyToCloak());
		unit.Cloakable = false;
		under.CloakedByHouses = 1u << 2;
		Check("ready: under its house's cloak generator", unit.TechnoClass::IsReadyToCloak());
		under.CloakedByHouses = 1u << 5;
		Check("ready: another house's generator does not count", !unit.TechnoClass::IsReadyToCloak());
		unit.Veterancy = VeterancyStruct(1.0f);
		type.EliteAbilities.Flags[6] = true;
		Check("ready: a veteran does not have the elite ability", !unit.TechnoClass::IsReadyToCloak());
		type.VeteranAbilities.Flags[6] = true;
		Check("ready: a veteran with the veteran ability", unit.TechnoClass::IsReadyToCloak());
		unit.Veterancy = VeterancyStruct(2.0f);
		Check("ready: an elite has the veteran ability", unit.TechnoClass::IsReadyToCloak());
		type.VeteranAbilities.Flags[6] = false;
		Check("ready: an elite with the elite ability", unit.TechnoClass::IsReadyToCloak());
		type.EliteAbilities.Flags[6] = false;
		Check("ready: an elite without either", !unit.TechnoClass::IsReadyToCloak());
		unit.Veterancy = VeterancyStruct(0.0f);
		under.CloakedByHouses = 1u << 2;

		// Then every reason not to.
		unit.CloakState = 2;
		Check("ready: cloaked already", !unit.TechnoClass::IsReadyToCloak());
		unit.CloakState = 1;
		Check("ready: other states pass", unit.TechnoClass::IsReadyToCloak());
		unit.CloakState = 0;
		unit.RearmTimer.StartTime = -1;
		unit.RearmTimer.TimeLeft = 5;
		Check("ready: a stopped rearm timer with time left", !unit.TechnoClass::IsReadyToCloak());
		unit.RearmTimer.StartTime = 997;
		Check("ready: rearming, 2 frames left", !unit.TechnoClass::IsReadyToCloak());
		unit.RearmTimer.StartTime = 995;
		Check("ready: the rearm timer just ran out", unit.TechnoClass::IsReadyToCloak());
		unit.RearmTimer.StartTime = -1;
		unit.RearmTimer.TimeLeft = 0;
		static FakeObject prey;
		unit.Target = &prey;
		unit.CloseEnough = true;
		Check("ready: a target in reach", !unit.TechnoClass::IsReadyToCloak() && unit.LastCloseEnoughTarget == &prey);
		unit.CloseEnough = false;
		Check("ready: a target out of reach", unit.TechnoClass::IsReadyToCloak());
		unit.Target = nullptr;
		unit.CloakProgress.Value = 1;
		Check("ready: in a cloak stage", !unit.TechnoClass::IsReadyToCloak());
		unit.CloakProgress.Value = 0;
		unit.CloakDelayTimer.StartTime = -1;
		unit.CloakDelayTimer.TimeLeft = 1;
		Check("ready: the cloak delay runs", !unit.TechnoClass::IsReadyToCloak());
		unit.CloakDelayTimer.StartTime = 999;
		Check("ready: the cloak delay ran out", unit.TechnoClass::IsReadyToCloak());
		unit.CloakDelayTimer.TimeLeft = 0;
		static FakeFoot magnetron;
		unit.LocomotorSource = &magnetron;
		Check("ready: a locomotor source alone", unit.TechnoClass::IsReadyToCloak());
		unit.IsAttackedByLocomotor = true;
		Check("ready: held by a locomotor warhead", !unit.TechnoClass::IsReadyToCloak());
		unit.LocomotorSource = nullptr;
		Check("ready: the flag alone", unit.TechnoClass::IsReadyToCloak());
		unit.IsAttackedByLocomotor = false;
		unit.Height = 1;
		Check("ready: above the ground", !unit.TechnoClass::IsReadyToCloak());
		unit.Height = -5;
		Check("ready: below the ground", unit.TechnoClass::IsReadyToCloak());
		unit.Height = 0;

		// A building may be in a cloak stage.
		static BuildingTypeClass buildingType;
		{
			FakeBuilding building;
			building.Type = &buildingType;
			building.Owner = &house;
			building.Location = CoordStruct{30 * 256, 31 * 256, 0};
			building.CloakProgress.Value = 1;
			Check("ready: a building in a cloak stage", building.TechnoClass::IsReadyToCloak());
		}

		// Cloak: only from uncloaked or uncloaking.
		unit.CloakState = 2;
		unit.TechnoClass::Cloak(true);
		Check("cloak: not from cloaked", unit.CloakState == 2 && unit.Disappears == 0);
		unit.CloakState = 1;
		unit.TechnoClass::Cloak(true);
		Check("cloak: not from cloaking", unit.CloakState == 1 && unit.Disappears == 0);
		unit.CloakState = 3;
		unit.CloakProgress.Value = 6;
		unit.CloakProgress.Timer.Clock = 77;
		HouseClass::CurrentPlayer = &other;
		unit.IsSelected = true;
		ObjectClass::CurrentObjects.AddItem(&unit);
		unit.TechnoClass::Cloak(true);
		Check("cloak: from uncloaking", unit.CloakState == 1 && unit.Disappears == 1 && !unit.LastDisappearPermanent);
		Check("cloak: the stage counter", unit.CloakProgress.Value == 0 && unit.CloakProgress.Rate == 4
			&& unit.CloakProgress.Timer.StartTime == 1000 && unit.CloakProgress.Timer.TimeLeft == 4
			&& unit.CloakProgress.Step == 1 && unit.CloakProgress.Timer.Clock == 77);
		Check("cloak: another house's selected object is deselected", !unit.IsSelected);
		unit.CloakState = 0;
		HouseClass::CurrentPlayer = &house;
		unit.IsSelected = true;
		ObjectClass::CurrentObjects.AddItem(&unit);
		unit.TechnoClass::Cloak(false); // the sound index is -1: nothing plays
		Check("cloak: the player's own stays selected", unit.CloakState == 1 && unit.IsSelected);
		unit.Deselect();

		// Uncloak: only from cloaked or cloaking.
		unit.CloakState = 0;
		unit.TechnoClass::Uncloak(true);
		Check("uncloak: not from uncloaked", unit.CloakState == 0);
		unit.CloakState = 3;
		unit.TechnoClass::Uncloak(true);
		Check("uncloak: not from uncloaking", unit.CloakState == 3);
		unit.CloakState = 2;
		Unsorted::CurrentFrame = 1010;
		unit.TechnoClass::Uncloak(false);
		Check("uncloak: from cloaked", unit.CloakState == 3 && unit.CloakProgress.Value == 8 && unit.CloakProgress.Rate == 4
			&& unit.CloakProgress.Timer.StartTime == 1010 && unit.CloakProgress.Timer.TimeLeft == 4
			&& unit.CloakProgress.Step == -1 && unit.CloakProgress.Timer.Clock == 77);
		unit.CloakState = 1;
		unit.CloakProgress.Value = 0;
		unit.TechnoClass::Uncloak(true);
		Check("uncloak: from cloaking", unit.CloakState == 3 && unit.CloakProgress.Value == 8);
		Unsorted::CurrentFrame = 1000;

		// Sensed. A cloaked object of another house on a cell the player
		// does not sense is deselected.
		unit.CloakProgress.Value = 0;
		unit.CloakState = 2;
		HouseClass::CurrentPlayer = &other;
		under.CloakedByHouses = 0;
		unit.IsSelected = true;
		ObjectClass::CurrentObjects.AddItem(&unit);
		under.SensorsOfHouses[5] = 1;
		unit.Sensed();
		Check("sensed: a cell the player senses", unit.IsSelected);
		under.SensorsOfHouses[5] = 0;
		unit.Sensed();
		Check("sensed: an unsensed cloaked stranger is deselected", !unit.IsSelected);
		unit.IsSelected = true;
		ObjectClass::CurrentObjects.AddItem(&unit);
		unit.CloakState = 1;
		unit.Sensed();
		Check("sensed: only when cloaked", unit.IsSelected);
		unit.CloakState = 2;
		HouseClass::CurrentPlayer = &house;
		unit.Sensed();
		Check("sensed: not the player's own", unit.IsSelected);
		HouseClass::CurrentPlayer = nullptr;
		unit.Sensed();
		Check("sensed: no player", unit.IsSelected);
		unit.Deselect();

		// Under the generator and ready: it cloaks at once, and those
		// aiming at it that still see it (their house senses the cell, or
		// they are its own) aim again.
		unit.CloakState = 0;
		FakeUnit friendAimer, sensingAimer, blindAimer, bystander;
		friendAimer.Owner = &house;
		sensingAimer.Owner = &other;
		static HouseClass third;
		third.ArrayIndex = 7;
		blindAimer.Owner = &third;
		bystander.Owner = &other;
		friendAimer.Target = &unit;
		sensingAimer.Target = &unit;
		blindAimer.Target = &unit;
		under.SensorsOfHouses[5] = 1;
		unit.Cloaks = 0;
		unit.Sensed();
		Check("sensed: no generator, nothing", unit.Cloaks == 0 && friendAimer.TargetsSet == 0);
		under.CloakedByHouses = 1u << 2;
		unit.Height = 3;
		unit.Sensed();
		Check("sensed: not ready, nothing", unit.Cloaks == 0 && friendAimer.TargetsSet == 0);
		unit.Height = 0;
		unit.Sensed();
		Check("sensed: cloaks with the sound", unit.Cloaks == 1 && !unit.LastCloakSilent);
		Check("sensed: its own house's aimer aims again", friendAimer.TargetsSet == 1 && friendAimer.LastTargetSet == &unit);
		Check("sensed: a sensing house's aimer aims again", sensingAimer.TargetsSet == 1 && sensingAimer.LastTargetSet == &unit);
		Check("sensed: a house that does not sense the cell is left alone", blindAimer.TargetsSet == 0 && bystander.TargetsSet == 0);
		friendAimer.Target = nullptr;
		sensingAimer.Target = nullptr;
		blindAimer.Target = nullptr;
		under.SensorsOfHouses[5] = 0;
		under.CloakedByHouses = 0;
	}

	HouseClass::CurrentPlayer = savedPlayer;
	Unsorted::CurrentFrame = savedFrame;
	RulesClass::Instance = savedRules;
	cells[31 * 0x200 + 30] = nullptr;
	MapClass::Instance.Cells.Items = nullptr;
	MapClass::Instance.Cells.Capacity = 0;
}

// A unit that counts being told.
struct Listener : FakeUnit
{
	void Sensed() override { ++Told; }
	int Told = 0;
};

void TestSensors()
{
	bool const savedActive = Game::IsActive;
	Game::IsActive = true;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	MapClass::Instance.Cells.Items = cells.data();
	MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
	// A 7 x 7 block of cells around (50, 60).
	static CellClass block[7][7];
	for (int y = 0; y < 7; ++y) {
		for (int x = 0; x < 7; ++x) {
			block[y][x].MapCoords = CellStruct{static_cast<short>(47 + x), static_cast<short>(57 + y)};
			cells[(57 + y) * 0x200 + 47 + x] = &block[y][x];
		}
	}
	auto const at = [](int dx, int dy) -> CellClass & { return block[3 + dy][3 + dx]; };
	// Range 2: offsets -2 .. 1 with dx*dx + dy*dy < 4: (-1..1, -1..1).
	auto const counts = [&](int house, int inside, int outside) {
		for (int dy = -3; dy <= 3; ++dy) {
			for (int dx = -3; dx <= 3; ++dx) {
				bool const in = dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1;
				if (at(dx, dy).SensorsOfHouses[house] != (in ? inside : outside)) {
					return false;
				}
			}
		}
		return true;
	};

	static HouseClass house, player;
	house.ArrayIndex = 4;
	player.ArrayIndex = 1;
	HouseClass::CurrentPlayer = &player;
	static UnitTypeClass type;
	type.SensorsSight = 2;
	static BuildingTypeClass buildingType;
	{
		FakeUnit scout;
		scout.Type = &type;
		scout.Owner = &house;
		scout.Location = CoordStruct{50 * 256 + 100, 60 * 256 + 100, 0};
		Listener onEdge, outside;
		FakeInfantry soldier;
		FakeObject crate(AbstractType::Overlay);
		at(1, -1).FirstObject = &onEdge;
		onEdge.NextObject = &crate;
		at(2, 0).FirstObject = &outside;
		// A building of another house than the player's that is not drawn
		// the normal way is redrawn; ObjectClass's VisualCharacter answers
		// 0 (normal), so this one is left alone.
		FakeBuilding plain;
		plain.Type = &buildingType;
		plain.Owner = &house;
		at(0, 1).FirstObject = &plain;
		plain.NeedsRedraw = false;

		scout.FootClass::AddSensorsAt(CellStruct{50, 60});
		Check("foot sensors: the circle is counted", counts(4, 1, 0));
		Check("foot sensors: a unit inside is told, one outside is not", onEdge.Told == 1 && outside.Told == 0);
		Check("foot sensors: a normally drawn building is not redrawn", !plain.NeedsRedraw);
		// The zero cell means the foot's own cell.
		scout.FootClass::AddSensorsAt(CellStruct{0, 0});
		Check("foot sensors: the zero cell is its own", counts(4, 2, 0) && onEdge.Told == 2);
		scout.FootClass::RemoveSensorsAt(CellStruct{0, 0});
		Check("foot sensors: removed once", counts(4, 1, 0) && onEdge.Told == 3);
		// A cell the owner does not sense is skipped, and nobody on it is
		// told.
		at(1, -1).SensorsOfHouses[4] = 0;
		scout.FootClass::RemoveSensorsAt(CellStruct{50, 60});
		at(1, -1).SensorsOfHouses[4] = 0;
		Check("foot sensors: removed again, an unsensed cell skipped", counts(4, 0, 0) && onEdge.Told == 3);
		// Range 0 walks nothing; a negative range neither.
		type.SensorsSight = 0;
		scout.FootClass::AddSensorsAt(CellStruct{50, 60});
		type.SensorsSight = -2;
		scout.FootClass::AddSensorsAt(CellStruct{50, 60});
		Check("foot sensors: no range, nothing", counts(4, 0, 0) && onEdge.Told == 3);
		type.SensorsSight = 2;

		// The building's pair.
		FakeBuilding array;
		array.Type = &buildingType;
		array.Owner = &house;
		array.Location = CoordStruct{50 * 256, 60 * 256, 0};
		buildingType.SensorsSight = 2;
		buildingType.CloakRadiusInCells = 2;
		array.HasPower = false;
		bool const online = array.IsPowerOnline();
		array.SensorArrayActivate(CellStruct{50, 60});
		if (!online) {
			Check("building sensors: not while offline", counts(4, 0, 0) && onEdge.Told == 3);
		}
		// Make it work: whatever IsPowerOnline asks, a powered building of
		// a type that needs no power answers yes.
		array.HasPower = true;
		if (array.IsPowerOnline()) {
			array.SensorArrayActivate(CellStruct{50, 60});
			Check("building sensors: the circle is counted", counts(4, 1, 0) && onEdge.Told == 4 && outside.Told == 0);
			array.SensorArrayActivate(CellStruct{0, 0});
			Check("building sensors: the zero cell is its own", counts(4, 2, 0) && onEdge.Told == 5);
		} else {
			std::printf("FAIL building sensors: the test building is not online\n");
			++failures;
		}
		// Deactivate walks CloakRadiusInCells, not SensorsSight, and does
		// not ask whether the cell is sensed.
		buildingType.SensorsSight = 3;
		array.SensorArrayDeactivate(CellStruct{50, 60});
		Check("building sensors: off over the cloak radius", counts(4, 1, 0) && onEdge.Told == 6);
		buildingType.CloakRadiusInCells = 0xFE; // -2 as a signed byte: nothing
		array.SensorArrayDeactivate(CellStruct{50, 60});
		Check("building sensors: a negative radius walks nothing", counts(4, 1, 0) && onEdge.Told == 6);
		buildingType.CloakRadiusInCells = 2;
		array.SensorArrayDeactivate(CellStruct{0, 0});
		Check("building sensors: off again from its own cell", counts(4, 0, 0) && onEdge.Told == 7);
		at(1, -1).FirstObject = nullptr;
		at(2, 0).FirstObject = nullptr;
		at(0, 1).FirstObject = nullptr;
		onEdge.NextObject = nullptr;
		(void)soldier;
		Retire(plain); // the destructor is real (tests/fakes.h)
		Retire(array);
		RetireVehicle(scout);
	}
	for (int y = 0; y < 7; ++y) {
		for (int x = 0; x < 7; ++x) {
			cells[(57 + y) * 0x200 + 47 + x] = nullptr;
		}
	}
	MapClass::Instance.Cells.Items = nullptr;
	MapClass::Instance.Cells.Capacity = 0;
	HouseClass::CurrentPlayer = savedPlayer;
	Game::IsActive = savedActive;
}

void TestAsTechno()
{
	// Kinds 1 to 15 through the table: Unit (1), Aircraft (2), Building
	// (6) and Infantry (15) are technos.
	for (int kind = 0; kind <= 20; ++kind) {
		static FakeObject object;
		object.Kind = static_cast<AbstractType>(kind);
		bool const techno = kind == 1 || kind == 2 || kind == 6 || kind == 15;
		if ((AbstractClass::AsTechno(&object) == reinterpret_cast<TechnoClass *>(&object)) != techno
			|| (!techno && AbstractClass::AsTechno(&object) != nullptr)) {
			std::printf("FAIL as techno: kind %d\n", kind);
			++failures;
		}
	}
	Check("as techno: null", AbstractClass::AsTechno(nullptr) == nullptr);
}

void TestFields()
{
	// The fields the guarded reads waited for.
	RulesClass * const savedRules = RulesClass::Instance;
	static RulesClass rules;
	rules.TurnRate = 4;
	RulesClass::Instance = &rules;
	{
		FakeJumpjet jumpjet;
		// FacingClass(4): the turn rate as a rotation step of 4 * 256.
		Check("jumpjet: the rules' turn rate", jumpjet.LocomotionFacing.ROT.Raw == 0x0400);
	}
	RulesClass::Instance = savedRules;
}

} // namespace

int main()
{
	RulesToTheEnd(); // unit types die announcing themselves to the rules (0x748190)
	TestDimensions();
	TestFog();
	TestCloak();
	TestSensors();
	TestAsTechno();
	TestFields();
	if (failures == 0) {
		std::printf("w9a_slots_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
