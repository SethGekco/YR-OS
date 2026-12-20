// TechnoClass's voxel drawing (wave 14b, upper range), on the wave 10a
// world: DrawVoxel (slot 273), its drawing without a cached picture
// (0x706ED0) and the cached picture's blit (0x707480), and slot 188's
// TechnoClass entry.
//
// Expected values by hand from the disassembly. The queued section, the
// shades and the drawn area are compared with what the converted voxel
// library (separately verified, tests/w14u_voxeldraw_test.cpp) gives for
// the matrices worked out by hand (lower's voxel body,
// tests/w14l_voxelbody.h, and the view of tests/w14l_bulletvoxel_test.cpp).
// The blits are read back with the shape spy (tests/w12u_shapespy.h): its
// palettes' blitters record the entry the flags picked (plain, or
// run-length plus 100), the depth, the brightness and the screen pixel of
// each row. Slots 26, 49, 88, 118, 121, 271 and 281 are scripted; the
// depth gradient comes from the locomotor (FootClass's slot 188).
// VERIFIES 0x706640
// VERIFIES 0x706ED0
// VERIFIES 0x707480
// VERIFIES 0x459DA0
#include "w12n_common.h"
#include "w12u_shapespy.h"
#include "w14l_voxelbody.h"

#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/voxelcachepool.h"
#include "graphics/voxelcachestruct.h"
#include "graphics/voxeldraw.h"
#include "house/houseclass.h"
#include "library/library.h"
#include "runtime/indexclass.h"
#include "tactical/tacticalclass.h"
#include "types/objecttypeclass.h"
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

