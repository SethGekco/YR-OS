// FootClass::DrawLocomotorShadow (0x4DB0D0) and AircraftClass::DrawIt
// (slot 69, 0x4144B0) (wave 20b, lower range), run by their qualified
// names on the wave 10a world. Expected values by hand from the
// disassembly. The shadow goes through the converted
// TechnoClass::DrawVoxelShadow (0x706BD0, verified by
// w20u_voxelshadow_test) from its cache: each key the test expects holds a
// one-pixel picture at offset (2, 3), which DrawCachedVoxel blits through
// the aircraft's remap (a shape-spy palette, tests/w12u_shapespy.h), so a
// run's screen pixel is the shadow's point plus (2, 3) and a key not
// cached draws nothing (with `draw` false) — the matrix, section and
// ground arguments only matter when a shadow is rendered and are not
// seen. The shadow's point is the screen point of the ground under the
// aircraft (TacticalClass::CoordsToClient by hand: cell (5, 5)'s centre
// (1408, 1408, 0) is (0, 165)) plus the locomotor's shadow point (5, 7)
// twice. Slot 324 (Draw_A_VXL) records its arguments; its matrix is
// compared with GetVoxelDefaultMatrix x the locomotor's draw matrix as the
// converted (separately verified) matrix code multiplies them. A level is
// 104 leptons and a bridge 416 (0x889EC8, 0x889EBC, checked); the rise of
// 416 at a height factor of 1/16 is 26.
// VERIFIES 0x4DB0D0
// VERIFIES 0x4144B0
#include "w12n_common.h"
#include "w12a_typerules.h"
#include "w12u_shapespy.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/matrix3d.h"
#include "graphics/matrix3dmath.h"
#include "graphics/motlib.h"
#include "graphics/voxelcachestruct.h"
#include "graphics/voxlib.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/indexclass.h"
#include "scenario/scenarioclass.h"
#include "super/lightningstorm.h"
#include "super/nukeflash.h"
#include "super/psydom.h"
#include "tactical/tacticalclass.h"

#include <cstdio>
#include <string>

using namespace W12n;

