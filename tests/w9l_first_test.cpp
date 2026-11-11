// The small callees the other ranges wait on (wave 9b, lower range).
// VERIFIES 0x429780 (AStarClass::FollowFaces)
// VERIFIES 0x42C1C0 (AStarClass::AllocateLevelTables)
// VERIFIES 0x40B270 (VectorClass<SubzoneConnectionStruct>::Clear)
// VERIFIES 0x483690 (CellClass::CanTiberiumSpread)
// VERIFIES 0x487720 (CellClass::KillFeetMovingHere)
// VERIFIES 0x4A1AA0 (Crate::RemoveOverlay)
// VERIFIES 0x4A18F0 (Crate::PutOverlay)
// VERIFIES 0x4A1750 (Crate::Take)
// VERIFIES 0x4A17C0 (Crate::Place)
// VERIFIES 0x4ADCD0 (DisplayClass::UpdateAllSight)
// VERIFIES 0x4ADEE0 (DisplayClass::RemoveAllSight)
// VERIFIES 0x433ED0 (BitFont::GetTextWidth)
// VERIFIES 0x433F50 (BitFont::FitTextLength)
// VERIFIES 0x4A60D0 (Drawing::GetFont)
// VERIFIES 0x407000 (Audio::HasDevice)
// VERIFIES 0x407010 (Audio::GetDevice)
// VERIFIES 0x407F40 (AudioStream::Halt)
// VERIFIES 0x408070 (AudioStream::IsPlaying)
// VERIFIES 0x4080C0 (AudioStream::FadeOut)
// VERIFIES 0x4080D0 (AudioStream::IsFading)
// VERIFIES 0x407B40 (AudioStream::SetChannel94)
// VERIFIES 0x407B50 (AudioStream::SetChannel9C)
// VERIFIES 0x408080 (AudioStream::SetName)
// VERIFIES 0x408140 (AudioStream::GetValue20)
//
// Expected values by hand from the pseudocode. The font is the made-up one
// of bitfont_test (a=5, b=6, c=7, space=3, W=12 pixels wide, one pixel
// between glyphs, tab stops every 8). The crate's time is checked against
// a second generator with the same seed. The redraw rectangles are worked
// out with the cell's own (separately verified) rectangle functions.
//
// Members of the upper range's headers that the converted code reaches
// through `requires` (RulesClass::WoodCrateImg / CrateImg / WaterCrateImg /
// CrateRegen, TiberiumClass::SpreadPercentage, TechnoClass::CreateGap /
// DestroyGap) are checked only when they are declared; a note is printed
// otherwise.
#include "fakes.h"

#include "astar/astarclass.h"
#include "audio/audiocontroller.h"
#include "audio/audiostream.h"
#include "bitfont/bitfont.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "crate/crate.h"
#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "overlay/overlayclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"
#include "tube/tubeclass.h"
#include "types/tiberiumclass.h"

#include <cstdio>
#include <cstring>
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

// A 0x40000-entry map with cells only where the test puts them.
std::vector<CellClass *> & Cells()
{
	static std::vector<CellClass *> cells(0x40000, nullptr);
	return cells;
}

void Put(CellClass & cell, int x, int y)
{
	cell.MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
	Cells()[y * 0x200 + x] = &cell;
}

// The rules and the scenario stay installed for the whole program: the
// static type objects ask for the rules when they are destroyed.
RulesClass & TheRules()
{
	static RulesClass rules;
	return rules;
}

ScenarioClass & TheScenario()
{
	static ScenarioClass scenario;
	return scenario;
}

// ---- AStarClass ----------------------------------------------------

