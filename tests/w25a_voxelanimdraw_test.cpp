// A voxel debris piece's drawing, VoxelAnimClass::DrawIt (wave 25a), on the
// wave 10a world: first the shadow, the body's outline turned by the
// tumble's matrix, flattened and seen through the voxel view, blitted at
// the ground under the piece (on a bridge head's deck when the piece is a
// bridge's height up) through UNITx_PAL with flags 0x2001, depth -4 less
// the shadow height's rise, full brightness; then the body, lit and seen
// through the view times the tumble's matrix, blitted at `location`
// through the owner's colour scheme's light (the cell's Intensity_Normal,
// read signed, as the brightness), else GRFTXT_TIBERIUM_PAL for an
// IsTiberium type (the same brightness), else UNITx_PAL at 1000; flags
// 0x2800, 0x2804 for a Translucent type; depth -2 less the height's rise.
// Nothing for an invisible piece or a type without a voxel body; fog of
// war asked (nothing is fogged: MapClass::IsLocationFogged answers false).
//
// Expected values by hand from the disassembly. The queued shadow and
// section and the drawn areas are compared with what the converted voxel
// library (separately verified, tests/w14u_voxeldraw_test.cpp) gives for
// the matrices worked out by hand: the tumble a half turn about Z (the
// quaternion (0, 0, 1, 0): X and Y negated), the view twice the size moved
// by (5, -3, 1), so the body's matrix is ((-2, 0, 0, 5), (0, -2, 0, -3),
// (0, 0, 2, 1)). The blits are read back with the shape spy
// (tests/w12u_shapespy.h), as in tests/w20u_voxelshadow_test.cpp. The rise
// of a height (TacticalClass::AdjustForZ) uses a factor of 0.5 here:
// height / 2 + 0.5, truncated. The screen points of the ground are the
// converted TacticalClass::CoordsToClient's (separately verified).
// VERIFIES 0x749B70
#include "w12n_common.h"
#include "w12u_shapespy.h"
#include "w14l_voxelbody.h"

#include "cell/cellclass.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "file/filesystem.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/matrix3dmath.h"
#include "graphics/quaternion.h"
#include "graphics/voxeldraw.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "terrain/terrainclass.h"
#include "voxelanim/voxelanimclass.h"
#include "voxelanim/voxelanimtypeclass.h"

#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