namespace {

World * world = nullptr;
ShapeSpy::Palette * remap = nullptr;
std::string order; // what was called, in order

Matrix3D Filled(float base)
{
	Matrix3D m;
	for (int r = 0; r < 3; ++r) {
		for (int c = 0; c < 4; ++c) {
			m.row[r][c] = base + static_cast<float>(r * 4 + c) * 0.25f;
		}
	}
	return m;
}

// One call of slot 324.
struct Vxl
{
	VoxelStruct const * Voxel;
	int Frame;
	int Key;
	IndexClass<VoxelCacheStruct *> * Cache;
	RectangleStruct Bounds;
	Point2D Where;
	Matrix3D Matrix;
	int Intensity;
	int Tint;
	int Unknown10;
};

// An aircraft whose visibility to the player, disguise and remap the test
// sets; slot 324 and slot 115 (SetHeight, which leaves Location alone
// here) record what they are asked.
struct Plane : FakeAircraft
{
	LightConvertClass * GetRemapColour() const override { return remap->Get(); }
	bool IsClearlyVisibleTo(HouseClass *) const override { return Visible; }
	ObjectTypeClass * GetDisguise(bool) const override { return Disguise; }
	void SetHeight(int height) override { order += "H" + std::to_string(height) + ";"; }
	void Draw_A_VXL(VoxelStruct const * voxel, int frame, int key, IndexClass<VoxelCacheStruct *> * cache,
		RectangleStruct const * bounds, Point2D const * location, Matrix3D const * matrix, int intensity, int tint,
		int unknown10) override
	{
		order += "V;";
		Drawn.push_back(Vxl{voxel, frame, key, cache, *bounds, *location, *matrix, intensity, tint, unknown10});
	}
	bool Visible = true;
	ObjectTypeClass * Disguise = nullptr;
	std::vector<Vxl> Drawn;
};

// A carried vehicle: its slot 69 records where it was drawn.
struct Cargo : FakeUnit
{
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override
	{
		order += "P;";
		DrawnAt = *location;
		DrawnIn = *bounds;
	}
	mutable Point2D DrawnAt{};
	mutable RectangleStruct DrawnIn{};
};

// A locomotor whose heading, points, shadow answer and matrices the test
// sets; the matrices may change the key they are given, and the shadow
// matrix notes whether its aircraft stood still then.
struct Legs : FakeLocomotion
{
	CoordStruct OPENYR_SYSTEM_CALL Head_To_Coord() override
	{
		++Headings;
		return Heading;
	}
	bool OPENYR_SYSTEM_CALL Is_To_Have_Shadow() override { return HasShadow; }
	Point2D OPENYR_SYSTEM_CALL Draw_Point() override { return DrawAt; }
	Point2D OPENYR_SYSTEM_CALL Shadow_Point() override { return ShadowAt; }
	Matrix3D OPENYR_SYSTEM_CALL Shadow_Matrix(VoxelIndexKey * key) override
	{
		order += "S;";
		ShadowKeyIn = key->Value;
		if (ShadowKeyOut != -2) {
			key->Value = ShadowKeyOut;
		}
		StillThen = Craft != nullptr && Craft->FrozenStill;
		return Filled(1.0f);
	}
	Matrix3D OPENYR_SYSTEM_CALL Draw_Matrix(VoxelIndexKey * key) override
	{
		order += "M;";
		BodyKeyIn = key->Value;
		if (BodyKeyOut != -2) {
			key->Value = BodyKeyOut;
		}
		return Filled(2.0f);
	}
	CoordStruct Heading{0, 0, 0};
	bool HasShadow = true;
	Point2D DrawAt{-4, 6};
	Point2D ShadowAt{5, 7};
	int ShadowKeyOut = -2; // -2: the key is left alone
	int BodyKeyOut = -2;
	int Headings = 0;
	int ShadowKeyIn = -99;
	int BodyKeyIn = -99;
	bool StillThen = true;
	Plane const * Craft = nullptr;
};

// The cached shadow picture: one pixel at (2, 3) (the line's bytes are
// not read by the recorder).
unsigned char line[4] = {3, 0, 1, 0};
VoxelCacheStruct picture{2, 3, 1, 1, line};

AircraftTypeClass * type = nullptr;  // the planes' type
AircraftTypeClass * other = nullptr; // a disguise
HouseClass * player = nullptr;
Point2D const at{30, 40};
RectangleStruct const bounds{0, 0, ShapeSpy::Spy::Width, ShapeSpy::Spy::Height};

bool SameRect(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

// The type's motion data: `frames` frames.
void Frames(AircraftTypeClass * of, unsigned frames)
{
	of->MainVoxel.HVA->FrameCount = frames;
}

AircraftTypeClass * VoxelType()
{
	AircraftTypeClass * const made = new AircraftTypeClass; // never deleted
	made->Voxel = true;
	made->MainVoxel.VXL = new VoxLib;  // never deleted
	made->MainVoxel.VXL->Initialized = false;
	made->MainVoxel.HVA = new MotLib;  // never deleted
	made->ShadowIndex = 3;
	return made;
}

bool OneShadowAt(ShapeSpy::Spy const & spy, int x, int y)
{
	std::vector<ShapeSpy::Drawn> const draws = spy.Draws();
	return draws.size() == 1 && draws[0].Pixel == Point2D{x, y} && draws[0].Convert == remap->Get()
		&& draws[0].Brightness == 1000 && draws[0].Tint == 0;
}

// A plane at the centre of cell (5, 5), 300 over the ground, motion stage
// 12 (frame 2 of 5), on its locomotor.
Plane * Craft(Legs *& legs)
{
	Plane * const plane = new Plane; // never deleted
	plane->Type = type;
	plane->Owner = player;
	plane->Location = Centre(5, 5, 300);
	plane->Height = 300;
	plane->WalkedFramesSoFar = 12;
	plane->FrozenStill = true;
	legs = new Legs;
	legs->AddRef();
	legs->Craft = plane;
	plane->Locomotor = legs;
	return plane;
}

void TestShadow(ShapeSpy::Spy & spy)
{
	Legs * legs = nullptr;
	Plane * const plane = Craft(legs);
	IndexClass<VoxelCacheStruct *> cache;
	cache.Add_Index(7, &picture);
	Matrix3D const matrix = Filled(3.0f);
	Point2D const where{100, 200};

	// The cached picture at `where` + (5, 7) + (2, 3).
	spy.Clear();
	plane->FootClass::DrawLocomotorShadow(&type->MainVoxel, 0, 7, &cache, &bounds, &where, &matrix, true, nullptr,
		Point2D{0, 0});
	Check("shadow: at the locomotor's shadow point", OneShadowAt(spy, 107, 210));
	legs->ShadowAt = Point2D{-20, 1};
	spy.Clear();
	plane->FootClass::DrawLocomotorShadow(&type->MainVoxel, 0, 7, &cache, &bounds, &where, &matrix, true, nullptr,
		Point2D{0, 0});
	Check("shadow: another shadow point", OneShadowAt(spy, 82, 204));
	legs->ShadowAt = Point2D{5, 7};
	// A key not cached with `draw` false: DrawVoxelShadow draws nothing.
	spy.Clear();
	plane->FootClass::DrawLocomotorShadow(&type->MainVoxel, 0, 8, &cache, &bounds, &where, &matrix, false, nullptr,
		Point2D{0, 0});
	Check("shadow: the key and `draw` handed on", spy.Count() == 0);
	// No shadow by the locomotor's word, or no locomotor: nothing.
	legs->HasShadow = false;
	spy.Clear();
	plane->FootClass::DrawLocomotorShadow(&type->MainVoxel, 0, 7, &cache, &bounds, &where, &matrix, true, nullptr,
		Point2D{0, 0});
	Check("shadow: the locomotor says no shadow", spy.Count() == 0);
	legs->HasShadow = true;
	plane->Locomotor = nullptr;
	spy.Clear();
	plane->FootClass::DrawLocomotorShadow(&type->MainVoxel, 0, 7, &cache, &bounds, &where, &matrix, true, nullptr,
		Point2D{0, 0});
	Check("shadow: no locomotor", spy.Count() == 0);
	plane->Locomotor = legs;
	Check("shadow: the locomotor reference released", legs->RefCount == 1);
	plane->Locomotor = nullptr;
	legs->Release();
}

void Draw(ShapeSpy::Spy & spy, Plane & plane)
{
	spy.Clear();
	order.clear();
	plane.Drawn.clear();
	TacticalClass::Instance->SelectableCount = 0;
	plane.AircraftClass::DrawIt(&at, &bounds);
}

bool Selectable(Plane const & plane, int x, int y)
{
	TacticalSelectableStruct const & entry = TacticalClass::TacticalSelectables[0];
	return TacticalClass::Instance->SelectableCount == 1 && entry.Object == &plane && entry.X == x && entry.Y == y;
}

// The body drawn once at (26, 46) (`at` + (-4, 6)) in `frame` under `key`
// at `brightness`, untinted, with the default matrix x the draw matrix.
bool Body(Plane const & plane, int frame, int key, int brightness)
{
	if (plane.Drawn.size() != 1) {
		return false;
	}
	Vxl const & d = plane.Drawn[0];
	Matrix3D camera;
	Matrix3D product;
	Matrix3D const drawn = Filled(2.0f);
	Matrix3D_MatrixMultiply(&product, GetVoxelDefaultMatrix(&camera), &drawn);
	return d.Voxel == &type->MainVoxel && d.Frame == frame && d.Key == key && d.Cache == &type->VoxelMainCache
		&& SameRect(d.Bounds, bounds) && d.Where == Point2D{26, 46} && SameMatrix(d.Matrix, product)
		&& d.Intensity == brightness && d.Tint == 0 && d.Unknown10 == 0;
}

void TestDraw(ShapeSpy::Spy & spy)
{
	world->Reset();
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world->At(x, y).Intensity_Normal = 300;
		}
	}
	Legs * legs = nullptr;
	Plane * const plane = Craft(legs);
	Frames(type, 5);
	type->VoxelShadowCache.Add_Index(2, &picture);
	type->VoxelShadowCache.Add_Index(9, &picture);
	type->VoxelShadowCache.Add_Index(5, &picture);