void TestAStar()
{
	// FollowFaces: no steps answer the start.
	CellStruct result{-1, -1};
	CellStruct const start{10, 20};
	int const none[1] = {0};
	Check("FollowFaces: the result pointer", AStarClass::FollowFaces(&result, start, 0, none) == &result);
	Check("FollowFaces: no steps", result.X == 10 && result.Y == 20);
	AStarClass::FollowFaces(&result, start, -3, none);
	Check("FollowFaces: a negative count is no steps", result.X == 10 && result.Y == 20);

	// One step per face: the table's offsets.
	int const round[8] = {0, 1, 2, 3, 4, 5, 6, 7};
	AStarClass::FollowFaces(&result, start, 8, round);
	Check("FollowFaces: all eight faces cancel out", result.X == 10 && result.Y == 20);
	int const north[3] = {0, 0, 2};
	AStarClass::FollowFaces(&result, start, 3, north);
	Check("FollowFaces: two north, one east", result.X == 10 + 2 * Unsorted::AdjacentCell[0].X + Unsorted::AdjacentCell[2].X
		&& result.Y == 20 + 2 * Unsorted::AdjacentCell[0].Y + Unsorted::AdjacentCell[2].Y);
	Check("FollowFaces: north is y - 1, east x + 1", result.X == 11 && result.Y == 18);

	// Face 8: through the tube of the cell stood on.
	static CellClass entrance;
	static CellClass plain;
	Put(entrance, 11, 18);
	Put(plain, 30, 31);
	CellStruct const nowhere{0, 0}; // the zero cell: no map cell takes the tube's index
	TubeClass * const tube = new TubeClass(&nowhere, 0);
	tube->ExitCell = CellStruct{30, 30};
	int const tubeIndex = TubeClass::Array.Count - 1; // the constructor listed it
	Check("FollowFaces: the tube is listed", tubeIndex >= 0 && TubeClass::Array.Items[tubeIndex] == tube);
	entrance.TubeIndex = static_cast<short>(tubeIndex);
	int const through[5] = {0, 0, 2, 8, 4};
	AStarClass::FollowFaces(&result, start, 5, through);
	Check("FollowFaces: the tube's exit, then one south", result.X == 30 && result.Y == 31);
	// A cell without a tube: the cell 0,0.
	int const lost[2] = {8, 2};
	CellStruct const onPlain{30, 31};
	AStarClass::FollowFaces(&result, onPlain, 2, lost);
	Check("FollowFaces: no tube goes to 0,0 (then east)", result.X == 1 && result.Y == 0);
	// A tube index the array does not have is no tube either.
	entrance.TubeIndex = static_cast<short>(TubeClass::Array.Count + 5);
	AStarClass::FollowFaces(&result, start, 5, through);
	Check("FollowFaces: an index past the array is no tube", result.X == 0 && result.Y == 1);
	entrance.TubeIndex = -1;
	delete tube;

	// AllocateLevelTables: three tables per level, sized by the map.
	MapClass & map = MapClass::Instance;
	int const saved[3] = {map.unknown_74, map.unknown_78, map.unknown_7C};
	static AStarClass finder;
	map.unknown_74 = 3;
	map.unknown_78 = 0;
	map.unknown_7C = 5;
	finder.AllocateLevelTables();
	bool zeroed = true;
	for (int i = 0; i < 3; ++i) {
		zeroed = zeroed && finder.LevelVisitedMarkers[0][i] == 0 && finder.OpenSetMarkers[0][i] == 0
			&& finder.GCostArray[0][i] == 0.0f;
	}
	for (int i = 0; i < 5; ++i) {
		zeroed = zeroed && finder.LevelVisitedMarkers[2][i] == 0 && finder.OpenSetMarkers[2][i] == 0
			&& finder.GCostArray[2][i] == 0.0f;
	}
	Check("AllocateLevelTables: zeroed tables of the map's counts", zeroed);
	Check("AllocateLevelTables: a count of 0 still gives a table", finder.LevelVisitedMarkers[1] != nullptr
		&& finder.OpenSetMarkers[1] != nullptr && finder.GCostArray[1] != nullptr);
	// Again: the old tables go, new zeroed ones come.
	finder.LevelVisitedMarkers[0][1] = 7;
	finder.GCostArray[2][4] = 2.5f;
	map.unknown_74 = 4;
	map.unknown_78 = -1;
	finder.AllocateLevelTables();
	Check("AllocateLevelTables: fresh tables", finder.LevelVisitedMarkers[0][1] == 0 && finder.LevelVisitedMarkers[0][3] == 0
		&& finder.GCostArray[2][4] == 0.0f);
	Check("AllocateLevelTables: a negative count leaves no table", finder.LevelVisitedMarkers[1] == nullptr
		&& finder.OpenSetMarkers[1] == nullptr && finder.GCostArray[1] == nullptr);
	for (int level = 0; level < 3; ++level) {
		delete[] finder.LevelVisitedMarkers[level];
		delete[] finder.OpenSetMarkers[level];
		delete[] finder.GCostArray[level];
		finder.LevelVisitedMarkers[level] = nullptr;
		finder.OpenSetMarkers[level] = nullptr;
		finder.GCostArray[level] = nullptr;
	}
	map.unknown_74 = saved[0];
	map.unknown_78 = saved[1];
	map.unknown_7C = saved[2];
	Check("AStarClass::Instance has no tables at the start", AStarClass::Instance.LevelVisitedMarkers[0] == nullptr);
}

// ---- VectorClass<SubzoneConnectionStruct>::Clear --------------------

void TestVectorClear()
{
	static SubzoneConnectionStruct borrowed[2];
	VectorClass<SubzoneConnectionStruct> vector(2, borrowed);
	Check("Clear: a borrowed block starts unowned", vector.Items == borrowed && !vector.IsAllocated && vector.Capacity == 2);
	vector.VectorClass<SubzoneConnectionStruct>::Clear();
	Check("Clear: a borrowed block is kept as the pointer, the capacity goes", vector.Items == borrowed
		&& vector.Capacity == 0 && !vector.IsAllocated);
	// An owned block is freed and forgotten.
	vector.Items = static_cast<SubzoneConnectionStruct *>(::operator new(sizeof(SubzoneConnectionStruct) * 3));
	vector.Capacity = 3;
	vector.IsAllocated = true;
	vector.VectorClass<SubzoneConnectionStruct>::Clear();
	Check("Clear: an owned block is freed", vector.Items == nullptr && vector.Capacity == 0 && !vector.IsAllocated);
	vector.Items = nullptr;
}

// ---- CellClass ------------------------------------------------------

template <typename Tiberium>
bool SetSpread(Tiberium & tiberium, double value)
{
	if constexpr (requires { tiberium.SpreadPercentage; }) {
		tiberium.SpreadPercentage = value;
		return true;
	} else {
		(void)tiberium;
		(void)value;
		return false;
	}
}

class Mover : public FakeLocomotion
{
public:
	bool Is_Moving_Here(CoordStruct to) override
	{
		++Asked;
		LastAsked = to;
		return Answer;
	}
	bool Answer = false;
	int Asked = 0;
	CoordStruct LastAsked{0, 0, 0};
};