bool Same(Vector3D<float> const & a, Vector3D<float> const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

Matrix3D Identity()
{
	Matrix3D m;
	Matrix3D_MakeIdentity(&m);
	return m;
}

bool SameShadow(VoxelDraw::ShadowEntry const & a, VoxelDraw::ShadowEntry const & b)
{
	for (int c = 0; c < 4; ++c) {
		if (!Same(a.Corners[c], b.Corners[c])) {
			return false;
		}
	}
	return a.Voxel == b.Voxel && a.HeaderIndex == b.HeaderIndex && a.TailerOffset == b.TailerOffset
		&& a.Ground == b.Ground;
}

bool SameSection(VoxelDraw::SectionEntry const & a, VoxelDraw::SectionEntry const & b)
{
	for (int c = 0; c < 8; ++c) {
		if (!Same(a.Corners[c], b.Corners[c])) {
			return false;
		}
	}
	return a.Voxel == b.Voxel && a.HeaderIndex == b.HeaderIndex && a.TailerOffset == b.TailerOffset
		&& Same(a.Min, b.Min) && Same(a.Max, b.Max);
}

// What the voxel library queues and draws for the shadow and the body.
struct Model
{
	VoxelDraw::ShadowEntry Shadow;
	RectangleStruct ShadowRect;
	Point2D ShadowOffset;
	VoxelDraw::SectionEntry Section;
	RectangleStruct BodyRect;
	Point2D BodyOffset;
};

Model Expect(W14l::VoxelBody & body, Matrix3D const & view, Matrix3D const & tumble, Matrix3D const & viewed,
	Vector3D<float> const & shift)
{
	Model model;
	VoxelDraw::Begin();
	VoxelDraw::AddShadow(&body.lib, 0, 0, &view, &tumble, &shift, nullptr, 0, 0);
	model.Shadow = VoxelDraw::Shadows[0];
	VoxelDraw::DrawInto(&model.ShadowRect, &model.ShadowOffset.X, &model.ShadowOffset.Y);
	VoxelDraw::Begin();
	VoxelDraw::AddSection(&body.lib, 0, 0, &viewed);
	model.Section = VoxelDraw::Sections[0];
	VoxelDraw::DrawInto(&model.BodyRect, &model.BodyOffset.X, &model.BodyOffset.Y);
	return model;
}

Point2D Client(CoordStruct const & coords)
{
	Point2D point;
	TacticalClass::Instance->CoordsToClient(&coords, &point);
	return point;
}

// The two blits as the spy read them back: the shadow's rows, then the
// body's.
struct Blits
{
	std::vector<ShapeSpy::Drawn> Shadow;
	std::vector<ShapeSpy::Drawn> Body;
	bool Split = false; // the run count is the two areas' rows
};

Blits Read(ShapeSpy::Spy const & spy, Model const & model, Point2D origin = Point2D{0, 0})
{
	std::vector<ShapeSpy::Drawn> const draws = spy.Draws(origin);
	Blits blits;
	std::size_t const shadowRows = static_cast<std::size_t>(model.ShadowRect.Height);
	std::size_t const bodyRows = static_cast<std::size_t>(model.BodyRect.Height);
	blits.Split = draws.size() == shadowRows + bodyRows;
	if (blits.Split) {
		blits.Shadow.assign(draws.begin(), draws.begin() + static_cast<std::ptrdiff_t>(shadowRows));
		blits.Body.assign(draws.begin() + static_cast<std::ptrdiff_t>(shadowRows), draws.end());
	}
	return blits;
}

void TestDraw()
{
	world->Reset();
	Matrix3D const savedTransform = Drawing::VoxelTransformMatrix;
	Vector3D<float> const savedShift = VoxelDraw::ShadowShift;
	ConvertClass * const savedUnits = FileSystem::UNITx_PAL;
	ConvertClass * const savedTiberium = TerrainClass::TiberiumPalette;
	double const savedFactor = TacticalClass::HeightToPixelFactor;
	TacticalClass::HeightToPixelFactor = 0.5;
	{
		ShapeSpy::Spy spy;
		ShapeSpy::Palette units;
		ShapeSpy::Palette tiberium;
		ShapeSpy::Palette owners;
		FileSystem::UNITx_PAL = units.Get();
		TerrainClass::TiberiumPalette = tiberium.Get();
		ColorScheme * const scheme = new ColorScheme; // stays in Array, never freed
		scheme->LightConvert = owners.Get();
		HouseClass & house = *new HouseClass; // never freed
		house.ColorSchemeIndex = ColorScheme::Array.Count - 1;

		W14l::VoxelBody body;
		// The view: twice the size, moved by (5, -3, 1). The shadow's
		// shift: 1.5 along X.
		Matrix3D view = Identity();
		view.row[0][0] = 2.0f;
		view.row[1][1] = 2.0f;
		view.row[2][2] = 2.0f;
		view.row[0][3] = 5.0f;
		view.row[1][3] = -3.0f;
		view.row[2][3] = 1.0f;
		Drawing::VoxelTransformMatrix = view;
		Vector3D<float> const shift{1.5f, 0.0f, 0.0f};
		VoxelDraw::ShadowShift = shift;
		// The tumble: a half turn about Z.
		Matrix3D tumble = Identity();
		tumble.row[0][0] = -1.0f;
		tumble.row[1][1] = -1.0f;
		// The body's: the view times the tumble.
		Matrix3D viewed = Identity();
		viewed.row[0][0] = -2.0f;
		viewed.row[1][1] = -2.0f;
		viewed.row[2][2] = 2.0f;
		viewed.row[0][3] = 5.0f;
		viewed.row[1][3] = -3.0f;
		viewed.row[2][3] = 1.0f;
		Model const model = Expect(body, view, tumble, viewed, shift);
		Check("model: a shadow and a body drawn", model.ShadowRect.Height > 0 && model.ShadowRect.Width > 0
			&& model.BodyRect.Height > 0 && model.BodyRect.Width > 0);
		// The plain view (the identity tumble) gives another section: the
		// tumble shows.
		Model const unturned = Expect(body, view, Identity(), view, shift);
		Check("model: the tumble shows", !SameSection(unturned.Section, model.Section));

		VoxelAnimTypeClass & type = *new VoxelAnimTypeClass; // never freed (types register themselves)
		type.MainVoxel = body.Get();
		type.VoxelIndex = 0;
		VoxelAnimClass piece;
		piece.Type = &type;
		piece.OwnerHouse = &house;
		piece.Bounce.CurrentAngle = Quaternion(0.0f, 0.0f, 1.0f, 0.0f);
		piece.Location = Centre(5, 5, 300);
		CellClass & cell = world->At(5, 5);
		cell.Intensity_Normal = 0xFE0C; // -500 read signed
		Point2D const where{400, 300};
		RectangleStruct const bounds{0, 0, ShapeSpy::Spy::Width, ShapeSpy::Spy::Height};

		// 300 up over flat ground: the shadow at the ground's point
		// (depth -4 - AdjustForZ(0) = -4), the body at `where` (depth -2 -
		// AdjustForZ(300) = -152).
		Point2D const ground = Client(Centre(5, 5, 0));
		spy.Clear();
		piece.DrawIt(&where, &bounds);
		Check("drawn: the shadow queued by the tumble, the view and the shift",
			SameShadow(VoxelDraw::Shadows[0], model.Shadow));
		Check("drawn: one section, by the view times the tumble", VoxelDraw::SectionCount == 1
			&& SameSection(VoxelDraw::Sections[0], model.Section));
		Blits blits = Read(spy, model);
		Check("drawn: a run a row of the shadow, then of the body", blits.Split);
		if (blits.Split) {
			ShapeSpy::Drawn const & s = blits.Shadow[0];
			Check("shadow: onto DSurface::Temp through UNITx_PAL", s.Target == &spy.Screen && s.Convert == units.Get());
			Check("shadow: at the ground's point moved by the offset", s.Pixel.X == ground.X + model.ShadowOffset.X
				&& s.Pixel.Y == ground.Y + model.ShadowOffset.Y && s.Length == model.ShadowRect.Width);
			CheckIs("shadow: the plain entry for 0x2001", s.Entry, units.EntryFor(0x2001));
			CheckIs("shadow: brightness 1000", s.Brightness, 1000);
			CheckIs("shadow: depth -4", s.Depth, ShapeSpy::Spy::DepthAt(s.Pixel.Y, -4, 0));
			Check("shadow: no remap", s.Remap == nullptr);
			ShapeSpy::Drawn const & b = blits.Body[0];
			Check("body: through the owner's scheme's light", b.Target == &spy.Screen && b.Convert == owners.Get());
			Check("body: at `location` moved by the offset", b.Pixel.X == where.X + model.BodyOffset.X
				&& b.Pixel.Y == where.Y + model.BodyOffset.Y && b.Length == model.BodyRect.Width);
			CheckIs("body: the plain entry for 0x2800", b.Entry, owners.EntryFor(0x2800));
			CheckIs("body: the cell's Intensity_Normal, signed", b.Brightness, -500);
			CheckIs("body: depth -2 - AdjustForZ(300)", b.Depth, ShapeSpy::Spy::DepthAt(b.Pixel.Y, -152, 0));
		}

		// `location` moved: the body follows, the shadow stays.
		Point2D const moved{where.X + 7, where.Y + 3};
		spy.Clear();
		piece.DrawIt(&moved, &bounds);
		Blits const shifted = Read(spy, model);
		Check("moved: the body follows, the shadow stays", shifted.Split && blits.Split
			&& shifted.Body[0].Pixel.X == blits.Body[0].Pixel.X + 7 && shifted.Body[0].Pixel.Y == blits.Body[0].Pixel.Y + 3
			&& shifted.Shadow[0].Pixel.X == blits.Shadow[0].Pixel.X && shifted.Shadow[0].Pixel.Y == blits.Shadow[0].Pixel.Y);

		// The bounds: both blits are relative to their corner.
		RectangleStruct const inner{10, 20, ShapeSpy::Spy::Width - 10, ShapeSpy::Spy::Height - 20};
		spy.Clear();
		piece.DrawIt(&where, &inner);
		Blits const clipped = Read(spy, model);
		Check("bounds: both blits moved by the corner", clipped.Split && blits.Split
			&& clipped.Shadow[0].Pixel.X == blits.Shadow[0].Pixel.X + 10
			&& clipped.Shadow[0].Pixel.Y == blits.Shadow[0].Pixel.Y + 20
			&& clipped.Body[0].Pixel.X == blits.Body[0].Pixel.X + 10 && clipped.Body[0].Pixel.Y == blits.Body[0].Pixel.Y + 20);

		// Somewhere else: the shadow under it.
		piece.Location = Centre(6, 5, 300);
		Point2D const further = Client(Centre(6, 5, 0));
		world->At(6, 5).Intensity_Normal = 700;
		spy.Clear();
		piece.DrawIt(&where, &bounds);
		blits = Read(spy, model);
		Check("elsewhere: the shadow under it, that cell's brightness", blits.Split
			&& blits.Shadow[0].Pixel.X == further.X + model.ShadowOffset.X
			&& blits.Shadow[0].Pixel.Y == further.Y + model.ShadowOffset.Y && blits.Body[0].Brightness == 700
			&& (further.X != ground.X || further.Y != ground.Y));
		piece.Location = Centre(5, 5, 300);

		// Raised ground (level 2, 208 up): the shadow there, depth -4 -
		// AdjustForZ(208) = -108; the body's depth by its own height.
		cell.Level = 2;
		int const raised = MapClass::Instance.GetZPos(Centre(5, 5, 0));
		CheckIs("raised: the ground 208 up", raised, 208);
		Point2D const high = Client(Centre(5, 5, raised));
		spy.Clear();
		piece.DrawIt(&where, &bounds);
		blits = Read(spy, model);
		Check("raised: the shadow on the raised ground", blits.Split
			&& blits.Shadow[0].Pixel.X == high.X + model.ShadowOffset.X
			&& blits.Shadow[0].Pixel.Y == high.Y + model.ShadowOffset.Y
			&& blits.Shadow[0].Depth == ShapeSpy::Spy::DepthAt(blits.Shadow[0].Pixel.Y, -108, 0)
			&& blits.Body[0].Depth == ShapeSpy::Spy::DepthAt(blits.Body[0].Pixel.Y, -152, 0));
		cell.Level = 0;

		// A bridge head with the piece at least a bridge's height up: the
		// shadow's point one lepton above the deck, its depth the deck's.
		// (Cell (9, 9): the deck's point stays on the screen.)
		int const bridge = InitialValues::g_b1d1bc;
		Check("bridge: a deck height", bridge > 0 && bridge < 1000);
		CellClass & head = world->At(9, 9);
		head.Flags |= static_cast<unsigned>(CellFlag::BridgeHead);
		piece.Location = Centre(9, 9, bridge);
		Point2D const deck = Client(Centre(9, 9, bridge + 1));
		Point2D const below = Client(Centre(9, 9, 0));
		Check("bridge: the deck's point on the screen", deck.Y + model.ShadowOffset.Y >= 0 && deck.Y != below.Y);
		int const deckDepth = -4 - TacticalClass::AdjustForZ(bridge);
		spy.Clear();
		piece.DrawIt(&where, &bounds);
		blits = Read(spy, model);
		Check("bridge: the shadow on the deck", blits.Split && blits.Shadow[0].Pixel.X == deck.X + model.ShadowOffset.X
			&& blits.Shadow[0].Pixel.Y == deck.Y + model.ShadowOffset.Y);
		Check("bridge: the deck's depth", blits.Split
			&& blits.Shadow[0].Depth == ShapeSpy::Spy::DepthAt(blits.Shadow[0].Pixel.Y, deckDepth, 0));
		// One lepton below the deck: the shadow on the ground.
		piece.Location = Centre(9, 9, bridge - 1);
		spy.Clear();
		piece.DrawIt(&where, &bounds);
		blits = Read(spy, model);
		Check("bridge, under the deck: the shadow on the ground", blits.Split
			&& blits.Shadow[0].Pixel.X == below.X + model.ShadowOffset.X
			&& blits.Shadow[0].Pixel.Y == below.Y + model.ShadowOffset.Y
			&& blits.Shadow[0].Depth == ShapeSpy::Spy::DepthAt(blits.Shadow[0].Pixel.Y, -4, 0));
		// Without the flag the deck height does not count.
		head.Flags = 0;
		piece.Location = Centre(9, 9, bridge);
		spy.Clear();
		piece.DrawIt(&where, &bounds);
		blits = Read(spy, model);
		Check("no bridge head: the shadow on the ground", blits.Split
			&& blits.Shadow[0].Pixel.Y == below.Y + model.ShadowOffset.Y);
		piece.Location = Centre(5, 5, 300);

		// Translucent: 0x2804.
		type.Translucent = true;
		spy.Clear();
		piece.DrawIt(&where, &bounds);
		blits = Read(spy, model);
		Check("translucent: the plain entry for 0x2804", blits.Split && blits.Body[0].Entry == owners.EntryFor(0x2804)
			&& blits.Shadow[0].Entry == units.EntryFor(0x2001));
		type.Translucent = false;
		Check("flags: 0x2800 and 0x2804 pick different entries", owners.EntryFor(0x2800) != owners.EntryFor(0x2804));

		// No owner: an IsTiberium type through GRFTXT_TIBERIUM_PAL at the
		// cell's brightness, any other through UNITx_PAL at 1000.
		piece.OwnerHouse = nullptr;
		type.IsTiberium = true;
		spy.Clear();
		piece.DrawIt(&where, &bounds);
		blits = Read(spy, model);
		Check("no owner, IsTiberium: the tiberium palette, the cell's brightness", blits.Split
			&& blits.Body[0].Convert == tiberium.Get() && blits.Body[0].Brightness == -500
			&& blits.Body[0].Entry == tiberium.EntryFor(0x2800));
		type.IsTiberium = false;
		spy.Clear();
		piece.DrawIt(&where, &bounds);
		blits = Read(spy, model);
		Check("no owner: UNITx_PAL at 1000", blits.Split && blits.Body[0].Convert == units.Get()
			&& blits.Body[0].Brightness == 1000 && blits.Body[0].Entry == units.EntryFor(0x2800));
		// The owner first, IsTiberium or not.
		piece.OwnerHouse = &house;
		type.IsTiberium = true;
		spy.Clear();
		piece.DrawIt(&where, &bounds);
		blits = Read(spy, model);
		Check("an owner before IsTiberium", blits.Split && blits.Body[0].Convert == owners.Get());
		type.IsTiberium = false;

		// Fog of war: asked, nothing is fogged; drawn all the same.
		unsigned const savedFlags = world->Scenario.SpecialFlags;
		world->Scenario.SpecialFlags |= static_cast<unsigned>(ScenarioFlag::FogOfWar);
		spy.Clear();
		piece.DrawIt(&where, &bounds);
		world->Scenario.SpecialFlags = savedFlags;
		Check("fog of war: drawn", Read(spy, model).Split);

		// Invisible, or a type without a voxel body: nothing queued or
		// drawn.
		auto nothing = [&](char const * what) {
			VoxelDraw::SectionCount = 42;
			VoxelDraw::ShadowCount = 42;
			spy.Clear();
			piece.DrawIt(&where, &bounds);
			Check(what, VoxelDraw::SectionCount == 42 && VoxelDraw::ShadowCount == 42 && spy.Count() == 0);
		};
		piece.Invisible = true;
		nothing("invisible: nothing");
		piece.Invisible = false;
		type.MainVoxel = VoxelStruct{};
		nothing("no voxel body: nothing");
		VoxelDraw::SectionCount = 0;
		VoxelDraw::ShadowCount = 0;

		cell.Intensity_Normal = 0;
		world->At(6, 5).Intensity_Normal = 0;
		scheme->LightConvert = nullptr;
		piece.Type = nullptr;
	}
	FileSystem::UNITx_PAL = savedUnits;
	TerrainClass::TiberiumPalette = savedTiberium;
	TacticalClass::HeightToPixelFactor = savedFactor;
	VoxelDraw::ShadowShift = savedShift;
	Drawing::VoxelTransformMatrix = savedTransform;
}

} // namespace

int main()
{
	static World theWorld;
	world = &theWorld;
	TestDraw();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