	// 300 high on open ground: put on the ground for the shadow (key 2,
	// frame 12 % 5) and back to 300; the shadow at (0, 165) + 2 x (5, 7) +
	// (2, 3); not standing still then, standing still again after;
	// selectable at the point; the body in frame 2 under key 2 at 300 +
	// 30 + 300 / 208 x 3.
	Draw(spy, *plane);
	Check("draw: the calls in order", order == "H0;S;H300;M;V;");
	Check("draw: the shadow on the ground's point", OneShadowAt(spy, 12, 182));
	Check("draw: the shadow key", legs->ShadowKeyIn == 2);
	Check("draw: not standing still for the shadow, still again after", !legs->StillThen && plane->FrozenStill);
	Check("draw: selectable at the point", Selectable(*plane, 26, 46));
	Check("draw: the body", legs->BodyKeyIn == 2 && Body(*plane, 2, 2, 333));
	plane->FrozenStill = false;
	Draw(spy, *plane);
	Check("draw: not standing still stays so", !plane->FrozenStill);
	plane->FrozenStill = true;

	// The keys the matrices hand back are the ones used.
	legs->ShadowKeyOut = 9;
	legs->BodyKeyOut = -1;
	Draw(spy, *plane);
	Check("draw: the shadow matrix's key", OneShadowAt(spy, 12, 182));
	Check("draw: the draw matrix's key", Body(*plane, 2, -1, 333));
	legs->ShadowKeyOut = -2;
	legs->BodyKeyOut = -2;

