// TechnoClass's voxel shadows (wave 20b, upper range), on the wave 10a
// world: DrawVoxelShadow (0x706BD0) and its drawing (0x707280), and
// TechnoClass slots 269 and 286's bodies (0x41BFF0, 0x41C040).
//
// Expected values by hand from the disassembly. The queued shadow and the
// drawn area are compared with what the converted voxel library
// (separately verified, tests/w14u_voxeldraw_test.cpp) gives for the
// matrices worked out by hand (the voxel body of tests/w14l_voxelbody.h,
// read: Initialized clear; a blank ground, so the shadow is the one
// without a ground). The blits are read back with the shape spy
// (tests/w12u_shapespy.h), as in tests/w14u_technovoxel_test.cpp: PALETTE_PAL
// is one spy palette, the unit's remap (DrawCachedVoxel's) another.
// VERIFIES 0x706BD0
// VERIFIES 0x707280
// VERIFIES 0x41BFF0
// VERIFIES 0x41C040
#include "w12n_common.h"
#include "w12u_shapespy.h"
#include "w14l_voxelbody.h"

#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "graphics/voxelcachepool.h"
#include "graphics/voxelcachestruct.h"
#include "graphics/voxeldraw.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "runtime/indexclass.h"
#include "tactical/tacticalclass.h"
#include "types/objecttypeclass.h"
#include "ui/shapebuttonclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