void TestCell()
{
	ScenarioClass & scenario = TheScenario();

	// CanTiberiumSpread.
	int const savedOverlays = OverlayTypeClass::Array.Count;
	int const base = savedOverlays;
	static OverlayTypeClass rock;
	static OverlayTypeClass ore1;
	static OverlayTypeClass gem1;
	rock.ArrayIndex = base;
	ore1.ArrayIndex = base + 1;
	gem1.ArrayIndex = base + 2;
	ore1.Tiberium = gem1.Tiberium = true;
	for (OverlayTypeClass * type : {&rock, &ore1, &gem1}) {
		OverlayTypeClass::Array.AddItem(type);
	}
	static TiberiumClass ore;
	static TiberiumClass filler1;
	static TiberiumClass filler2;
	static TiberiumClass gems;
	ore.ArrayIndex = 0;
	ore.Image = &ore1;
	ore.NumImages = 1;
	filler1.ArrayIndex = 1;
	filler1.Image = &rock; // never matched: NumImages 0
	filler2.ArrayIndex = 2;
	filler2.Image = &rock;
	gems.ArrayIndex = 3;
	gems.Image = &gem1;
	gems.NumImages = 1;
	static TiberiumClass * list[4] = {&ore, &filler1, &filler2, &gems};
	TiberiumClass ** const savedItems = TiberiumClass::ArrayItems;
	int const savedCount = TiberiumClass::ArrayCount;
	TiberiumClass::ArrayItems = list;
	TiberiumClass::ArrayCount = 4;
	bool const hasSpread = SetSpread(ore, 0.5);
	SetSpread(gems, 0.5);

	static CellClass field;
	field.OverlayTypeIndex = base + 1;
	field.OverlayData = 1;
	field.SlopeIndex = 0;
	field.FirstObject = nullptr;
	scenario.SpecialFlags = 0;
	Check("CanTiberiumSpread: not without the scenario's flag", !field.CanTiberiumSpread());
	scenario.SpecialFlags = static_cast<unsigned>(ScenarioFlag::TiberiumSpreads);
	if (hasSpread) {
		Check("CanTiberiumSpread: ore on flat empty ground spreads", field.CanTiberiumSpread());
		SetSpread(ore, 0.000001);
		Check("CanTiberiumSpread: a percentage below 0.00001 does not", !field.CanTiberiumSpread());
		SetSpread(ore, 0.00001);
		Check("CanTiberiumSpread: 0.00001 itself does", field.CanTiberiumSpread());
		SetSpread(ore, 0.5);
		// The amount against half the ore's index: gems are index 3, so
		// an OverlayData of 1 is not above 3 / 2 = 1, and 2 is.
		field.OverlayTypeIndex = base + 2;
		Check("CanTiberiumSpread: index 3 needs more than 1", !field.CanTiberiumSpread());
		field.OverlayData = 2;
		Check("CanTiberiumSpread: 2 is enough for index 3", field.CanTiberiumSpread());
		field.OverlayTypeIndex = base + 1;
		field.OverlayData = 1;
	} else {
		std::printf("note: TiberiumClass::SpreadPercentage is not declared; the spreading answers are not checked\n");
		Check("CanTiberiumSpread: nothing spreads without the percentage", !field.CanTiberiumSpread());
	}
	field.OverlayData = 0;
	Check("CanTiberiumSpread: an amount of 0 is not above 0 / 2", !field.CanTiberiumSpread());
	field.OverlayData = 1;
	field.OverlayTypeIndex = -1;
	Check("CanTiberiumSpread: no overlay", !field.CanTiberiumSpread());
	field.OverlayTypeIndex = base;
	Check("CanTiberiumSpread: an overlay that is no ore", !field.CanTiberiumSpread());
	field.OverlayTypeIndex = base + 1;
	field.SlopeIndex = 3;
	Check("CanTiberiumSpread: not on a slope", !field.CanTiberiumSpread());
	field.SlopeIndex = 0;
	static FakeObject thing;
	field.FirstObject = &thing;
	Check("CanTiberiumSpread: not under an object", !field.CanTiberiumSpread());
	field.FirstObject = nullptr;
	TiberiumClass::ArrayItems = savedItems;
	TiberiumClass::ArrayCount = savedCount;
	OverlayTypeClass::Array.Count = savedOverlays;

	// KillFeetMovingHere.
	RulesClass & rules = TheRules();
	WarheadTypeClass * const c4 = reinterpret_cast<WarheadTypeClass *>(static_cast<std::uintptr_t>(0x1234560));
	rules.C4Warhead = c4;
	int const savedBridge = Unsorted::BridgeHeight;
	Unsorted::BridgeHeight = 416;

	static CellClass bridge;
	static CellClass near1;
	static CellClass far1;
	static CellClass outside;
	Put(bridge, 60, 60);
	Put(near1, 58, 62);   // inside the 5 x 5
	Put(far1, 62, 58);
	Put(outside, 63, 60); // three away: not asked
	static Mover legsA, legsB, legsC, legsD, legsE;
	{
		FakeFoot a, b, c, d, e;
		FakeObject notFoot;
		a.Health = 100;
		b.Health = 77;
		c.Health = 50;
		d.Health = 60;
		e.Health = 70;
		a.Locomotor = &legsA;
		b.Locomotor = &legsB;
		c.Locomotor = nullptr; // no locomotor: passed over
		d.Locomotor = &legsD;
		e.Locomotor = &legsE;
		legsA.Answer = true;
		legsB.Answer = false;
		legsD.Answer = true;
		legsE.Answer = true;
		// near1: ground list a -> notFoot -> c ; bridge list b
		near1.FirstObject = &a;
		a.NextObject = &notFoot;
		notFoot.NextObject = &c;
		near1.AltObject = &b;
		// far1: bridge list d
		far1.AltObject = &d;
		// the cell itself and one outside the square hold e
		bridge.FirstObject = &e;

		bridge.AltOccupationFlags = 0x100; // the low byte is clear
		bridge.KillFeetMovingHere();
		Check("KillFeetMovingHere: nothing without something on the bridge", legsA.Asked == 0 && a.DamagesReceived == 0);

		bridge.AltOccupationFlags = 0x20;
		bridge.KillFeetMovingHere();
		Check("KillFeetMovingHere: movers are asked about the centre at bridge height", legsA.Asked == 1
			&& legsA.LastAsked.X == 60 * 256 + 128 && legsA.LastAsked.Y == 60 * 256 + 128 && legsA.LastAsked.Z == 416);
		Check("KillFeetMovingHere: one moving here takes its health from the C4 warhead", a.DamagesReceived == 1
			&& a.LastDamage == 100 && a.LastDamageDistance == 0 && a.LastDamageWarhead == c4 && a.LastDamageAttacker == nullptr
			&& a.LastDamageIgnoredDefenses && a.LastDamagePreventedEscape && a.LastDamageHouse == nullptr);
		Check("KillFeetMovingHere: one not moving here is left", legsB.Asked == 1 && b.DamagesReceived == 0);
		Check("KillFeetMovingHere: no locomotor, no question", c.DamagesReceived == 0);
		Check("KillFeetMovingHere: a non-foot is passed over", notFoot.DamagesReceived == 0);
		Check("KillFeetMovingHere: the bridge lists count", d.DamagesReceived == 1 && d.LastDamage == 60);
		Check("KillFeetMovingHere: the cell's own objects are not asked", legsE.Asked == 0 && e.DamagesReceived == 0);

		// Outside the square: not reached.
		bridge.FirstObject = nullptr;
		outside.FirstObject = &e;
		bridge.KillFeetMovingHere();
		Check("KillFeetMovingHere: three cells away is out of reach", legsE.Asked == 0 && a.DamagesReceived == 2);

		near1.FirstObject = nullptr;
		near1.AltObject = nullptr;
		far1.AltObject = nullptr;
		outside.FirstObject = nullptr;
		a.Locomotor = b.Locomotor = d.Locomotor = e.Locomotor = nullptr;
	}
	bridge.AltOccupationFlags = 0;
	Unsorted::BridgeHeight = savedBridge;
	rules.C4Warhead = nullptr;
}

