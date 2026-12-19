// Render's pass over the objects of the five drawing layers (wave 18g).
// Expected values by hand from the disassembly, the lepton box checked
// with a small Python model of the matrix (float32 rows 0x408888CE and
// 0x410888CE, the sums as Matrix3D_MatrixApply forms them):
//  - TacticalPos is (-301, 7), the view {0, 0, 640, 400} (both
//    DSurface::ViewBounds and view_bound), the height factor 0.25;
//  - the box's corner is the pixel (20 - 301, 7 - 400) through the matrix,
//    (-3272.56, -3434.69) truncated; the right corner (1280 - 301, 207)
//    gives X 5943.51 and the bottom one (-640 - 301, 207) Y 5781.38, so
//    the box is X -3272 to 15157 and Y -3434 to 14995, each inclusive
//    (the size twice 9215 both ways);
//  - a position (X, Y, Z) is drawn at ((30 X - 30 Y) / 256 + 301,
//    (15 X + 15 Y) / 256 - AdjustForZ(Z) - 7), each division toward zero,
//    and kept from -360 to 1000 across and -180 to 580 down.
// VERIFIES 0x6D8DB0
#include "fakes.h"
#include "w12a_typerules.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "layer/layerclass.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"

#include <cstdio>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// What the objects were asked to do, in order.
struct Event
{
	std::string Text;
	RectangleStruct const * Bounds;
	bool Force;
	bool Visible;
	RectangleStruct Copy{0, 0, 0, 0}; // the bounds as they were (the tip's is a local of the pass)
};
std::vector<Event> events;

std::string At(Point2D const & point)
{
	return "(" + std::to_string(point.X) + "," + std::to_string(point.Y) + ")";
}

// An object that answers the positions the test gives (slots 18, 19 and
// 43) and records its draws (slots 65, 67 and 68).
template<class Base>
struct Seen : Base
{
	template<class... Args>
	explicit Seen(char const * name, Args... args) : Base(args...), Name(name)
	{
	}
	CoordStruct * GetCoords(CoordStruct * result) const override
	{
		*result = Centre;
		return result;
	}
	CoordStruct * GetRenderCoords(CoordStruct * result) const override
	{
		*result = Render;
		return result;
	}
	CoordStruct * GetDestination(CoordStruct * result, TechnoClass *) const override
	{
		++Destinations;
		*result = Centre;
		return result;
	}
	void DrawBehind(Point2D const * location, RectangleStruct const * bounds) const override
	{
		events.push_back({std::string(Name) + ":B" + At(*location), bounds, false, this->IsVisible});
	}
	void DrawExtras(Point2D const * location, RectangleStruct const * bounds) const override
	{
		events.push_back({std::string(Name) + ":E" + At(*location), bounds, false, this->IsVisible});
	}
	bool DrawIfVisible(RectangleStruct * bounds, bool force, unsigned unknown) override
	{
		events.push_back({std::string(Name) + ":D" + std::to_string(unknown), bounds, force, this->IsVisible});
		return true;
	}
	char const * Name;
	CoordStruct Centre{0, 0, 0};
	CoordStruct Render{0, 0, 0};
	mutable int Destinations = 0;
};

// A building that also records its extra information (slot 278).
struct Tower : Seen<FakeBuilding>
{
	explicit Tower(char const * name) : Seen<FakeBuilding>(name) {}
	void DrawExtraInfo(Point2D const * location, Point2D const * original, RectangleStruct const * bounds) const override
	{
		events.push_back({std::string(Name) + ":T" + At(*location) + At(*original), bounds, false, IsVisible, *bounds});
	}
};

using Walker = Seen<FakeFoot>;
using Thing = Seen<FakeObject>;
using Anim = Seen<FakeAnim>;
using Tree = Seen<FakeTerrain>;

template<class T>
struct Lent
{
	Lent(DynamicVectorClass<T> & vector, std::vector<T> & items)
		: Vector(vector), Items(vector.Items), Count(vector.Count), Capacity(vector.Capacity), Allocated(vector.IsAllocated)
	{
		vector.Items = items.data();
		vector.Count = static_cast<int>(items.size());
		vector.Capacity = static_cast<int>(items.size());
		vector.IsAllocated = false;
	}
	~Lent()
	{
		Vector.Items = Items;
		Vector.Count = Count;
		Vector.Capacity = Capacity;
		Vector.IsAllocated = Allocated;
	}
	DynamicVectorClass<T> & Vector;
	T * Items;
	int Count;
	int Capacity;
	bool Allocated;
};

CoordStruct const inBox{1000, 1000, 0};

