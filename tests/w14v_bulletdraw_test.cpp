// VERIFIES 0x468090
// A projectile's drawing, BulletClass::DrawIt (wave 14a, vehicle range), on
// the wave 10a world: nothing for an Inviso type, one waiting for its
// follow-up animation or one without an image; a voxel body turned to its
// velocity's facings and drawn by DrawVoxel (0x46B0C0, converted in wave
// 14b: the section it queues and the blit are read back); a shape with its
// shadow, through the palette its type picks.
//
// Expected values by hand from the disassembly. CC_Draw_Shape (0x4AED70)
// is converted and draws for real: the spy screen, palettes and sprite of
// tests/w12u_shapespy.h read back what it drew (as in w11u_particle_test).
// The rise of a height on the screen (TacticalClass::AdjustForZ) uses a
// factor of 0.5 here: height / 2 + 0.5, truncated, one more from 728 up.
// The voxel matrices expected are built with the same converted matrix
// functions from the angles worked out by hand (the facing and its turn).
#include "w12n_common.h"
#include "w12u_shapespy.h"
#include "w14l_voxelbody.h"

#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "game/initialvalues.h"
#include "graphics/matrix3dmath.h"
#include "graphics/voxeldraw.h"
#include "house/houseclass.h"
#include "lighting/lightsourceclass.h"
#include "particle/particleclass.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "ui/shapebuttonclass.h"

#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

// The projectile's height is ObjectClass's (0x5F5F40): its Z over the
// ground.
struct Round : TypedFakeBullet
{
	int GetHeight() const override { return this->ObjectClass::GetHeight(); }
};

// The view times a turn about Z by `heading`, then about Y by `pitch`.
Matrix3D Turned(float heading, float pitch)
{
	Matrix3D turn;
	Matrix3D_MakeIdentity(&turn);
	Matrix3D_RotateZ(&turn, heading);
	Matrix3D_RotateY(&turn, pitch);
	Matrix3D view = VoxelDefaultMatrix;
	Matrix3D result;
	Matrix3D_MatrixMultiply(&result, &view, &turn);
	return result;
}