// ---- Crate ----------------------------------------------------------

template <typename Rules>
bool SetCrateImages(Rules & rules, OverlayTypeClass * wood, OverlayTypeClass * crate, OverlayTypeClass * water)
{
	if constexpr (requires { rules.WoodCrateImg; rules.CrateImg; rules.WaterCrateImg; }) {
		rules.WoodCrateImg = wood;
		rules.CrateImg = crate;
		rules.WaterCrateImg = water;
		return true;
	} else {
		(void)rules; (void)wood; (void)crate; (void)water;
		return false;
	}
}

template <typename Rules>
bool SetCrateRegen(Rules & rules, double value)
{
	if constexpr (requires { rules.CrateRegen; }) {
		rules.CrateRegen = value;
		return true;
	} else {
		(void)rules; (void)value;
		return false;
	}
}

RectangleStruct RedrawRect(CellClass & cell)
{
	RectangleStruct shape;
	cell.ShapeRect(&shape);
	RectangleStruct containing;
	cell.GetContainingRect(&containing);
	RectangleStruct both;
	Drawing::Union(&both, containing, shape);
	return both;
}

bool LastDirtyIs(int count, RectangleStruct const & want)
{
	DynamicVectorClass<DirtyAreaStruct> const & areas = Drawing::DirtyAreas;
	if (want.Width <= 0 || want.Height <= 0) {
		// An empty rectangle still joins the list (nothing overlaps it).
	}
	if (areas.Count != count + 1) {
		std::printf("  dirty areas: %d, wanted %d\n", areas.Count, count + 1);
		return false;
	}
	RectangleStruct const & got = areas.Items[count].Rect;
	if (got.X != want.X || got.Y != want.Y || got.Width != want.Width || got.Height != want.Height) {
		std::printf("  got {%d, %d, %d, %d} wanted {%d, %d, %d, %d}\n", got.X, got.Y, got.Width, got.Height,
			want.X, want.Y, want.Width, want.Height);
		return false;
	}
	return !areas.Items[count].alphabool10;
}