	// The key is the motion frame's low five bits: frame 37 of 40 is key 5.
	Frames(type, 40);
	plane->WalkedFramesSoFar = 37;
	Draw(spy, *plane);
	Check("draw: frame 37, key 5", legs->ShadowKeyIn == 5 && Body(*plane, 37, 5, 333) && spy.Count() == 1);
	Frames(type, 5);
	plane->WalkedFramesSoFar = 12;

	// The type the player sees: a disguise's frame count (3: 12 % 3 = 0).
	// FIX AircraftDrawNoDisguise: without a disguise the own type's; FIX
	// AircraftDrawNoMotion: without motion frames frame 0 (the executable
	// reads through null and divides by zero).
	type->VoxelShadowCache.Add_Index(0, &picture);
	plane->Visible = false;
	plane->Disguise = other;
	Frames(other, 3);
	Draw(spy, *plane);
	Check("draw: the disguise's motion frames", Body(*plane, 0, 0, 333));
	plane->Disguise = nullptr;
	if constexpr (Fixes::Enabled) {
		Draw(spy, *plane);
		Check("draw: no disguise: the own type's", Body(*plane, 2, 2, 333));
	}
	plane->Visible = true;
	if constexpr (Fixes::Enabled) {
		Frames(type, 0);
		Draw(spy, *plane);
		Check("draw: no motion frames: frame 0", Body(*plane, 0, 0, 333));
		Frames(type, 5);
	}

	// The ambient level: the ion storm's (5), not the dominator's.
	LightningStorm::Active = true;
	Draw(spy, *plane);
	Check("draw: storm light", Body(*plane, 2, 2, 335));
	LightningStorm::Active = false;
	PsyDom::Status = 1;
	Draw(spy, *plane);
	Check("draw: the dominator does not light aircraft", Body(*plane, 2, 2, 333));
	// Library Delta 4 (Phobos 0.4): the dominator's (6) and the nuclear
	// flash's while it fades in (7); the storm's still first.
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	Draw(spy, *plane);
	Check("delta4 draw: the dominator lights aircraft", Body(*plane, 2, 2, 336));
	LightningStorm::Active = true;
	Draw(spy, *plane);
	Check("delta4 draw: the storm first", Body(*plane, 2, 2, 335));
	LightningStorm::Active = false;
	PsyDom::Status = 0;
	NukeFlash::Status = 1;
	Draw(spy, *plane);
	Check("delta4 draw: the nuclear flash lights aircraft", Body(*plane, 2, 2, 337));
	NukeFlash::Status = 2;
	Draw(spy, *plane);
	Check("delta4 draw: not as it fades out", Body(*plane, 2, 2, 333));
	NukeFlash::Status = 0;
	Library::Clear();
	NukeFlash::Status = 1;
	Draw(spy, *plane);
	Check("draw: the nuclear flash does not light aircraft", Body(*plane, 2, 2, 333));
	NukeFlash::Status = 0;
	PsyDom::Status = 0;
	// Library Delta 4: AircraftLevelLightMultiplier=200% doubles the
	// height's share (3, 6); 0.5 halves it (1, toward zero).
	{
		CCINIClass rules;
		rules.WriteString("AudioVisual", "AircraftLevelLightMultiplier", "200%");
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		Library::Delta4::Read_Looks_Rules(&rules);
		Draw(spy, *plane);
		Check("delta4 AircraftLevelLightMultiplier=200%: twice the share", Body(*plane, 2, 2, 336));
		rules.WriteString("AudioVisual", "AircraftLevelLightMultiplier", "0.5");
		Library::Delta4::Read_Looks_Rules(&rules);
		Draw(spy, *plane);
		Check("delta4 AircraftLevelLightMultiplier=0.5: half, toward zero", Body(*plane, 2, 2, 331));
		Library::Clear();
		Draw(spy, *plane);
		Check("out of the series: gamemd's share", Body(*plane, 2, 2, 333));
	}