bool SameCorners(VoxelDraw::SectionEntry const & a, VoxelDraw::SectionEntry const & b)
{
	for (int c = 0; c < 8; ++c) {
		if (!Same(a.Corners[c], b.Corners[c])) {
			return false;
		}
	}
	return Same(a.Min, b.Min) && Same(a.Max, b.Max) && a.NearCorner == b.NearCorner;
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

// The run-length entry (plus 100) `flags` pick in `palette`.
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

// A vehicle whose look, disguise, warping, Iron Curtain, flashing and
// palette the test sets.
struct Painter : FakeUnit
{
	int VisualCharacter(short, HouseClass *) const override { return Visual; }
	bool IsDisguised() const override { return Masked; }
	bool IsWarpingIn() const override { return Warping; }
	bool IsIronCurtained() const override { return Curtained; }
	int GetFlashingIntensity(int currentIntensity) const override { return currentIntensity + 5; }
	unsigned GetDisguiseFlags(unsigned existingFlags) const override
	{
		DisguiseAsked.push_back(existingFlags);
		return existingFlags | 4;
	}
	LightConvertClass * GetRemapColour() const override { return Remap; }

	int Visual = 0;
	bool Masked = false;
	bool Warping = false;
	bool Curtained = false;
	mutable std::vector<unsigned> DisguiseAsked;
	LightConvertClass * Remap = nullptr;
};

// What the voxel library gives for the body's one section drawn by
// `viewed`.
struct Expected
{
	VoxelDraw::SectionEntry Entry;
	VoxelDraw::DrawnArea Area;
};

Expected Expect(W14l::VoxelBody & body, Matrix3D const & viewed)
{
	VoxelDraw::Begin();
	VoxelDraw::AddSection(&body.lib, 0, 0, &viewed);
	Expected expected;
	expected.Entry = VoxelDraw::Sections[0];
	expected.Area = VoxelDraw::Draw();
	return expected;
}

void TestDrawVoxel()
{
	world->Reset();
	Matrix3D const savedTransform = Drawing::VoxelTransformMatrix;
	Vector3D<float> const savedLight = Unsorted::VoxelLightSource;
	RectangleStruct const savedView = DSurface::ViewBounds;
	TacticalClass * const savedTactical = TacticalClass::Instance;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	VoxelCachePool & pool = VoxelCachePool::Instance;
	int const savedLevel = ObjectTypeClass::VoxelCacheLevel;
	int const savedSize = pool.Size;
	{
		ShapeSpy::Spy spy;
		ShapeSpy::Palette palette;
		ShapeSpy::Palette other;
		TacticalClass tactical{};
		tactical.TacticalPos = Point2D{0, 40};
		TacticalClass::Instance = &tactical;
		DSurface::ViewBounds = RectangleStruct{0, 0, ShapeSpy::Spy::Width, ShapeSpy::Spy::Height};
		UnitClass::TerrainPaletteSurface = nullptr;
		UnitClass::TerrainPaletteConvert = other.Get();
		// Never freed (types and houses register themselves).
		UnitTypeClass & type = *new UnitTypeClass;
		HouseClass & house = *new HouseClass;
		HouseClass::CurrentPlayer = nullptr;
		Legs legs;
		Painter unit;
		unit.Type = &type;
		unit.Owner = &house;
		unit.Locomotor = &legs;
		unit.Remap = palette.Get();
		unit.ZAdjustment = -7;

		// The view transform: twice the size, moved by (5, -3, 1). The
		// matrix: a quarter turn about X. Motion frame 1: moved 4 up.
		W14l::VoxelBody body(2);
		body.transforms[1].row[2][3] = 4.0f;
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
		Vector3D<float> const light{0.6f, 0.8f, 0.0f};
		Unsorted::VoxelLightSource = light;
		Point2D const where{300, 200};
		RectangleStruct const bounds{0, 0, ShapeSpy::Spy::Width, ShapeSpy::Spy::Height};

		// Frame 3 of 2 (frame 1), no key: drawn and blitted.
		UnitClass::TerrainPaletteArea = RectangleStruct{};
		VoxelDraw::UseBuffer = 7;
		unit.DrawVoxel(body.Get(), 3, -1, nullptr, &bounds, &where, &matrix, 900, 0, 0);
		VoxelDraw::SectionEntry const queued = VoxelDraw::Sections[0];
		int const queuedCount = VoxelDraw::SectionCount;
		RectangleStruct const dirty = VoxelDraw::DirtyRect;
		unsigned char shades[256];
		std::memcpy(shades, VoxelDraw::Shades, sizeof shades);
		std::vector<ShapeSpy::Drawn> draws = spy.Draws();
		RectangleStruct const grown = UnitClass::TerrainPaletteArea;
		int const useBuffer = VoxelDraw::UseBuffer;

		Matrix3D placed;
		Matrix3D_MatrixMultiply(&placed, &matrix, &body.transforms[1]);
		Matrix3D viewed;
		Matrix3D_MatrixMultiply(&viewed, &transform, &placed);
		Expected const expected = Expect(body, viewed);
		Check("one section queued", queuedCount == 1 && queued.Voxel == &body.lib && queued.HeaderIndex == 0);
		Check("queued by the view, the matrix and frame 1", SameCorners(queued, expected.Entry));
		Check("drawn: the area", SameRect(dirty, expected.Area.Rect) && expected.Area.Rect.Width > 0
			&& expected.Area.Rect.Height > 2);
		Drawing::SetupVoxelDoubleLighting(&body.lib, 0, 0, &matrix, &transform, &light, 3.0f);
		Check("lit with highlights under the matrix", std::memcmp(shades, VoxelDraw::Shades, sizeof shades) == 0);
		CheckIs("not a UseBuffer type: the flag untouched", useBuffer, 7);

		int const rows = expected.Area.Rect.Height;
		int const width = expected.Area.Rect.Width;
		Point2D const corner{where.X + expected.Area.Offset.X, where.Y + expected.Area.Offset.Y};
		CheckIs("blit: one run a row", static_cast<long long>(draws.size()), rows);
		if (!draws.empty()) {
			ShapeSpy::Drawn const & first = draws[0];
			Check("blit: onto DSurface::Temp through slot 121's palette", first.Target == &spy.Screen
				&& first.Convert == palette.Get());
			Check("blit: at the location moved by the offset", first.Pixel.X == corner.X && first.Pixel.Y == corner.Y
				&& first.Length == width);
			CheckIs("blit: Flat and Alpha (the 0x2800 entry)", first.Entry, palette.EntryFor(0x2800));
			CheckIs("blit: the flashing brightness (slot 281)", first.Brightness, 905);
			CheckIs("blit: depth from slots 187 and 188", first.Depth, ShapeSpy::Spy::DepthAt(corner.Y, -7, 3, rows));
		}
		Check("a unit's picture: the terrain palette area", SameRect(grown, RectangleStruct{corner.X, corner.Y, width,
			rows}));

		// A UseBuffer type: the flag set for the drawing, then cleared.
		type.UseBuffer = true;
		unit.DrawVoxel(body.Get(), 3, -1, nullptr, &bounds, &where, &matrix, 900, 0, 0);
		CheckIs("UseBuffer: cleared after", VoxelDraw::UseBuffer, 0);
		type.UseBuffer = false;

		// The look.
		auto entryOf = [&](int visual, unsigned removeFlags) {
			spy.Clear();
			unit.Visual = visual;
			unit.DrawVoxel(body.Get(), 3, -1, nullptr, &bounds, &where, &matrix, 900, 0, removeFlags);
			std::vector<ShapeSpy::Drawn> const seen = spy.Draws();
			unit.Visual = 0;
			return seen.empty() ? -1 : seen[0].Entry;
		};
		CheckIs("indistinct: 0x2802", entryOf(1, 0), palette.EntryFor(0x2802));
		CheckIs("darken: 0x2804", entryOf(2, 0), palette.EntryFor(0x2804));
		CheckIs("shadowy: 0x2804", entryOf(3, 0), palette.EntryFor(0x2804));
		CheckIs("ripple, no cloak progress: Warp, 0x280A", entryOf(4, 0), palette.EntryFor(0x280A));
		unit.CloakProgress.Value = 3;
		CheckIs("ripple, cloaking: 0x280C", entryOf(4, 0), palette.EntryFor(0x280C));
		unit.CloakProgress.Value = 0;
		VoxelDraw::SectionCount = 42;
		CheckIs("hidden: nothing", entryOf(5, 0), -1);
		CheckIs("hidden: not even drawn", VoxelDraw::SectionCount, 42);
		CheckIs("hidden, flags removed: drawn, Flat removed too", entryOf(5, 0x2000), palette.EntryFor(0x800));

		// Warping: 4 (twice, the second time in the drawing).
		unit.Warping = true;
		CheckIs("warping: 0x2804", entryOf(0, 0), palette.EntryFor(0x2804));
		unit.Warping = false;

		// A disguised object of the player's: slot 271 asked by both.
		house.IsInPlayerControl = true;
		HouseClass::CurrentPlayer = &house;
		unit.Masked = true;
		CheckIs("disguised: blinking flags", entryOf(0, 0), palette.EntryFor(0x2804));
		Check("disguised: asked with 0x2000, then with Alpha and the answer", unit.DisguiseAsked.size() == 2
			&& unit.DisguiseAsked[0] == 0x2000 && unit.DisguiseAsked[1] == 0x2804);
		// A TerrainPalette unit: not by DrawVoxel, and drawn through the
		// terrain palette.
		unit.DisguiseAsked.clear();
		unit.TerrainPalette = true;
		spy.Clear();
		unit.DrawVoxel(body.Get(), 3, -1, nullptr, &bounds, &where, &matrix, 900, 0, 0);
		draws = spy.Draws();
		Check("terrain palette: asked once, by the drawing", unit.DisguiseAsked.size() == 1
			&& unit.DisguiseAsked[0] == 0x2800);
		Check("terrain palette: through TerrainPaletteConvert", !draws.empty() && draws[0].Convert == other.Get()
			&& draws[0].Entry == other.EntryFor(0x2804));
		unit.TerrainPalette = false;
		unit.Masked = false;
		unit.DisguiseAsked.clear();
		house.IsInPlayerControl = false;
		HouseClass::CurrentPlayer = nullptr;

		// The Iron Curtain: its tint, then the airstrike's.
		unit.Curtained = true;
		unit.IronTintStage = 2;
		spy.Clear();
		unit.DrawVoxel(body.Get(), 3, -1, nullptr, &bounds, &where, &matrix, 900, 0, 0);
		draws = spy.Draws();
		int const tinted = unit.GetAirstrikeTintIntensity(unit.GetInvulnerabilityTintIntensity(905));
		Check("iron curtain: the tints on the flashing brightness", !draws.empty() && draws[0].Brightness == tinted
			&& tinted != 905);
		unit.Curtained = false;
		unit.IronTintStage = 0;

		// No motion data, or no body: nothing.
		spy.Clear();
		VoxelDraw::SectionCount = 42;
		unit.DrawVoxel(body.Get(false), 3, -1, nullptr, &bounds, &where, &matrix, 900, 0, 0);
		Check("no motion data: nothing", spy.Count() == 0 && VoxelDraw::SectionCount == 42);

		// The cache: stored under the key, then drawn from it.
		ObjectTypeClass::VoxelCacheLevel = 0;
		{
			IndexClass<VoxelCacheStruct *> cache;
			spy.Clear();
			unit.DrawVoxel(body.Get(), 3, 77, &cache, &bounds, &where, &matrix, 900, 0, 0);
			Check("cache: drawn the first time", spy.Count() == static_cast<std::size_t>(rows));
			VoxelCacheStruct * const entry = cache.Count() == 1 ? cache[77] : nullptr;
			Check("cache: stored under the key, at the pool's start",
				entry == reinterpret_cast<VoxelCacheStruct *>(pool.Block));
			Check("cache: the area's offset and size", entry != nullptr && entry->X == expected.Area.Offset.X
				&& entry->Y == expected.Area.Offset.Y && entry->Width == width && entry->Height == rows);
			Check("cache: the cursor past the rows", ObjectTypeClass::VoxelCacheLevel > 16 + 2 * rows);

			spy.Clear();
			VoxelDraw::SectionCount = 42;
			UnitClass::TerrainPaletteArea = RectangleStruct{};
			unit.DrawVoxel(body.Get(), 5, 77, &cache, &bounds, &where, &matrix, 900, 0, 0);
			draws = spy.Draws();
			CheckIs("cached: not drawn again", VoxelDraw::SectionCount, 42);
			CheckIs("cached: one run a row", static_cast<long long>(draws.size()), rows);
			if (!draws.empty()) {
				Check("cached: at the location moved by the offset", draws[0].Pixel.X == corner.X
					&& draws[0].Pixel.Y == corner.Y && draws[0].Convert == palette.Get());
				CheckIs("cached: the run-length entry for 0x2800", draws[0].Entry, RleEntryFor(palette, 0x2800));
				CheckIs("cached: the brightness", draws[0].Brightness, 905);
			}
			Check("cached: the terrain palette area", SameRect(UnitClass::TerrainPaletteArea,
				RectangleStruct{corner.X, corner.Y, width, rows}));

			// A type with DisableVoxelCache: no lookup, nothing stored.
			type.DisableVoxelCache = true;
			IndexClass<VoxelCacheStruct *> unused;
			int const level = ObjectTypeClass::VoxelCacheLevel;
			spy.Clear();
			unit.DrawVoxel(body.Get(), 3, 78, &unused, &bounds, &where, &matrix, 900, 0, 0);
			Check("DisableVoxelCache: drawn, not stored", spy.Count() == static_cast<std::size_t>(rows)
				&& unused.Count() == 0 && ObjectTypeClass::VoxelCacheLevel == level);
			spy.Clear();
			unit.DrawVoxel(body.Get(), 3, 77, &cache, &bounds, &where, &matrix, 900, 0, 0);
			Check("DisableVoxelCache: the cached picture not used", VoxelDraw::SectionCount == 1
				&& !spy.Draws().empty() && spy.Draws()[0].Entry == palette.EntryFor(0x2800));
			type.DisableVoxelCache = false;
		}

		// A full pool: every type's caches dropped, the pool started over
		// and the picture stored again.
		{
			IndexClass<VoxelCacheStruct *> cache;
			VoxelCacheStruct dummy{};
			// The default-constructed type is not listed by itself.
			ObjectTypeClass * const listed = &type;
			bool const wasListed = ObjectTypeClass::Array.FindItemIndex(listed) >= 0;
			if (!wasListed) {
				ObjectTypeClass::Array.AddItem(listed);
			}
			type.VoxelMainCache.Add_Index(5, &dummy);
			ObjectTypeClass::VoxelCacheLevel = pool.Size - 4;
			unit.DrawVoxel(body.Get(), 3, 80, &cache, &bounds, &where, &matrix, 900, 0, 0);
			Check("full: the type caches dropped", type.VoxelMainCache.Count() == 0);
			Check("full: stored again at the start", cache.Count() == 1
				&& cache[80] == reinterpret_cast<VoxelCacheStruct *>(pool.Block));
			// Not even an empty pool holds it: null kept under the key.
			IndexClass<VoxelCacheStruct *> none;
			pool.Size = 8;
			ObjectTypeClass::VoxelCacheLevel = 0;
			unit.DrawVoxel(body.Get(), 3, 81, &none, &bounds, &where, &matrix, 900, 0, 0);
			Check("full twice: null added", none.Count() == 1 && none.IndexTable[0].ID == 81
				&& none.IndexTable[0].Data == nullptr);
			pool.Size = savedSize;
			if (!wasListed) {
				ObjectTypeClass::Array.RemoveItem(ObjectTypeClass::Array.FindItemIndex(listed));
			}
		}

		// Sinking: the first picture sets the line, later ones are cut at
		// it (the view's top on the map is 40).
		unit.IsSinking = true;
		unit.SinkClipLine = 0;
		spy.Clear();
		unit.DrawVoxel(body.Get(), 3, -1, nullptr, &bounds, &where, &matrix, 900, 0, 0);
		CheckIs("sinking: the line at the picture's bottom", unit.SinkClipLine, 40 + corner.Y + rows);
		CheckIs("sinking: the first picture whole", static_cast<long long>(spy.Count()), rows);
		unit.SinkClipLine = static_cast<short>(40 + corner.Y + 2);
		spy.Clear();
		unit.DrawVoxel(body.Get(), 3, -1, nullptr, &bounds, &where, &matrix, 900, 0, 0);
		CheckIs("sinking: cut at the line", static_cast<long long>(spy.Count()), 2);
		// Drawn on the terrain palette surface: neither.
		unit.SinkClipLine = 0;
		UnitClass::TerrainPaletteSurface = DSurface::Temp;
		unit.DrawVoxel(body.Get(), 3, -1, nullptr, &bounds, &where, &matrix, 900, 0, 0);
		CheckIs("sinking on the terrain palette surface: no line", unit.SinkClipLine, 0);
		UnitClass::TerrainPaletteSurface = nullptr;
		unit.IsSinking = false;

		// Slot 188: TechnoClass's entry, and FootClass's through it.
		CheckIs("slot 188: Ground for a techno", unit.TechnoClass::GetZGradient(), 2);
		TechnoClass const & asTechno = unit;
		CheckIs("slot 188: the locomotor's for a foot", asTechno.GetZGradient(), 3);

		// LIBRARY Delta6 (Phobos 0.5): a section whose motion frame scales
		// it to nothing (a zero main diagonal) is not queued; gamemd
		// queues it.
		Matrix3D const frame1 = body.transforms[1];
		body.transforms[1].row[0][0] = 0.0f;
		body.transforms[1].row[1][1] = 0.0f;
		body.transforms[1].row[2][2] = 0.0f;
		unit.DrawVoxel(body.Get(), 3, -1, nullptr, &bounds, &where, &matrix, 900, 0, 0);
		CheckIs("scaled to nothing: gamemd, queued", VoxelDraw::SectionCount, 1);
		Library::Select(Library::Id::Delta6);
		unit.DrawVoxel(body.Get(), 3, -1, nullptr, &bounds, &where, &matrix, 900, 0, 0);
		CheckIs("scaled to nothing: delta6, skipped", VoxelDraw::SectionCount, 0);
		body.transforms[1] = frame1;
		unit.DrawVoxel(body.Get(), 3, -1, nullptr, &bounds, &where, &matrix, 900, 0, 0);
		CheckIs("scaled: delta6, queued", VoxelDraw::SectionCount, 1);
		Library::Clear();

		unit.Locomotor = nullptr;
		unit.Owner = nullptr;
		unit.Type = nullptr;
		UnitClass::TerrainPaletteConvert = nullptr;
		TacticalClass::Instance = savedTactical;
	}
	Drawing::VoxelTransformMatrix = savedTransform;
	Unsorted::VoxelLightSource = savedLight;
	DSurface::ViewBounds = savedView;
	HouseClass::CurrentPlayer = savedPlayer;
	ObjectTypeClass::VoxelCacheLevel = savedLevel;
	UnitClass::TerrainPaletteArea = RectangleStruct{};
}

} // namespace

int main()
{
	static World theWorld;
	world = &theWorld;
	TestDrawVoxel();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