void TestCrate()
{
	ScenarioClass & scenario = TheScenario();
	RulesClass & rules = TheRules();
	static TacticalClass tactical{};
	tactical.TacticalPos = Point2D{100, 40};
	TacticalClass * const savedTactical = TacticalClass::Instance;
	TacticalClass::Instance = &tactical;
	RectangleStruct const savedView = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{7, 16, 640, 400};
	MapClass & map = MapClass::Instance;
	RectangleStruct const savedMapRect = map.MapRect;
	RectangleStruct const savedVisible = map.VisibleRect;
	map.MapRect = RectangleStruct{0, 0, 50, 60};
	map.VisibleRect = RectangleStruct{2, 3, 40, 60};
	int const savedRedraw = map.RedrawBitfield;
	int const savedInit = Unsorted::ScenarioInit;
	int const savedFrame = Unsorted::CurrentFrame;
	int const savedDirty = Drawing::DirtyAreas.Count;
	int const savedOverlayTypes = OverlayTypeClass::Array.Count;
	int const savedOverlays = OverlayClass::Array.Count;
	bool const savedActive = Game::IsActive;
	Game::IsActive = true; // so that the tree on the cell is seen (CellClass::GetTerrain)

	int const base = OverlayTypeClass::Array.Count;
	static OverlayTypeClass wood;
	static OverlayTypeClass crate;
	static OverlayTypeClass water;
	static OverlayTypeClass wall;
	wood.ArrayIndex = base;
	crate.ArrayIndex = base + 1;
	water.ArrayIndex = base + 2;
	wall.ArrayIndex = base + 3;
	for (OverlayTypeClass * type : {&wood, &crate, &water, &wall}) {
		OverlayTypeClass::Array.AddItem(type);
	}
	bool const hasImages = SetCrateImages(rules, &wood, &crate, &water);
	bool const hasRegen = SetCrateRegen(rules, 2.0);
	if (!hasImages) {
		std::printf("note: RulesClass::WoodCrateImg / CrateImg / WaterCrateImg are not declared; the crate overlay itself is not checked\n");
	}
	if (!hasRegen) {
		std::printf("note: RulesClass::CrateRegen is not declared; the crate timer is checked for a regen of 0\n");
	}

	// A cell inside the usable area (56 < x + y <= 178, x - y < 34,
	// y - x < 46), with a tree on it so that an overlay made there stays
	// in limbo (OverlayClass::Unlimbo refuses) and nothing else of the
	// map is needed.
	static CellClass land;
	static CellClass sea;
	static CellClass edge;
	Put(land, 40, 40);
	Put(sea, 42, 40);
	Put(edge, 20, 20); // 20 + 20 is not above 56: outside the usable area
	static FakeTerrain tree;
	land.FirstObject = &tree;
	sea.FirstObject = &tree;
	sea.Land = LandType::Water;
	CellStruct const landAt{40, 40};
	CellStruct const seaAt{42, 40};
	CellStruct const edgeAt{20, 20};
	CellStruct const offMap{-5, 3};

	// RemoveOverlay.
	Drawing::DirtyAreas.Count = 0;
	land.OverlayTypeIndex = -1;
	land.OverlayData = 5;
	Check("RemoveOverlay: illegal coordinates", !Crate::RemoveOverlay(offMap));
	Check("RemoveOverlay: no overlay", !Crate::RemoveOverlay(landAt) && land.OverlayData == 5);
	land.OverlayTypeIndex = base + 3;
	Check("RemoveOverlay: another overlay stays", !Crate::RemoveOverlay(landAt) && land.OverlayTypeIndex == base + 3
		&& land.OverlayData == 5 && Drawing::DirtyAreas.Count == 0);
	if (hasImages) {
		for (int which = 0; which < 3; ++which) {
			Drawing::DirtyAreas.Count = 0;
			land.OverlayTypeIndex = base + which;
			land.OverlayData = 5;
			RectangleStruct const rect = RedrawRect(land);
			Check("RemoveOverlay: a crate picture goes", Crate::RemoveOverlay(landAt) && land.OverlayTypeIndex == -1
				&& land.OverlayData == 0);
			// Quirk: only Y is made relative to the view (its top is 16).
			Check("RemoveOverlay: the cell is redrawn, X not view-relative",
				LastDirtyIs(0, RectangleStruct{rect.X, rect.Y - 16, rect.Width, rect.Height}));
		}
	}
	land.OverlayTypeIndex = -1;
	land.OverlayData = 0;

	// PutOverlay.
	Drawing::DirtyAreas.Count = 0;
	Unsorted::ScenarioInit = 3;
	Check("PutOverlay: not outside the usable area", !Crate::PutOverlay(edgeAt) && Unsorted::ScenarioInit == 3);
	land.OverlayTypeIndex = base + 3;
	Check("PutOverlay: not onto another overlay", !Crate::PutOverlay(landAt) && Unsorted::ScenarioInit == 3
		&& Drawing::DirtyAreas.Count == 0 && OverlayClass::Array.Count == savedOverlays);
	land.OverlayTypeIndex = -1;
	{
		RectangleStruct const rect = RedrawRect(land);
		Check("PutOverlay: onto a free cell", Crate::PutOverlay(landAt) && Unsorted::ScenarioInit == 3);
		Check("PutOverlay: the cell is redrawn, relative to the view",
			LastDirtyIs(0, RectangleStruct{rect.X - 7, rect.Y - 16, rect.Width, rect.Height}));
		if (hasImages) {
			bool const made = OverlayClass::Array.Count == savedOverlays + 1;
			Check("PutOverlay: an overlay is made", made);
			if (made) {
				OverlayClass * const overlay = OverlayClass::Array.Items[savedOverlays];
				Check("PutOverlay: on land it is the wooden crate, owned by nobody", overlay->Type == &wood);
				OverlayClass::Array.RemoveItem(savedOverlays);
				delete overlay;
			}
		} else {
			Check("PutOverlay: no overlay without the pictures", OverlayClass::Array.Count == savedOverlays);
		}
		Drawing::DirtyAreas.Count = 0;
		Check("PutOverlay: onto water", Crate::PutOverlay(seaAt));
		if (hasImages) {
			bool const made = OverlayClass::Array.Count == savedOverlays + 1;
			Check("PutOverlay: an overlay is made on water", made);
			if (made) {
				OverlayClass * const overlay = OverlayClass::Array.Items[savedOverlays];
				Check("PutOverlay: on water it is the water crate", overlay->Type == &water);
				OverlayClass::Array.RemoveItem(savedOverlays);
				delete overlay;
			}
		}
	}

	// Take.
	{
		Crate box;
		Unsorted::CurrentFrame = 1000;
		Check("Take: a crate that is nowhere", !box.Take() && box.CrateTimer.StartTime == -1);
		box.Location = landAt;
		box.CrateTimer.StartTime = 900;
		box.CrateTimer.TimeLeft = 250;
		Check("Take: a crate on the map", box.Take() && box.Location.X == 0 && box.Location.Y == 0);
		Check("Take: the timer stops with what was left", box.CrateTimer.StartTime == -1 && box.CrateTimer.TimeLeft == 150);
		box.Location = landAt;
		box.CrateTimer.StartTime = 100;
		box.CrateTimer.TimeLeft = 250;
		box.Take();
		Check("Take: a timer that ran out stops at 0", box.CrateTimer.StartTime == -1 && box.CrateTimer.TimeLeft == 0);
		box.Location = CellStruct{0, 7}; // only 0,0 is nowhere
		box.CrateTimer.TimeLeft = 33;
		Check("Take: a stopped timer keeps its time", box.Take() && box.CrateTimer.TimeLeft == 33 && box.Location.Y == 0);
		if (hasImages) {
			land.OverlayTypeIndex = base + 1;
			land.OverlayData = 4;
			box.Location = landAt;
			box.Take();
			Check("Take: the crate's overlay goes", land.OverlayTypeIndex == -1 && land.OverlayData == 0);
		}
	}

	// Place.
	{
		Crate box;
		Unsorted::CurrentFrame = 2000;
		map.RedrawBitfield = 0;
		land.AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped);
		land.VisibleFrame = 0;
		land.OverlayTypeIndex = base + 3;
		box.Location = seaAt;
		box.CrateTimer.StartTime = 1990;
		box.CrateTimer.TimeLeft = 40;
		scenario.Random = Randomizer(7u);
		Check("Place: refused where the overlay cannot go", !box.Place(landAt));
		Check("Place: the old crate is taken off all the same", box.Location.X == 0 && box.Location.Y == 0
			&& box.CrateTimer.StartTime == -1 && box.CrateTimer.TimeLeft == 30 && land.VisibleFrame == 0);

		land.OverlayTypeIndex = -1;
		scenario.Random = Randomizer(7u);
		Randomizer twin(7u);
		int const drawn = twin.RandomRanged(0, 0x7FFFFFFE);
		Check("Place: onto a free cell", box.Place(landAt));
		Check("Place: the crate lies there and the cell is noted", box.Location.X == 40 && box.Location.Y == 40
			&& land.VisibleFrame == 2000);
		Check("Place: the timer starts now", box.CrateTimer.StartTime == 2000);
		if (hasRegen) {
			// CrateRegen 2: between 900 and 3600 frames.
			long double const fraction = static_cast<long double>(drawn) * 0x1.0000000400000p-31L;
			int const want = static_cast<int>(900.0L + 2700.0L * fraction);
			Check("Place: the time is drawn between a quarter and the whole of CrateRegen",
				box.CrateTimer.TimeLeft == want && want >= 900 && want <= 3600);
			Check("Place: the clock word is the high half of 3600.0", box.CrateTimer.Clock == 0x40AC2000);
		} else {
			Check("Place: a regen of 0 gives a time of 0", box.CrateTimer.TimeLeft == 0 && box.CrateTimer.Clock == 0);
		}
		// The generator moved on by exactly one number.
		Check("Place: one number is drawn", scenario.Random.RandomRanged(0, 1000) == twin.RandomRanged(0, 1000));
		while (OverlayClass::Array.Count > savedOverlays) {
			OverlayClass * const overlay = OverlayClass::Array.Items[OverlayClass::Array.Count - 1];
			OverlayClass::Array.RemoveItem(OverlayClass::Array.Count - 1);
			delete overlay;
		}
	}

	Game::IsActive = savedActive;
	land.FirstObject = nullptr;
	sea.FirstObject = nullptr;
	land.AltFlags = 0;
	SetCrateImages(rules, nullptr, nullptr, nullptr);
	tactical.VisibleCellCount = 0;
	OverlayTypeClass::Array.Count = savedOverlayTypes;
	Drawing::DirtyAreas.Count = savedDirty;
	Unsorted::CurrentFrame = savedFrame;
	Unsorted::ScenarioInit = savedInit;
	map.RedrawBitfield = savedRedraw;
	map.MapRect = savedMapRect;
	map.VisibleRect = savedVisible;
	DSurface::ViewBounds = savedView;
	TacticalClass::Instance = savedTactical;
}