	// Berzerk and under the Iron Curtain: gamemd draws an aircraft
	// untinted at its own light; Library Delta 4 (Phobos 0.4) as a voxel
	// vehicle: the effect's light, IronCurtainColor and BerserkColor.
	{
		int const savedMode = Drawing::ColorMode;
		Drawing::ColorMode = 0;
		RulesClass & rules = *RulesClass::Instance;
		ColorStruct const savedColour = rules.ColorAdd[3];
		rules.ColorAdd[3] = ColorStruct{1, 1, 2}; // 0x402 in mode 0
		rules.BerserkColor = 3;
		rules.IronCurtainColor = 3;
		plane->Berzerk = true;
		plane->IronCurtainTimer.Start(100);
		Draw(spy, *plane);
		Check("draw: berzerk, iron curtained: untinted", Body(*plane, 2, 2, 333));
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		Draw(spy, *plane);
		Check("delta4 draw: berzerk, iron curtained: the effect's light, tinted", plane->Drawn.size() == 1
			&& plane->Drawn[0].Intensity == plane->GetEffectTintIntensity(333) && plane->Drawn[0].Tint == 0x402);
		Library::Clear();
		plane->Berzerk = false;
		plane->IronCurtainTimer.Start(0);
		rules.BerserkColor = 0;
		rules.IronCurtainColor = 0;
		rules.ColorAdd[3] = savedColour;
		Drawing::ColorMode = savedMode;
	}

	// Over a bridge head whose west neighbour is a head: at 500 (not
	// below 416) the shadow is made at a bridge's height, 26 higher.
	CellClass & cell = world->At(5, 5);
	cell.Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	world->At(4, 5).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	plane->Height = 500;
	Draw(spy, *plane);
	Check("draw: over a bridge head", order == "H416;S;H500;M;V;" && OneShadowAt(spy, 12, 156));
	plane->Height = 415;
	Draw(spy, *plane);
	Check("draw: lower than a bridge", order == "H0;S;H415;M;V;" && OneShadowAt(spy, 12, 182));
	// On a bridge any height not below the ground counts.
	plane->OnBridge = true;
	plane->Height = 0;
	Draw(spy, *plane);
	Check("draw: on a bridge", order == "H416;S;H0;M;V;" && OneShadowAt(spy, 12, 156));
	plane->Height = -1;
	Draw(spy, *plane);
	Check("draw: on a bridge, below the ground", order == "H0;S;H-1;M;V;");
	plane->Height = 500;
	plane->OnBridge = false;
	// The neighbour along the bridge: north with BridgeDir.
	cell.Flags |= static_cast<unsigned>(CellFlag::BridgeDir);
	Draw(spy, *plane);
	Check("draw: BridgeDir, north no head", order == "H0;S;H500;M;V;");
	world->At(5, 4).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	Draw(spy, *plane);
	Check("draw: BridgeDir, north a head", order == "H416;S;H500;M;V;");
	cell.Flags = 0;
	world->At(4, 5).Flags = 0;
	world->At(5, 4).Flags = 0;
	plane->Height = 300;