bool Same(Vector3D<float> const & a, Vector3D<float> const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

bool SameRect(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

Matrix3D Identity()
{
	Matrix3D m;
	Matrix3D_MakeIdentity(&m);
	return m;
}

int RleEntryFor(ShapeSpy::Palette & palette, unsigned flags)
{
	RLEBlitter * const picked = palette.Light.SelectRLEBlitter(static_cast<BlitterFlags>(flags));
	for (int i = 0; i < 39; ++i) {
		if (picked == &palette.Rle[i]) {
			return 100 + i;
		}
	}
	return -1;
}

struct Legs : FakeLocomotion
{
	int OPENYR_SYSTEM_CALL Z_Gradient() override { return 3; }
};

struct Caster : FakeUnit
{
	LightConvertClass * GetRemapColour() const override { return Remap; }
	LightConvertClass * Remap = nullptr;
};

// What the voxel library gives for the body's shadow by `view` and
// `placed`, shifted by `shift`.
struct Expected
{
	VoxelDraw::ShadowEntry Entry; // as queued
	VoxelDraw::DrawnArea Area;
	VoxelDraw::ShadowEntry After; // as the drawing leaves it
};

Expected Expect(W14l::VoxelBody & body, Matrix3D const & view, Matrix3D const & placed, Vector3D<float> const & shift,
	Surface * ground = nullptr, int x = 0, int y = 0)
{
	VoxelDraw::Begin();
	VoxelDraw::AddShadow(&body.lib, 0, 0, &view, &placed, &shift, ground, x, y);
	Expected expected;
	expected.Entry = VoxelDraw::Shadows[0];
	expected.Area = VoxelDraw::Draw();
	expected.After = VoxelDraw::Shadows[0];
	return expected;
}

bool SameShadow(VoxelDraw::ShadowEntry const & a, VoxelDraw::ShadowEntry const & b)
{
	for (int c = 0; c < 4; ++c) {
		if (!Same(a.Corners[c], b.Corners[c])) {
			return false;
		}
	}
	return a.Voxel == b.Voxel && a.HeaderIndex == b.HeaderIndex && a.TailerOffset == b.TailerOffset;
}

void TestSlots()
{
	FakeUnit unit;
	TechnoClass & techno = unit;
	Check("slot 269: false", !techno.TechnoClass::vt_entry_434(5) && !techno.vt_entry_434(0));
	Check("slot 286: false for a TechnoClass", !techno.TechnoClass::UpdateIdleAction());
}

void TestShadow()
{
	world->Reset();
	Matrix3D const savedTransform = Drawing::VoxelTransformMatrix;
	Vector3D<float> const savedShift = VoxelDraw::ShadowShift;
	RectangleStruct const savedView = DSurface::ViewBounds;
	TacticalClass * const savedTactical = TacticalClass::Instance;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	ConvertClass * const savedPal = ShapeButtonClass::PalettePal;
	int const savedLevel = ObjectTypeClass::VoxelCacheLevel;
	VoxelCachePool & pool = VoxelCachePool::Instance;
	{
		ShapeSpy::Spy spy;
		ShapeSpy::Palette pal;
		ShapeSpy::Palette remap;
		ShapeButtonClass::PalettePal = pal.Get();
		TacticalClass tactical{};
		TacticalClass::Instance = &tactical;
		DSurface::ViewBounds = RectangleStruct{0, 0, ShapeSpy::Spy::Width, ShapeSpy::Spy::Height};
		UnitClass::TerrainPaletteSurface = nullptr;
		UnitClass::TerrainPaletteConvert = nullptr;
		UnitTypeClass & type = *new UnitTypeClass; // never freed (types register themselves)
		HouseClass & house = *new HouseClass;
		HouseClass::CurrentPlayer = nullptr;
		Legs legs;
		Caster unit;
		unit.Type = &type;
		unit.Owner = &house;
		unit.Locomotor = &legs;
		unit.Remap = remap.Get();
		unit.ZAdjustment = -7;

		// The view transform: twice the size, moved by (5, -3, 1). The
		// matrix: a quarter turn about X. Motion frame 0 moved 4 up, frame
		// 1 (never used) 9 to the side. The shift: 1.5 along X.
		W14l::VoxelBody body(2);
		body.lib.Initialized = false; // read
		body.transforms[0].row[2][3] = 4.0f;
		body.transforms[1].row[0][3] = 9.0f;
		Matrix3D transform = Identity();
		transform.row[0][0] = 2.0f;
		transform.row[1][1] = 2.0f;
		transform.row[2][2] = 2.0f;
		transform.row[0][3] = 5.0f;
		transform.row[1][3] = -3.0f;
		transform.row[2][3] = 1.0f;
		Drawing::VoxelTransformMatrix = transform;
		Matrix3D matrix = Identity();
		matrix.row[1][1] = 0.0f;
		matrix.row[1][2] = 1.0f;
		matrix.row[2][1] = -1.0f;
		matrix.row[2][2] = 0.0f;
		Vector3D<float> const shift{1.5f, 0.0f, 0.0f};
		VoxelDraw::ShadowShift = shift;
		VoxelStruct voxel = body.Get();
		Point2D const where{300, 200};
		RectangleStruct const bounds{0, 0, ShapeSpy::Spy::Width, ShapeSpy::Spy::Height};
		// A blank ground (every pixel 0): the shadow marks every pixel,
		// as with none.
		static unsigned char groundBlock[600 * 600] = {};
		BSurface groundSurface(600, 600, 1, groundBlock);
		Surface * const ground = &groundSurface;

		Matrix3D placed;
		Matrix3D_MatrixMultiply(&placed, &matrix, &body.transforms[0]);
		Expected const expected = Expect(body, transform, placed, shift);
		// The ground's point as the drawing leaves it (moved by the
		// center, VoxelDraw::DrawShadow).
		Expected const grounded = Expect(body, transform, placed, shift, ground, 11, 12);
		int const rows = expected.Area.Rect.Height;
		int const width = expected.Area.Rect.Width;
		Point2D const corner{where.X + expected.Area.Offset.X, where.Y + expected.Area.Offset.Y};
		Check("model: something drawn", rows > 0 && width > 0);

		// The drawing alone, blitted.
		VoxelDraw::UseBuffer = 7;
		spy.Clear();
		VoxelDraw::DrawnArea const area = unit.RenderVoxelShadow(&voxel, &matrix, &where, &bounds, 0, 0x2001, false,
			ground, 11, 12);
		VoxelDraw::ShadowEntry const queued = VoxelDraw::Shadows[0];
		Check("render: one shadow, by frame 0 and the view", VoxelDraw::ShadowCount == 1
			&& SameShadow(queued, expected.Entry));
		Check("render: the ground and its point", queued.Ground == ground && queued.X == grounded.After.X
			&& queued.Y == grounded.After.Y && grounded.After.X != 0);
		Check("render: the area", SameRect(area.Rect, expected.Area.Rect) && area.Offset.X == expected.Area.Offset.X
			&& area.Offset.Y == expected.Area.Offset.Y);
		CheckIs("render: UseBuffer untouched for a plain type", VoxelDraw::UseBuffer, 7);
		std::vector<ShapeSpy::Drawn> draws = spy.Draws();
		CheckIs("render: one run a row", static_cast<long long>(draws.size()), rows);
		if (!draws.empty()) {
			Check("render: onto DSurface::Temp through PALETTE_PAL", draws[0].Target == &spy.Screen
				&& draws[0].Convert == pal.Get());
			Check("render: at the location moved by the offset", draws[0].Pixel.X == corner.X
				&& draws[0].Pixel.Y == corner.Y && draws[0].Length == width);
			CheckIs("render: the plain entry for 0x2001", draws[0].Entry, pal.EntryFor(0x2001));
			CheckIs("render: brightness 1000", draws[0].Brightness, 1000);
			CheckIs("render: depth from slots 187 and 188", draws[0].Depth, ShapeSpy::Spy::DepthAt(corner.Y, -7, 3, rows));
		}
		spy.Clear();
		unit.RenderVoxelShadow(&voxel, &matrix, &where, &bounds, 0, 0x2001, true, nullptr, 0, 0);
		Check("render keyed: not blitted", spy.Count() == 0 && VoxelDraw::ShadowCount == 1);

		// ConsideredAircraft: the view scaled by a half; UseBuffer: set,
		// and left set.
		type.ConsideredAircraft = true;
		type.UseBuffer = true;
		Matrix3D half = Identity();
		Matrix3D_Scale(&half, 0.5f);
		Matrix3D halfView;
		Matrix3D_MatrixMultiply(&halfView, &transform, &half);
		Expected const scaled = Expect(body, halfView, placed, shift);
		VoxelDraw::UseBuffer = 0;
		unit.RenderVoxelShadow(&voxel, &matrix, &where, &bounds, 0, 0x2001, true, nullptr, 0, 0);
		Check("aircraft: the view scaled by a half", SameShadow(VoxelDraw::Shadows[0], scaled.Entry)
			&& !SameShadow(scaled.Entry, expected.Entry));
		CheckIs("UseBuffer: left set", VoxelDraw::UseBuffer, 1);
		VoxelDraw::UseBuffer = 0;
		type.UseBuffer = false;

		// Library Delta 4: AirShadowBaseScale=0.25; HeightShadowScaling=yes
		// with ShadowSizeCharacteristicHeight=200 and MinScale 0.3: on the
		// ground 1, 100 high 0.25^0.5 = 0.5, 200 high 0.25 floored to 0.3.
		{
			auto view = [&](float factor) {
				Matrix3D scaled = Identity();
				Matrix3D_Scale(&scaled, factor);
				Matrix3D product;
				Matrix3D_MatrixMultiply(&product, &transform, &scaled);
				return Expect(body, product, placed, shift).Entry;
			};
			CCINIClass rules;
			rules.WriteString("AudioVisual", "AirShadowBaseScale", "0.25");
			Library::Clear();
			Library::Select(Library::Id::Delta4);
			Library::Delta4::Read_Looks_Rules(&rules);
			unit.RenderVoxelShadow(&voxel, &matrix, &where, &bounds, 0, 0x2001, true, nullptr, 0, 0);
			Check("delta4 AirShadowBaseScale=0.25", SameShadow(VoxelDraw::Shadows[0], view(0.25f)));
			Check("delta4: still cached", !Library::Delta4::Shadow_Uncached(&unit));
			rules.WriteString("AudioVisual", "HeightShadowScaling", "yes");
			rules.WriteString("AudioVisual", "HeightShadowScaling.MinScale", "0.3");
			std::strcpy(type.ID, "W20USHADOW");
			rules.WriteString(type.ID, "ShadowSizeCharacteristicHeight", "200");
			Library::Delta4::Read_Looks_Rules(&rules);
			Library::Delta4::Read_Looks_Keys(&type, &rules);
			unit.Height = 0;
			unit.RenderVoxelShadow(&voxel, &matrix, &where, &bounds, 0, 0x2001, true, nullptr, 0, 0);
			Check("delta4 HeightShadowScaling: on the ground, full size", SameShadow(VoxelDraw::Shadows[0], expected.Entry));
			unit.Height = 100;
			unit.RenderVoxelShadow(&voxel, &matrix, &where, &bounds, 0, 0x2001, true, nullptr, 0, 0);
			Check("delta4 HeightShadowScaling: 100 high, a half", SameShadow(VoxelDraw::Shadows[0], scaled.Entry));
			unit.Height = 200;
			unit.RenderVoxelShadow(&voxel, &matrix, &where, &bounds, 0, 0x2001, true, nullptr, 0, 0);
			Check("delta4 HeightShadowScaling: 200 high, the floor 0.3", SameShadow(VoxelDraw::Shadows[0], view(0.3f)));
			// An aircraft drawn on the ground for its shadow: the noted height.
			unit.Height = 0;
			Library::Delta4::Shadow_Height(&unit, 100);
			unit.RenderVoxelShadow(&voxel, &matrix, &where, &bounds, 0, 0x2001, true, nullptr, 0, 0);
			Check("delta4: the noted height", SameShadow(VoxelDraw::Shadows[0], scaled.Entry));
			Library::Delta4::Shadow_Height(nullptr, 0);
			Check("delta4 HeightShadowScaling: not cached", Library::Delta4::Shadow_Uncached(&unit));
			type.ConsideredAircraft = false;
			Check("delta4: not an aircraft: cached", !Library::Delta4::Shadow_Uncached(&unit));
			Library::Clear();
		}
		type.ConsideredAircraft = false;

		// DrawVoxelShadow: nothing while cloaked, for NoShadow, for a body
		// not read.
		auto nothing = [&](char const * what) {
			VoxelDraw::ShadowCount = 42;
			spy.Clear();
			unit.DrawVoxelShadow(&voxel, 0, -1, nullptr, &bounds, &where, &matrix, true, nullptr, Point2D{0, 0});
			Check(what, VoxelDraw::ShadowCount == 42 && spy.Count() == 0);
		};
		unit.CloakState = 1;
		nothing("cloaking: nothing");
		unit.CloakState = 0;
		type.NoShadow = true;
		nothing("NoShadow: nothing");
		type.NoShadow = false;
		body.lib.Initialized = true;
		nothing("not read: nothing");
		body.lib.Initialized = false;

		// No key: drawn and blitted, nothing stored.
		spy.Clear();
		unit.DrawVoxelShadow(&voxel, 0, -1, nullptr, &bounds, &where, &matrix, false, ground, Point2D{11, 12});
		draws = spy.Draws();
		Check("no key: drawn by the shadow, its ground and point", VoxelDraw::ShadowCount == 1
			&& SameShadow(VoxelDraw::Shadows[0], expected.Entry) && VoxelDraw::Shadows[0].Ground == ground
			&& VoxelDraw::Shadows[0].X == grounded.After.X && VoxelDraw::Shadows[0].Y == grounded.After.Y);
		Check("no key: blitted through PALETTE_PAL", static_cast<int>(draws.size()) == rows && !draws.empty()
			&& draws[0].Convert == pal.Get() && draws[0].Entry == pal.EntryFor(0x2001));

		// A key without a cache, or for a DisableShadowCache type: as
		// without one.
		IndexClass<VoxelCacheStruct *> unused;
		spy.Clear();
		unit.DrawVoxelShadow(&voxel, 0, 5, nullptr, &bounds, &where, &matrix, false, nullptr, Point2D{0, 0});
		CheckIs("no cache: blitted", static_cast<long long>(spy.Count()), rows);
		type.DisableShadowCache = true;
		spy.Clear();
		unit.DrawVoxelShadow(&voxel, 0, 5, &unused, &bounds, &where, &matrix, false, nullptr, Point2D{0, 0});
		Check("DisableShadowCache: blitted, nothing stored", static_cast<int>(spy.Count()) == rows
			&& unused.Count() == 0);
		type.DisableShadowCache = false;

		// A key not cached, `draw` false: nothing.
		VoxelDraw::ShadowCount = 42;
		spy.Clear();
		unit.DrawVoxelShadow(&voxel, 0, 5, &unused, &bounds, &where, &matrix, false, nullptr, Point2D{0, 0});
		Check("not cached, not drawing: nothing", VoxelDraw::ShadowCount == 42 && spy.Count() == 0
			&& unused.Count() == 0);

		// `draw`: rendered (not blitted), stored under the key, then drawn
		// from the cache through the unit's remap (DrawCachedVoxel).
		ObjectTypeClass::VoxelCacheLevel = 0;
		{
			IndexClass<VoxelCacheStruct *> cache;
			spy.Clear();
			unit.DrawVoxelShadow(&voxel, 0, 77, &cache, &bounds, &where, &matrix, true, ground, Point2D{1, 2});
			draws = spy.Draws();
			VoxelCacheStruct * const entry = cache.Count() == 1 ? cache[77] : nullptr;
			Check("cache: stored under the key, at the pool's start",
				entry == reinterpret_cast<VoxelCacheStruct *>(pool.Block));
			Check("cache: the area's offset and size", entry != nullptr && entry->X == expected.Area.Offset.X
				&& entry->Y == expected.Area.Offset.Y && entry->Width == width && entry->Height == rows);
			CheckIs("cache: drawn once, from the cache", static_cast<long long>(draws.size()), rows);
			if (!draws.empty()) {
				Check("cache: through the remap, at the location moved by the offset", draws[0].Convert == remap.Get()
					&& draws[0].Pixel.X == corner.X && draws[0].Pixel.Y == corner.Y);
				CheckIs("cache: the run-length entry for 0x2001", draws[0].Entry, RleEntryFor(remap, 0x2001));
				CheckIs("cache: brightness 1000", draws[0].Brightness, 1000);
			}
			// Asked again: from the cache alone.
			VoxelDraw::ShadowCount = 42;
			spy.Clear();
			unit.DrawVoxelShadow(&voxel, 0, 77, &cache, &bounds, &where, &matrix, false, nullptr, Point2D{0, 0});
			Check("cached: not rendered again, drawn", VoxelDraw::ShadowCount == 42
				&& static_cast<int>(spy.Count()) == rows && cache.Count() == 1);
		}

		unit.Locomotor = nullptr;
		unit.Owner = nullptr;
		unit.Type = nullptr;
		TacticalClass::Instance = savedTactical;
	}
	Drawing::VoxelTransformMatrix = savedTransform;
	VoxelDraw::ShadowShift = savedShift;
	DSurface::ViewBounds = savedView;
	HouseClass::CurrentPlayer = savedPlayer;
	ShapeButtonClass::PalettePal = savedPal;
	ObjectTypeClass::VoxelCacheLevel = savedLevel;
	UnitClass::TerrainPaletteArea = RectangleStruct{};
	VoxelDraw::UseBuffer = 0;
}

} // namespace

int main()
{
	static World theWorld;
	world = &theWorld;
	TestSlots();
	TestShadow();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