// ---- DisplayClass ---------------------------------------------------

template <typename Techno>
constexpr bool HasGapSlots()
{
	return requires(Techno & techno) { techno.CreateGap(); techno.DestroyGap(); };
}

class Watcher : public FakeTechno
{
public:
	explicit Watcher(AbstractType kind) : FakeTechno(kind) {}
	void UpdateSight(bool outerRingsOnly, bool unused, bool forHouse, HouseClass * house, int range) override
	{
		++Sights;
		SightOuter = outerRingsOnly;
		SightUnused = unused;
		SightForHouse = forHouse;
		SightHouse = house;
		SightRange = range;
	}
	void vt_entry_48C(bool outerRingsOnly, bool unused, bool forHouse, HouseClass * house) override
	{
		++Unsights;
		UnsightOuter = outerRingsOnly;
		UnsightUnused = unused;
		UnsightForHouse = forHouse;
		UnsightHouse = house;
	}
	int Sights = 0;
	bool SightOuter = true;
	bool SightUnused = false;
	bool SightForHouse = false;
	HouseClass * SightHouse = nullptr;
	int SightRange = -1;
	int Unsights = 0;
	bool UnsightOuter = true;
	bool UnsightUnused = false;
	bool UnsightForHouse = false;
	HouseClass * UnsightHouse = nullptr;
};