	// Sinking: no shadow drawn, the rest as before.
	plane->IsSinking = true;
	Draw(spy, *plane);
	Check("draw: sinking: no shadow", spy.Count() == 0 && order == "H0;S;H300;M;V;" && Body(*plane, 2, 2, 333));
	plane->IsSinking = false;

	// A Carryall's cargo is drawn first, at the point.
	Cargo * const cargo = new Cargo; // never deleted
	plane->Passengers.FirstPassenger = cargo;
	Draw(spy, *plane);
	Check("draw: no Carryall: the cargo is not drawn", order == "H0;S;H300;M;V;");
	type->Carryall = true;
	Draw(spy, *plane);
	Check("draw: a Carryall's cargo first", order == "P;H0;S;H300;M;V;" && cargo->DrawnAt == Point2D{26, 46}
		&& SameRect(cargo->DrawnIn, bounds));
	type->Carryall = false;
	plane->Passengers.FirstPassenger = nullptr;

	// Not a voxel type, or no body: nothing but the cargo.
	type->Voxel = false;
	Draw(spy, *plane);
	Check("draw: not a voxel type", order.empty() && spy.Count() == 0 && TacticalClass::Instance->SelectableCount == 0);
	type->Voxel = true;
	VoxLib * const body = type->MainVoxel.VXL;
	type->MainVoxel.VXL = nullptr;
	Draw(spy, *plane);
	Check("draw: no voxel body", order.empty() && plane->Drawn.empty());
	type->MainVoxel.VXL = body;

	// Fog of war with a window, outside Armageddon mode: the heading is
	// asked (MapClass::IsLocationFogged answers false: drawn all the same).
	int headings = legs->Headings;
	world->Scenario.SpecialFlags |= static_cast<unsigned>(ScenarioFlag::FogOfWar);
	Draw(spy, *plane);
	Check("draw: under fog without a window: no heading asked", legs->Headings == headings);
	static int window = 0;
	Game::hWnd = &window;
	Draw(spy, *plane);
	Check("draw: under fog: the heading asked, drawn", legs->Headings == headings + 1 && plane->Drawn.size() == 1);
	Unsorted::ArmageddonMode = true;
	Draw(spy, *plane);
	Check("draw: Armageddon mode: no heading asked", legs->Headings == headings + 1);
	Unsorted::ArmageddonMode = false;
	world->Scenario.SpecialFlags &= ~static_cast<unsigned>(ScenarioFlag::FogOfWar);
	Draw(spy, *plane);
	Check("draw: no fog of war: no heading asked", legs->Headings == headings + 1);
	Game::hWnd = nullptr;

	// FIX AircraftDrawNoLocomotor: without a locomotor nothing at all (the
	// executable raises E_POINTER).
	if constexpr (Fixes::Enabled) {
		plane->Locomotor = nullptr;
		Draw(spy, *plane);
		Check("draw: no locomotor", order.empty() && spy.Count() == 0 && TacticalClass::Instance->SelectableCount == 0);
		plane->Locomotor = legs;
	}
	Check("draw: the locomotor reference released", legs->RefCount == 1);
	plane->Locomotor = nullptr;
	legs->Release();
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft types die announcing themselves to the rules
	world = new World;
	static ShapeSpy::Spy spy;
	static ShapeSpy::Palette palette;
	remap = &palette;
	TacticalClass::HeightToPixelFactor = 1.0 / 16.0;
	Check("a level's and a bridge's heights", InitialValues::g_889ec8 == 104 && InitialValues::g_889ebc == 416);

	player = new HouseClass; // never deleted
	HouseClass::CurrentPlayer = player;
	type = VoxelType();
	other = VoxelType();
	world->Rules.ExtraAircraftLight = 30;
	world->Scenario.NormalLighting.Level = 3;
	world->Scenario.IonLighting.Level = 5;
	world->Scenario.DominatorLighting.Level = 6;
	world->Scenario.NukeLighting.Level = 7;
	LightningStorm::Active = false;
	PsyDom::Status = 0;
	Unsorted::ArmageddonMode = false;
	Game::hWnd = nullptr;

	TestShadow(spy);
	TestDraw(spy);

	HouseClass::CurrentPlayer = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