void Ready(ObjectClass & object, CoordStruct location)
{
	object.Location = location;
	object.IsVisible = true; // cleared by the pass before anything else
}

std::string Joined()
{
	std::string text;
	for (Event const & event : events) {
		text += event.Text + " ";
	}
	return text;
}

void TestPass(TacticalClass & tactical)
{
	RectangleStruct const savedView = DSurface::ViewBounds;
	RectangleStruct const savedBound = TacticalClass::view_bound;
	double const savedFactor = TacticalClass::HeightToPixelFactor;
	void * const savedWindow = Game::hWnd;
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
	TacticalClass::view_bound = RectangleStruct{0, 0, 640, 400};
	TacticalClass::HeightToPixelFactor = 0.25;
	tactical.TacticalPos = Point2D{-301, 7};
	ScenarioClass scenario;
	scenario.SpecialFlags = 0x1000u; // FogOfWar: the map fogs nothing
	ScenarioClass::Instance = &scenario;
	static int window = 0;
	Game::hWnd = &window;

	// The player owns the tower (left alive with the types, as in the
	// other draw tests).
	HouseTypeClass * const country = new HouseTypeClass();
	country->ArrayIndex = 0;
	HouseClass * const player = new HouseClass();
	player->Type = country;
	player->ArrayIndex = 0;
	HouseClass::CurrentPlayer = player;
	BuildingTypeClass * const towerType = new BuildingTypeClass();
	AnimTypeClass * const smoke = new AnimTypeClass();
	smoke->ShouldFogRemove = true;
	TerrainTypeClass * const still = new TerrainTypeClass();
	TerrainTypeClass * const swaying = new TerrainTypeClass();
	swaying->IsAnimated = true;

	// Layer 0: anything else, its point ProjectLeptons less the rise
	// ((0, 100): -3000 / 256 = -11 toward zero, 1500 / 256 = 5).
	Thing other1("other1", AbstractType::VoxelAnim, nullptr);
	Ready(other1, inBox);
	other1.Centre = CoordStruct{0, 100, 0};
	// Layer 1: foot objects; one at the box's left edge less one, one in
	// the box but drawn far right ((20000, 0): 2343 + 301 = 2644 > 1000).
	Walker walker("walker", AbstractType::Unit);
	Ready(walker, inBox);
	walker.Centre = CoordStruct{2560, 2560, 0};
	Walker lost("lost", AbstractType::Unit);
	Ready(lost, CoordStruct{-3273, 1000, 0});
	lost.Centre = walker.Centre;
	Walker far("far", AbstractType::Unit);
	Ready(far, inBox);
	far.Centre = CoordStruct{20000, 0, 0};
	// Layer 2: the buildings, anims and terrain objects (left alive).
	Tower * const tower = new Tower("tower");
	Ready(*tower, inBox);
	tower->Type = towerType;
	tower->Owner = player;
	tower->IsOnMap = true;
	tower->IsSelected = true;
	tower->DisplayProductionTo = 0;
	tower->Centre = CoordStruct{2560, 0, 0};
	tower->Render = CoordStruct{512, 0, 0};
	Tower * const ruin = new Tower("ruin");
	Ready(*ruin, inBox);
	ruin->Type = towerType;
	ruin->Owner = player;
	ruin->IsOnMap = true;
	ruin->IsSelected = true;
	ruin->Centre = CoordStruct{0, 20000, 0}; // -2343 + 301 = -2042: CoordsToClient refuses it
	ruin->Render = ruin->Centre;
	Tower * const stored = new Tower("stored"); // in the list only, not on the map
	stored->Type = towerType;
	stored->Owner = player;
	stored->IsSelected = true;
	stored->IsVisible = true;
	stored->Render = tower->Render;
	Anim * const anim = new Anim("anim");
	anim->Type = smoke;
	anim->AbstractFlags = static_cast<unsigned char>(AbstractFlag::Object);
	Ready(*anim, CoordStruct{-5000, -5000, 0}); // the anim's box is asked with slot 18
	anim->Centre = inBox;
	Anim * const anim2 = new Anim("anim2");
	anim2->Type = smoke;
	anim2->AbstractFlags = static_cast<unsigned char>(AbstractFlag::Object);
	Ready(*anim2, inBox);
	anim2->Centre = CoordStruct{-5000, 0, 0};
	Tree * const tree = new Tree("tree");
	tree->Type = still;
	tree->AbstractFlags = static_cast<unsigned char>(AbstractFlag::Object);
	Ready(*tree, inBox);
	Tree * const falling = new Tree("falling");
	falling->Type = still;
	falling->IsCrumbling = true;
	falling->AbstractFlags = static_cast<unsigned char>(AbstractFlag::Object);
	Ready(*falling, inBox);
	Tree * const palm = new Tree("palm");
	palm->Type = swaying;
	palm->AbstractFlags = static_cast<unsigned char>(AbstractFlag::Object);
	Ready(*palm, CoordStruct{15158, 1000, 0});
	Tree * const willow = new Tree("willow");
	willow->Type = swaying;
	willow->AbstractFlags = static_cast<unsigned char>(AbstractFlag::Object);
	Ready(*willow, CoordStruct{15157, 14995, 0});
	// Layer 3: the rise (AdjustForZ(104) = 26) and the edges of the view:
	// (0, 5641) is -169230 / 256 = -661 (-360), (0, 5650) -662 (-361);
	// (5010, 5010) is 150300 / 256 = 587 (580), (5020, 5020) 588 (581).
	Thing high("high", AbstractType::VoxelAnim, nullptr);
	Ready(high, inBox);
	high.Centre = CoordStruct{0, 2560, 104};
	Thing edgeX("edgeX", AbstractType::VoxelAnim, nullptr);
	Ready(edgeX, inBox);
	edgeX.Centre = CoordStruct{0, 5641, 0};
	Thing pastX("pastX", AbstractType::VoxelAnim, nullptr);
	Ready(pastX, inBox);
	pastX.Centre = CoordStruct{0, 5650, 0};
	Thing edgeY("edgeY", AbstractType::VoxelAnim, nullptr);
	Ready(edgeY, inBox);
	edgeY.Centre = CoordStruct{5010, 5010, 0};
	Thing pastY("pastY", AbstractType::VoxelAnim, nullptr);
	Ready(pastY, inBox);
	pastY.Centre = CoordStruct{5020, 5020, 0};
	// Layer 4: the box's edges, each and one past it.
	Thing boxL("boxL", AbstractType::VoxelAnim, nullptr);
	Ready(boxL, CoordStruct{-3272, 0, 0});
	Thing pastL("pastL", AbstractType::VoxelAnim, nullptr);
	Ready(pastL, CoordStruct{-3273, 0, 0});
	Thing boxT("boxT", AbstractType::VoxelAnim, nullptr);
	Ready(boxT, CoordStruct{0, -3434, 0});
	Thing pastT("pastT", AbstractType::VoxelAnim, nullptr);
	Ready(pastT, CoordStruct{0, -3435, 0});
	Thing boxR("boxR", AbstractType::VoxelAnim, nullptr);
	Ready(boxR, CoordStruct{15157, 0, 0});
	Thing pastR("pastR", AbstractType::VoxelAnim, nullptr);
	Ready(pastR, CoordStruct{15158, 0, 0});
	Thing boxB("boxB", AbstractType::VoxelAnim, nullptr);
	Ready(boxB, CoordStruct{0, 14995, 0});
	Thing pastB("pastB", AbstractType::VoxelAnim, nullptr);
	Ready(pastB, CoordStruct{0, 14996, 0});
	for (Thing * thing : {&boxL, &pastL, &boxT, &pastT, &boxR, &pastR, &boxB, &pastB}) {
		thing->Centre = walker.Centre;
	}

	std::vector<ObjectClass *> layer0{&other1, nullptr}; // a null entry is skipped (with the fixes)
	if constexpr (!Fixes::Enabled) {
		layer0.pop_back(); // the executable writes through it (a fault)
	}
	std::vector<ObjectClass *> layer1{&walker, &lost, &far};
	std::vector<ObjectClass *> layer2{tower, ruin, anim, anim2, tree, falling, palm, willow};
	std::vector<ObjectClass *> layer3{&high, &edgeX, &pastX, &edgeY, &pastY};
	std::vector<ObjectClass *> layer4{&boxL, &pastL, &boxT, &pastT, &boxR, &pastR, &boxB, &pastB};
	std::vector<BuildingClass *> buildings{stored, ruin, tower};
	{
		Lent<ObjectClass *> lent0(LayerArray[0], layer0);
		Lent<ObjectClass *> lent1(LayerArray[1], layer1);
		Lent<ObjectClass *> lent2(LayerArray[2], layer2);
		Lent<ObjectClass *> lent3(LayerArray[3], layer3);
		Lent<ObjectClass *> lent4(LayerArray[4], layer4);
		Lent<BuildingClass *> lentBuildings(BuildingClass::Array, buildings);

		events.clear();
		tactical.DrawObjects(true);
		std::string const want = "other1:B(290,-2) other1:D0 "
			"walker:B(301,293) walker:D0 "
			"tower:B(601,143) tower:E(601,143) tower:D1 ruin:D1 anim:D0 falling:D0 willow:D0 "
			"tower:T(351,33)(361,23) "
			"high:B(1,117) high:D0 edgeX:B(-360,323) edgeX:D0 edgeY:B(301,580) edgeY:D0 "
			"boxL:B(301,293) boxL:D0 boxT:B(301,293) boxT:D0 boxR:B(301,293) boxR:D0 boxB:B(301,293) boxB:D0 "
			"walker:E(301,293) tower:E(601,143) ";
		std::string const got = Joined();
		Check("the draws, layer by layer, the tips after the ground layer, the extras last", got == want);
		if (got != want) {
			std::printf("  got  %s\n  want %s\n", got.c_str(), want.c_str());
		}
		bool viewBounds = true;
		bool forced = true;
		bool visible = true;
		RectangleStruct const * tipBounds = nullptr;
		RectangleStruct tip{0, 0, 0, 0};
		for (Event const & event : events) {
			if (event.Text.find(":T") != std::string::npos) {
				tipBounds = event.Bounds;
				tip = event.Copy;
				continue;
			}
			viewBounds = viewBounds && event.Bounds == &DSurface::ViewBounds;
			visible = visible && event.Visible;
			if (event.Text.find(":D") != std::string::npos) {
				forced = forced && event.Force;
			}
		}
		Check("draws: the view's own rectangle", viewBounds);
		Check("draws: `force` passed on", forced);
		Check("draws: IsVisible already set", visible);
		Check("tip: a copy of the view's rectangle", tipBounds != nullptr && tipBounds != &DSurface::ViewBounds
			&& tip.X == 0 && tip.Y == 0 && tip.Width == 640 && tip.Height == 400);
		Check("visible: the drawn ones and the techno CoordsToClient refused", other1.IsVisible && walker.IsVisible
			&& tower->IsVisible && ruin->IsVisible && anim->IsVisible && falling->IsVisible && willow->IsVisible
			&& high.IsVisible && edgeX.IsVisible && edgeY.IsVisible && boxL.IsVisible && boxT.IsVisible
			&& boxR.IsVisible && boxB.IsVisible);
		Check("visible: the others cleared", !lost.IsVisible && !far.IsVisible && !anim2->IsVisible
			&& !tree->IsVisible && !palm->IsVisible && !pastX.IsVisible && !pastY.IsVisible && !pastL.IsVisible
			&& !pastT.IsVisible && !pastR.IsVisible && !pastB.IsVisible);
		Check("destinations: in the box, then again when visible", walker.Destinations == 2 && far.Destinations == 1
			&& lost.Destinations == 0);

		// Not forced; without a window the extras' fog test is not made.
		Game::hWnd = nullptr;
		events.clear();
		tactical.DrawObjects(false);
		Check("again: the same draws", Joined() == want);
		bool unforced = true;
		for (Event const & event : events) {
			if (event.Text.find(":D") != std::string::npos) {
				unforced = unforced && !event.Force;
			}
		}
		Check("again: not forced", unforced);

		// LIBRARY Delta4 (Phobos 0.4): the tips after everything else, at
		// the building's centre (the extras' point, (601, 143)) instead of
		// its render corner.
		Library::Select(Library::Id::Delta4);
		events.clear();
		tactical.DrawObjects(false);
		std::string const atCentre = "other1:B(290,-2) other1:D0 "
			"walker:B(301,293) walker:D0 "
			"tower:B(601,143) tower:E(601,143) tower:D1 ruin:D1 anim:D0 falling:D0 willow:D0 "
			"high:B(1,117) high:D0 edgeX:B(-360,323) edgeX:D0 edgeY:B(301,580) edgeY:D0 "
			"boxL:B(301,293) boxL:D0 boxT:B(301,293) boxT:D0 boxR:B(301,293) boxR:D0 boxB:B(301,293) boxB:D0 "
			"walker:E(301,293) tower:E(601,143) "
			"tower:T(591,153)(601,143) ";
		std::string const last = Joined();
		Check("Delta4: the tips last, from the building's centre", last == atCentre);
		if (last != atCentre) {
			std::printf("  got  %s\n  want %s\n", last.c_str(), atCentre.c_str());
		}
		Library::Clear();
	}

	ScenarioClass::Instance = nullptr;
	HouseClass::CurrentPlayer = nullptr;
	Game::hWnd = savedWindow;
	TacticalClass::HeightToPixelFactor = savedFactor;
	TacticalClass::view_bound = savedBound;
	DSurface::ViewBounds = savedView;
}

} // namespace

int main()
{
	RulesToTheEnd();
	static TacticalClass tactical{};
	TestPass(tactical);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