void TestDisplay()
{
	RulesClass & rules = TheRules();
	// Without a tactical view RevealArea3 does nothing: the test looks at
	// the calls each techno receives.
	TacticalClass * const savedTactical = TacticalClass::Instance;
	TacticalClass::Instance = nullptr;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 3; // "controlled by the player" is being the player's house
	static HouseClass player;
	static HouseClass ally;
	static HouseClass enemy;
	player.ArrayIndex = 1;
	ally.ArrayIndex = 2;
	enemy.ArrayIndex = 3;
	ally.Allies = 1u << 1;
	enemy.Allies = 0;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &player;
	static BuildingTypeClass plainType;
	static BuildingTypeClass beacon;
	beacon.RevealToAll = true;
	{
		Watcher mine(AbstractType::Unit);
		Watcher mineUnseen(AbstractType::Unit);
		Watcher mineBuilding(AbstractType::Building);
		Watcher allyBuilding(AbstractType::Building);
		Watcher allyUnit(AbstractType::Unit);
		Watcher enemyBeacon(AbstractType::Building);
		Watcher enemyUnit(AbstractType::Unit);
		Watcher hidden(AbstractType::Unit);
		Watcher * const all[8] = {&mine, &mineUnseen, &mineBuilding, &allyBuilding, &allyUnit, &enemyBeacon, &enemyUnit, &hidden};
		for (Watcher * watcher : all) {
			watcher->InLimbo = false;
			watcher->TypePtr = &plainType;
			watcher->LastSightRange = 4;
		}
		mine.Owner = mineUnseen.Owner = mineBuilding.Owner = hidden.Owner = &player;
		allyBuilding.Owner = allyUnit.Owner = &ally;
		enemyBeacon.Owner = enemyUnit.Owner = &enemy;
		mine.DiscoveredByCurrentPlayer = true;
		mineBuilding.DiscoveredByCurrentPlayer = true;
		hidden.DiscoveredByCurrentPlayer = true;
		hidden.InLimbo = true;
		enemyBeacon.TypePtr = &beacon;

		DisplayClass & display = DisplayClass::Instance;
		rules.AllyReveal = true;
		display.UpdateAllSight(false, true);
		Check("UpdateAllSight: the player's discovered unit looks around, nothing set", mine.Sights == 1 && !mine.SightOuter
			&& !mine.SightUnused && !mine.SightForHouse && mine.SightHouse == nullptr && mine.SightRange == 0);
		Check("UpdateAllSight: an undiscovered one does not", mineUnseen.Sights == 0);
		Check("UpdateAllSight: the player's building too", mineBuilding.Sights == 1);
		Check("UpdateAllSight: an allied building passes the second argument on", allyBuilding.Sights == 1
			&& allyBuilding.SightUnused && !allyBuilding.SightForHouse && allyBuilding.SightHouse == nullptr);
		Check("UpdateAllSight: an allied unit does nothing", allyUnit.Sights == 0);
		Check("UpdateAllSight: a RevealToAll building looks for the player", enemyBeacon.Sights == 1 && enemyBeacon.SightForHouse
			&& enemyBeacon.SightHouse == &player && !enemyBeacon.SightUnused && enemyBeacon.SightRange == 0);
		Check("UpdateAllSight: an enemy unit does nothing", enemyUnit.Sights == 0);
		Check("UpdateAllSight: objects in limbo are passed over", hidden.Sights == 0);

		// Without AllyReveal the allied building is like any other.
		rules.AllyReveal = false;
		display.UpdateAllSight(false, true);
		Check("UpdateAllSight: no AllyReveal, no allied sight", allyBuilding.Sights == 1 && mine.Sights == 2);
		// Buildings left out.
		rules.AllyReveal = true;
		display.UpdateAllSight(true, false);
		Check("UpdateAllSight: buildings are skipped on request", mineBuilding.Sights == 2 && allyBuilding.Sights == 1
			&& enemyBeacon.Sights == 2 && mine.Sights == 3);

		display.RemoveAllSight(false, true);
		Check("RemoveAllSight: the player's discovered unit takes its sight back", mine.Unsights == 1 && !mine.UnsightOuter
			&& !mine.UnsightUnused && !mine.UnsightForHouse && mine.UnsightHouse == nullptr);
		Check("RemoveAllSight: an undiscovered one does not", mineUnseen.Unsights == 0);
		Check("RemoveAllSight: an allied building passes the second argument on", allyBuilding.Unsights == 1
			&& allyBuilding.UnsightUnused && !allyBuilding.UnsightForHouse && allyBuilding.UnsightHouse == nullptr);
		Check("RemoveAllSight: nobody else", allyUnit.Unsights == 0 && enemyBeacon.Unsights == 0 && enemyUnit.Unsights == 0
			&& hidden.Unsights == 0 && mineBuilding.Unsights == 1);
		display.RemoveAllSight(true, false);
		Check("RemoveAllSight: buildings are skipped on request", mineBuilding.Unsights == 1 && allyBuilding.Unsights == 1
			&& mine.Unsights == 2);
		Check("the sight functions never call UpdateSight / slot 291 crosswise", mine.Sights == 3 && allyBuilding.Sights == 1);
		if (!HasGapSlots<TechnoClass>()) {
			std::printf("note: TechnoClass::CreateGap / DestroyGap are not declared; the gap calls are not checked\n");
		}
	}
	HouseClass::CurrentPlayer = savedPlayer;
	SessionClass::Instance.GameMode = savedMode;
	TacticalClass::Instance = savedTactical;
}

// ---- BitFont --------------------------------------------------------

void TestFont()
{
	static std::vector<unsigned short> symbols(0x10000, 0);
	static unsigned char bitmaps[8] = {};
	static unsigned char fallback[1] = {4};
	static BitFont::InternalData data{};
	data.SymbolDataSize = 1;
	data.SymbolTable = symbols.data();
	data.Bitmaps = bitmaps;
	symbols[u'a'] = 1; bitmaps[0] = 5;
	symbols[u'b'] = 2; bitmaps[1] = 6;
	symbols[u'c'] = 3; bitmaps[2] = 7;
	symbols[u' '] = 4; bitmaps[3] = 3;
	symbols[u'W'] = 5; bitmaps[4] = 12;
	BitFont font;
	font.InternalPTR = &data;
	font.DefaultGlyph = nullptr;
	font.LineHeight = 10;
	font.TabWidth = 8;
	font.CharSpacing = 1;

	// GetTextWidth: "abc" is 6 + 7 + 8 = 21 wide.
	Check("GetTextWidth: three glyphs", font.GetTextWidth(u"abc", 0) == 21);
	Check("GetTextWidth: the widest line", font.GetTextWidth(u"a\nabc", 0) == 21);
	Check("GetTextWidth: no text", font.GetTextWidth(nullptr, 55) == 0);
	BitFont none;
	Check("GetTextWidth: no font", none.GetTextWidth(u"abc", 55) == 0);

	// FitTextLength. Pen positions of "ab cW": a 6, b 13, space 17, c 25,
	// W 38.
	Check("FitTextLength: no font", none.FitTextLength(u"abc", 100, 0, 0) == 0);
	Check("FitTextLength: no text", font.FitTextLength(nullptr, 100, 0, 0) == 0);
	Check("FitTextLength: empty text", font.FitTextLength(u"", 100, 0, 0) == 0);
	Check("FitTextLength: everything fits", font.FitTextLength(u"ab cW", 38, 0, 0) == 5);
	Check("FitTextLength: one pixel short cuts the last", font.FitTextLength(u"ab cW", 37, 0, 0) == 4);
	Check("FitTextLength: cut inside a word without whole words", font.FitTextLength(u"ab cW", 24, 0, 0) == 3);
	Check("FitTextLength: whole words go back to after the space", font.FitTextLength(u"ab cW", 37, 0, 1) == 3);
	Check("FitTextLength: overflow on the space itself keeps the count", font.FitTextLength(u"ab cW", 16, 0, 1) == 2);
	Check("FitTextLength: a word with no space before it is cut", font.FitTextLength(u"abcW", 24, 0, 1) == 3);
	Check("FitTextLength: nothing fits", font.FitTextLength(u"abc", 5, 0, 1) == 0);
	Check("FitTextLength: the character limit", font.FitTextLength(u"ab cW", 100, 2, 0) == 2);
	Check("FitTextLength: a line break ends whole-word lines", font.FitTextLength(u"ab\ncW", 100, 0, 1) == 3);
	Check("FitTextLength: a carriage return too", font.FitTextLength(u"a\rbc", 100, 0, 1) == 2);
	Check("FitTextLength: and not otherwise", font.FitTextLength(u"ab\ncW", 100, 0, 0) == 5);
	// A tab moves to the next stop of 8: a 6, tab 8, b 15.
	Check("FitTextLength: a tab goes to the next stop", font.FitTextLength(u"a\tb", 14, 0, 0) == 2
		&& font.FitTextLength(u"a\tb", 15, 0, 0) == 3);
	// A character the table lacks takes the default glyph (4 + 1), or
	// nothing without one.
	Check("FitTextLength: an unknown character adds nothing without a default glyph",
		font.FitTextLength(u"aZZZb", 13, 0, 0) == 5);
	font.DefaultGlyph = fallback;
	Check("FitTextLength: the default glyph's width otherwise", font.FitTextLength(u"aZZZb", 13, 0, 0) == 2);

	BitFont * const savedFont = BitFont::Instance;
	BitFont::Instance = nullptr;
	Check("GetFont: null before the font is loaded", Drawing::GetFont() == nullptr);
	BitFont::Instance = &font;
	Check("GetFont: BitFont::Instance", Drawing::GetFont() == &font);
	BitFont::Instance = savedFont;
}