bool Same(Vector3D<float> const & a, Vector3D<float> const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

// The section the voxel library queues for the body under `matrix` (the
// motion transform and the view transform being the identity here).
VoxelDraw::SectionEntry Queued(W14l::VoxelBody & body, Matrix3D const & matrix)
{
	VoxelDraw::Begin();
	VoxelDraw::AddSection(&body.lib, 0, 0, &matrix);
	return VoxelDraw::Sections[0];
}

bool SameSection(VoxelDraw::SectionEntry const & a, VoxelDraw::SectionEntry const & b)
{
	for (int c = 0; c < 8; ++c) {
		if (!Same(a.Corners[c], b.Corners[c])) {
			return false;
		}
	}
	return a.Voxel == b.Voxel && Same(a.Min, b.Min) && Same(a.Max, b.Max);
}

void TestVoxel()
{
	world->Reset();
	Matrix3D const savedView = VoxelDefaultMatrix;
	Matrix3D const savedTransform = Drawing::VoxelTransformMatrix;
	// A view that is not the identity: every product shows.
	for (int row = 0; row < 3; ++row) {
		for (int column = 0; column < 4; ++column) {
			VoxelDefaultMatrix.row[row][column] = static_cast<float>(row * 4 + column + 1) * 0.25f;
		}
	}
	Matrix3D_MakeIdentity(&Drawing::VoxelTransformMatrix);
	{
		ShapeSpy::Spy spy;
		ShapeSpy::Palette palette;
		ColorScheme * const scheme = new ColorScheme; // stays in Array, never freed
		scheme->LightConvert = palette.Get();
		// Two motion frames, the second moved: DrawIt draws frame 0.
		W14l::VoxelBody body(2);
		body.transforms[1].row[0][3] = 8.0f;
		BulletTypeClass & type = *new BulletTypeClass;
		type.Voxel = true;
		type.MainVoxel = body.Get();
		type.Color = ColorScheme::Array.Count - 1;
		Round bullet;
		Place(bullet, Centre(5, 5, 300));
		bullet.Type = &type;
		Point2D const where{400, 300};
		RectangleStruct const view{0, 0, ShapeSpy::Spy::Width, ShapeSpy::Spy::Height};

		// East along X: the heading's word is (0 - pi / 2) * -10430.06 =
		// 16383, facing ((16383 >> 10) + 1) >> 1 = 8, no turn; level, the
		// pitch the same. The turns are 0 * -pi / 16 = -0.
		bullet.Velocity = Vector3D<double>{1.0, 0.0, 0.0};
		bullet.DrawIt(&where, &view);
		VoxelDraw::SectionEntry const east = VoxelDraw::Sections[0];
		std::vector<ShapeSpy::Drawn> draws = spy.Draws();
		Check("voxel: one section of the type's body, frame 0, the view unturned", VoxelDraw::SectionCount == 1
			&& SameSection(east, Queued(body, VoxelDefaultMatrix)));
		Check("voxel, east: as built", SameSection(east, Queued(body, Turned(-0.0f, 0.0f))));
		Check("voxel: drawn onto the screen through the type's scheme", !draws.empty()
			&& draws[0].Target == &spy.Screen && draws[0].Convert == palette.Get());
		Check("voxel: flags 0x800, brightness 1000", !draws.empty() && draws[0].Entry == palette.EntryFor(0x800)
			&& draws[0].Brightness == 1000);

		// Along -Y: atan2(1, 0) = pi / 2, the word 0, facing 0: a turn of
		// -8 * -pi / 16 = pi / 2, chopped to a float (0x3FC90FDA).
		bullet.Velocity = Vector3D<double>{0.0, -1.0, 0.0};
		bullet.DrawIt(&where, &view);
		VoxelDraw::SectionEntry const south = VoxelDraw::Sections[0];
		Check("voxel, along -Y: a quarter turn about Z", SameSection(south, Queued(body, Turned(0x1.921fb4p+0f, 0.0f))));

		// Up at 45 degrees: the pitch's word (pi / 4 - pi / 2) * -10430.06 =
		// 8191, facing ((8191 >> 10) + 1) >> 1 = 4: -4 * -pi / 16 = pi / 4,
		// negated (0xBF490FDA).
		bullet.Velocity = Vector3D<double>{1.0, 0.0, 1.0};
		bullet.DrawIt(&where, &view);
		VoxelDraw::SectionEntry const up = VoxelDraw::Sections[0];
		Check("voxel, climbing: an eighth turn about Y, negated",
			SameSection(up, Queued(body, Turned(-0.0f, -0x1.921fb4p-1f))));

		// Inviso, or waiting for its follow-up animation: nothing.
		spy.Clear();
		VoxelDraw::SectionCount = 0;
		type.Inviso = true;
		bullet.DrawIt(&where, &view);
		type.Inviso = false;
		bullet.SpawnNextAnim = true;
		bullet.DrawIt(&where, &view);
		bullet.SpawnNextAnim = false;
		Check("voxel: nothing for Inviso or a waiting projectile", VoxelDraw::SectionCount == 0 && spy.Count() == 0);
		type.MainVoxel = VoxelStruct{};
		scheme->LightConvert = nullptr;
	}
	Drawing::VoxelTransformMatrix = savedTransform;
	VoxelDefaultMatrix = savedView;
}

void TestShape()
{
	world->Reset();
	double const savedFactor = TacticalClass::HeightToPixelFactor;
	TacticalClass::HeightToPixelFactor = 0.5;
	ConvertClass * const savedPalettePal = ShapeButtonClass::PalettePal;
	ConvertClass * const savedAnimPal = ParticleClass::AnimPalette;
	{
		ShapeSpy::Spy spy;
		ShapeSpy::Palette palette;
		ShapeSpy::Palette animPalette;
		ShapeSpy::Sprite image(20, 10, 4);
		spy.Watch(image);
		ShapeButtonClass::PalettePal = palette.Get();
		ParticleClass::AnimPalette = animPalette.Get();

		// The shape frame is AnimFrame (AnimLow / AnimHigh set).
		BulletTypeClass & type = *new BulletTypeClass;
		type.AnimLow = 1;
		type.AnimHigh = 3;
		Round bullet;
		Place(bullet, Centre(5, 5, 100));
		bullet.Type = &type;
		bullet.AnimFrame = 2;
		Point2D const where{40, 50};
		RectangleStruct const view{0, 0, 640, 400};

		bullet.DrawIt(&where, &view);
		CheckIs("no image: nothing", static_cast<long long>(spy.Count()), 0);
		type.Image = image.Get();

		// 100 up: the depth -30 - AdjustForZ(100) = -30 - 50.
		bullet.DrawIt(&where, &view);
		std::vector<ShapeSpy::Drawn> draws = spy.Draws();
		CheckIs("shape: drawn once", static_cast<long long>(draws.size()), 1);
		if (draws.size() == 1) {
			ShapeSpy::Drawn const & d = draws[0];
			Check("shape: onto DSurface::Temp through PALETTE_PAL", d.Target == &spy.Screen
				&& d.Convert == palette.Get());
			Check("shape: the type's image, frame AnimFrame, centred on `location`", d.Shape == image.Get()
				&& d.Frame == 2 && d.Where.X == 40 && d.Where.Y == 50 && d.Pixel.X == 30 && d.Pixel.Y == 45);
			CheckIs("shape: the flags' blitter (0x2E00)", d.Entry, palette.EntryFor(0x2E00));
			CheckIs("shape: the depth -30 - AdjustForZ(GetZ())", d.Depth, ShapeSpy::Spy::DepthAt(45, -80, 0));
			Check("shape: no remap, light 1000, no tint", d.Remap == nullptr && d.Brightness == 1000 && d.Tint == 0);
		}

		// Fog of war: asked, nothing is fogged; drawn all the same.
		spy.Clear();
		unsigned const savedFlags = world->Scenario.SpecialFlags;
		world->Scenario.SpecialFlags |= static_cast<unsigned>(ScenarioFlag::FogOfWar);
		bullet.DrawIt(&where, &view);
		world->Scenario.SpecialFlags = savedFlags;
		CheckIs("fog of war: drawn", static_cast<long long>(spy.Count()), 1);

		// Inviso or waiting: nothing.
		spy.Clear();
		type.Inviso = true;
		bullet.DrawIt(&where, &view);
		type.Inviso = false;
		bullet.SpawnNextAnim = true;
		bullet.DrawIt(&where, &view);
		bullet.SpawnNextAnim = false;
		CheckIs("shape: nothing for Inviso or a waiting projectile", static_cast<long long>(spy.Count()), 0);

		// A Shadow type 100 up: first the shadow, AdjustForZ(100) = 50
		// lower, flags 0x2601, the depth of the ground (-10 -
		// AdjustForZ(0) = -10); then the image.
		spy.Clear();
		type.Shadow = true;
		bullet.DrawIt(&where, &view);
		draws = spy.Draws();
		CheckIs("shadow: two draws", static_cast<long long>(draws.size()), 2);
		if (draws.size() == 2) {
			ShapeSpy::Drawn const & s = draws[0];
			Check("shadow: first, through PALETTE_PAL, 50 lower", s.Convert == palette.Get() && s.Shape == image.Get()
				&& s.Frame == 2 && s.Where.X == 40 && s.Where.Y == 100);
			CheckIs("shadow: the flags' blitter (0x2601)", s.Entry, palette.EntryFor(0x2601));
			CheckIs("shadow: the ground's depth", s.Depth, ShapeSpy::Spy::DepthAt(95, -10, 0));
			Check("shadow: then the image", draws[1].Where.Y == 50 && draws[1].Entry == palette.EntryFor(0x2E00));
		}

		// On the ground: no shadow.
		spy.Clear();
		bullet.Location = Centre(5, 5, 0);
		bullet.DrawIt(&where, &view);
		CheckIs("shadow, on the ground: the image alone", static_cast<long long>(spy.Count()), 1);

		// 500 over a bridge head (the deck 416 up): the shadow falls on the
		// deck, 84 over it: AdjustForZ(84) = 42 lower, the depth -10 -
		// AdjustForZ(416) = -218; the image's depth -30 - AdjustForZ(500) =
		// -280.
		CheckIs("bridge: the deck is 416 up", InitialValues::g_89de64, 416);
		world->At(5, 5).Flags |= static_cast<unsigned>(CellFlag::BridgeHead);
		spy.Clear();
		bullet.Location = Centre(5, 5, 500);
		bullet.DrawIt(&where, &view);
		draws = spy.Draws();
		Check("bridge: the shadow on the deck", draws.size() == 2 && draws[0].Where.Y == 92
			&& draws[0].Depth == ShapeSpy::Spy::DepthAt(87, -218, 0));
		Check("bridge: the image at its height", draws.size() == 2 && draws[1].Where.Y == 50
			&& draws[1].Depth == ShapeSpy::Spy::DepthAt(45, -280, 0));
		// Under the deck (400): on the ground, 200 lower.
		spy.Clear();
		bullet.Location = Centre(5, 5, 400);
		bullet.DrawIt(&where, &view);
		draws = spy.Draws();
		Check("bridge, under the deck: the shadow on the ground", draws.size() == 2 && draws[0].Where.Y == 250
			&& draws[0].Depth == ShapeSpy::Spy::DepthAt(245, -10, 0));
		world->Reset();
		type.Shadow = false;
		bullet.Location = Centre(5, 5, 100);

		// AnimPalette: ANIM_PAL.
		spy.Clear();
		type.AnimPalette = true;
		bullet.DrawIt(&where, &view);
		draws = spy.Draws();
		Check("AnimPalette: through ANIM_PAL", draws.size() == 1 && draws[0].Convert == animPalette.Get());
		type.AnimPalette = false;

		// FirersPalette: the light of InheritedColor's scheme, or of the
		// player's without one. (The schemes stay in Array; never freed.)
		ShapeSpy::Palette firers;
		ShapeSpy::Palette players;
		ColorScheme * const firersScheme = new ColorScheme;
		firersScheme->LightConvert = firers.Get();
		int const firersIndex = ColorScheme::Array.Count - 1;
		ColorScheme * const playersScheme = new ColorScheme;
		playersScheme->LightConvert = players.Get();
		HouseClass * const player = new HouseClass;
		player->ColorSchemeIndex = ColorScheme::Array.Count - 1;
		HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
		HouseClass::CurrentPlayer = player;
		type.FirersPalette = true;
		bullet.InheritedColor = firersIndex;
		spy.Clear();
		bullet.DrawIt(&where, &view);
		draws = spy.Draws();
		Check("FirersPalette: the inherited color's light", draws.size() == 1 && draws[0].Convert == firers.Get());
		bullet.InheritedColor = -1;
		spy.Clear();
		bullet.DrawIt(&where, &view);
		draws = spy.Draws();
		Check("FirersPalette, no color: the player's light", draws.size() == 1 && draws[0].Convert == players.Get());
		// AnimPalette goes first.
		type.AnimPalette = true;
		spy.Clear();
		bullet.DrawIt(&where, &view);
		draws = spy.Draws();
		Check("AnimPalette before FirersPalette", draws.size() == 1 && draws[0].Convert == animPalette.Get());
		HouseClass::CurrentPlayer = savedPlayer;
		firersScheme->LightConvert = nullptr;
		playersScheme->LightConvert = nullptr;
		type.Image = nullptr;
	}
	ShapeButtonClass::PalettePal = savedPalettePal;
	ParticleClass::AnimPalette = savedAnimPal;
	TacticalClass::HeightToPixelFactor = savedFactor;
}

} // namespace

int main()
{
	static World theWorld;
	world = &theWorld;
	LightSourceClass::LightingEnabled = false;
	TestVoxel();
	TestShape();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