// ---- Audio ----------------------------------------------------------

int Stops = 0;
int Locks = 0;
int Unlocks = 0;
void CountStop(AudioChannelTag *) { ++Stops; }
void CountLock(AudioChannelTag *) { ++Locks; }
void CountUnlock(AudioChannelTag *) { ++Unlocks; }

void TestAudio()
{
	AudioDeviceTag * const savedDevice = Audio::Device;
	Audio::Device = nullptr;
	Check("HasDevice: none", !Audio::HasDevice() && Audio::GetDevice() == nullptr);
	AudioDeviceTag * const device = reinterpret_cast<AudioDeviceTag *>(static_cast<std::uintptr_t>(0x5550));
	Audio::Device = device;
	Check("HasDevice: one", Audio::HasDevice() && Audio::GetDevice() == device);
	Audio::Device = savedDevice;

	static AudioDriverTag driver;
	driver.Stop = CountStop;
	driver.Lock = CountLock;
	driver.Unlock = CountUnlock;
	static AudioChannelTag channel;
	channel.Driver = &driver;
	channel.Flags = 1;
	channel.unknown_168 = 9;
	AudioStream stream;

	// Halt.
	stream.Channel = nullptr;
	stream.Halt();
	Check("Halt: no channel, nothing", Locks == 0);
	stream.Channel = &channel;
	stream.Busy = 1;
	stream.Halt();
	Check("Halt: a busy stream, nothing", Locks == 0 && channel.unknown_168 == 9);
	stream.Busy = 0;
	stream.Halt();
	Check("Halt: the channel is halted", Locks == 1 && Stops == 1 && Unlocks == 1 && channel.unknown_168 == 0);

	// IsPlaying.
	stream.Flags = 0;
	Check("IsPlaying: flag 1 clear", stream.IsPlaying() == 0);
	stream.Flags = 0xFFFFFFFE;
	Check("IsPlaying: only flag 1 counts", stream.IsPlaying() == 0);
	stream.Flags = 7;
	Check("IsPlaying: flag 1 set", stream.IsPlaying() == 1);

	// IsFading / FadeOut.
	channel.Volume = VolumeStruct{};
	channel.Volume.Current = 0x4000 << 16;
	channel.Volume.Target = 0x4000 << 16;
	stream.Flags = 1;
	Check("IsFading: at rest", stream.IsFading() == 0);
	stream.FadeOut();
	Check("FadeOut: the channel's level is to fade to 0", channel.Volume.Target == 0 && channel.Volume.Current == (0x4000 << 16)
		&& (channel.Volume.Flags & VolumeStruct::Immediate) == 0);
	Check("IsFading: on its way", stream.IsFading() == 1);
	stream.Flags = 2;
	Check("IsFading: not for a stream that is not playing", stream.IsFading() == 0);

	// The channel words.
	stream.SetChannel94(0x1111);
	stream.SetChannel9C(0x2222);
	Check("SetChannel94 / 9C: the channel's words", channel.unknown_94 == 0x1111 && channel.unknown_9C == 0x2222);

	// SetName: strncpy of 0x50, the last byte ended.
	std::memset(stream.Name, 'x', sizeof stream.Name);
	stream.SetName("theme01");
	bool zeroFilled = true;
	for (int i = 7; i < 0x50; ++i) {
		zeroFilled = zeroFilled && stream.Name[i] == '\0';
	}
	Check("SetName: copied and zero-filled", std::strcmp(stream.Name, "theme01") == 0 && zeroFilled);
	char longName[0x60];
	std::memset(longName, 'n', sizeof longName);
	longName[0x5F] = '\0';
	stream.SetName(longName);
	Check("SetName: a long name is cut to 0x4F characters", std::strlen(stream.Name) == 0x4F && stream.Name[0x4E] == 'n');

	stream.unknown_20 = 0x123456789ABCLL;
	Check("GetValue20: the 64-bit number", stream.GetValue20() == 0x123456789ABCLL);
	Check("AudioStream::Instance starts null", AudioStream::Instance == nullptr);
}

} // namespace

int main()
{
	RulesClass::Instance = &TheRules();
	ScenarioClass::Instance = &TheScenario();
	CellClass ** const savedItems = MapClass::Instance.CellItems;
	int const savedCapacity = MapClass::Instance.CellCapacity;
	MapClass::Instance.CellItems = Cells().data();
	MapClass::Instance.CellCapacity = static_cast<int>(Cells().size());

	TestAStar();
	TestVectorClear();
	TestCell();
	TestCrate();
	TestDisplay();
	TestFont();
	TestAudio();

	MapClass::Instance.CellItems = savedItems;
	MapClass::Instance.CellCapacity = savedCapacity;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
