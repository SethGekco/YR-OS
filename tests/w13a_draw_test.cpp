// VERIFIES 0x41C090
// VERIFIES 0x4DAF10
// VERIFIES 0x4DA4E0
// VERIFIES 0x4544A0
// VERIFIES 0x73B140
// Expected values by hand from the disassembly (wave 13a): FootClass's
// drawing slots 323 and 324 and its slot 26, BuildingClass's slot 26 and
// UnitClass's slot 343. Each body is called by its qualified name. Slot
// 323 hands everything to TechnoClass::DrawObject (separately verified):
// a null shape draws nothing, a hidden object (slot 26 answers 5) asks
// once and draws nothing. Slot 324 calls TechnoClass::DrawVoxel, a seam:
// a handler records what it was handed. UnitClass's slot 343 blits
// through the real BitBlitClip (separately verified) into a 2-byte
// surface with a depth buffer, through recorder blitters; what each case
// should draw is that same BitBlitClip called by the test with the
// arguments read from the disassembly, run for run, and the blitter is
// the colour scheme's SelectPlainBlitter answer for the expected flags.
#include "w12n_common.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "convert/colorscheme.h"
#include "drawing/shapedraw.h"
#include "graphics/blitters.h"
#include "graphics/matrix3dmath.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "house/houseclass.h"
#include "lighting/lightconvertclass.h"
#include "pending/seams_lower.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

// --- the visual answers ------------------------------------------------------

// A locomotor whose draw point and visual character the test sets.
struct Legs : FakeLocomotion
{
	Point2D Draw_Point() override { return Point; }
	int Visual_Character(bool raw) override
	{
		++Asked;
		LastRaw = raw;
		return Character;
	}
	int Z_Gradient() override { return Gradient; }
	Point2D Point{0, 0};
	int Character = 0;
	int Asked = 0;
	bool LastRaw = false;
	int Gradient = 2;
};

// A vehicle whose slot 26 is scripted and counted.
struct Seen : FakeUnit
{
	int VisualCharacter(short specificOwner, HouseClass * whoIsAsking) const override
	{
		++VisualsAsked;
		LastSpecific = specificOwner;
		LastAsking = whoIsAsking;
		return Visual;
	}
	bool IsDisguised() const override { return MaskOn; }
	unsigned GetDisguiseFlags(unsigned existing) const override
	{
		++DisguiseFlagsAsked;
		LastExistingFlags = existing;
		return DisguiseFlags;
	}
	int Visual = 0;
	mutable int VisualsAsked = 0;
	mutable short LastSpecific = -1;
	mutable HouseClass * LastAsking = reinterpret_cast<HouseClass *>(1);
	bool MaskOn = false;
	unsigned DisguiseFlags = 0;
	mutable int DisguiseFlagsAsked = 0;
	mutable unsigned LastExistingFlags = 0;
};

void TestFootSlots()
{
	world->Reset();
	static UnitTypeClass type;
	HouseClass house;
	Seen unit;
	unit.Type = &type;
	unit.Owner = &house;
	Place(unit, Centre(4, 4));

	// Slot 323.
	alignas(8) unsigned char shapeBytes[0x40] = {};
	SHPStruct * const shape = reinterpret_cast<SHPStruct *>(shapeBytes);
	Point2D const at{10, 20};
	RectangleStruct const bounds{0, 0, 64, 48};
	unit.FootClass::Draw_A_SHP(nullptr, 0, &at, &bounds, 0, 0, 0, 0, true, 1000, 0, nullptr, 0, 0, 0, 0);
	Check("shape: none, not drawn (slot 26 not asked)", unit.VisualsAsked == 0);
	unit.Visual = 5;
	unit.FootClass::Draw_A_SHP(shape, 0, &at, &bounds, 0, 0, 0, 0, true, 1000, 0, nullptr, 0, 0, 0, 0);
	Check("shape: TechnoClass::DrawObject asks slot 26 once (hidden: nothing drawn)", unit.VisualsAsked == 1
		&& unit.LastSpecific == 0 && unit.LastAsking == nullptr);

	// Slot 324: the seam gets the point moved by the locomotor's draw
	// point, the matrix copied and the last two arguments swapped.
	struct Handed
	{
		TechnoClass * Self = nullptr;
		VoxelStruct const * Voxel = nullptr;
		int Frame = -1;
		int Key = -1;
		IndexClass<VoxelCacheStruct *> * Cache = nullptr;
		RectangleStruct const * Bounds = nullptr;
		Point2D Location{-1, -1};
		Point2D const * LocationPointer = nullptr;
		Matrix3D Matrix{};
		Matrix3D const * MatrixPointer = nullptr;
		int Intensity = -1;
		int Tint = -1;
		int Unknown10 = -1;
		int Calls = 0;
	} handed;
	Pending::Handler seam(0x706640, [&](TechnoClass * self, VoxelStruct const * voxel, int frame, int key,
		IndexClass<VoxelCacheStruct *> * cache, RectangleStruct const * box, Point2D const * location,
		Matrix3D const * matrix, int intensity, int tint, int unknown10) {
		++handed.Calls;
		handed.Self = self;
		handed.Voxel = voxel;
		handed.Frame = frame;
		handed.Key = key;
		handed.Cache = cache;
		handed.Bounds = box;
		handed.Location = *location;
		handed.LocationPointer = location;
		handed.Matrix = *matrix;
		handed.MatrixPointer = matrix;
		handed.Intensity = intensity;
		handed.Tint = tint;
		handed.Unknown10 = unknown10;
	});
	VoxelStruct const * const voxel = reinterpret_cast<VoxelStruct const *>(shapeBytes);
	IndexClass<VoxelCacheStruct *> * const cache = reinterpret_cast<IndexClass<VoxelCacheStruct *> *>(shapeBytes + 8);
	Matrix3D matrix;
	Matrix3D_MakeIdentity(&matrix);
	Matrix3D_Translate(&matrix, 1.0f, 2.0f, 3.0f);
	Point2D const location{100, 50};
	unit.FootClass::Draw_A_VXL(voxel, 3, 9, cache, &bounds, &location, &matrix, 700, 11, 22);
	Check("voxel: no locomotor, the point as it is", handed.Calls == 1 && handed.Self == &unit
		&& handed.Voxel == voxel && handed.Frame == 3 && handed.Key == 9 && handed.Cache == cache
		&& handed.Bounds == &bounds && handed.Location.X == 100 && handed.Location.Y == 50);
	Check("voxel: copies of the point and the matrix", handed.LocationPointer != &location
		&& handed.MatrixPointer != &matrix && SameMatrix(handed.Matrix, matrix));
	Check("voxel: intensity, then the last two swapped", handed.Intensity == 700 && handed.Tint == 22
		&& handed.Unknown10 == 11);
	Legs legs;
	legs.Point = Point2D{-7, 5};
	unit.Locomotor = &legs;
	unit.FootClass::Draw_A_VXL(voxel, 3, 9, cache, &bounds, &location, &matrix, 700, 11, 22);
	Check("voxel: moved by the locomotor's draw point", handed.Calls == 2 && handed.Location.X == 93
		&& handed.Location.Y == 55 && location.X == 100 && location.Y == 50);

	// Slot 26 of FootClass: the locomotor's character when it has one.
	static UnitTypeClass invisible;
	invisible.Invisible = true;
	FakeUnit plain;
	plain.Type = &invisible;
	plain.Owner = &house;
	plain.IsOwnedByCurrentPlayer = false;
	Place(plain, Centre(5, 5));
	Check("visual: no locomotor, TechnoClass's (an invisible type not the player's: 5)",
		plain.FootClass::VisualCharacter(0, nullptr) == 5);
	plain.Locomotor = &legs;
	legs.Character = 4;
	Check("visual: the locomotor's, asked with the flag", plain.FootClass::VisualCharacter(1, nullptr) == 4
		&& legs.Asked == 1 && legs.LastRaw);
	legs.Character = 0;
	Check("visual: the locomotor's 0, TechnoClass's", plain.FootClass::VisualCharacter(0, nullptr) == 5
		&& legs.Asked == 2 && !legs.LastRaw);
	// Only the VARIANT_BOOL's dword being non-zero counts.
	plain.FootClass::VisualCharacter(static_cast<short>(0x100), nullptr);
	Check("visual: a high byte alone is set", legs.LastRaw);
	plain.Locomotor = nullptr;
	unit.Locomotor = nullptr;
}

// --- 0x4544A0 ---------------------------------------------------------------

struct Building : FakeBuilding
{
	bool IsSensorVisibleToPlayer() const override { return SensorVisible; }
	bool SensorVisible = false;
};

void TestBuildingVisual()
{
	world->Reset();
	static BuildingTypeClass type;
	type.Strength = 100;
	HouseClass mine;
	HouseClass friendly;
	mine.ArrayIndex = 0;
	friendly.ArrayIndex = 1;
	Building building;
	building.Type = &type;
	building.Owner = &mine;
	Place(building, Centre(6, 6));
	auto const visual = [&](short specific, HouseClass * asking) {
		return building.BuildingClass::VisualCharacter(specific, asking);
	};

	building.Translucency = 0;
	type.Invisible = true;
	building.IsOwnedByCurrentPlayer = false;
	Check("building visual: not translucent, TechnoClass's (invisible: 5)", visual(0, nullptr) == 5);
	type.Invisible = false;
	Check("building visual: not translucent, TechnoClass's (0)", visual(0, nullptr) == 0);
	int const levels[6][2] = {{1, 1}, {5, 1}, {6, 2}, {10, 2}, {-3, 1}, {-128, 1}};
	for (auto const & level : levels) {
		building.Translucency = static_cast<char>(level[0]);
		char what[64];
		std::snprintf(what, sizeof what, "building visual: translucency %d", level[0]);
		Check(what, visual(1, nullptr) == level[1]);
	}

	building.Translucency = 11;
	Check("building visual: hidden, asked for nobody: 5", visual(1, nullptr) == 5);
	CellClass & cell = world->At(6, 6);
	cell.SensorsOfHouses[1] = 0;
	Check("building visual: hidden, not sensed by the house asking: 5", visual(1, &friendly) == 5);
	cell.SensorsOfHouses[1] = 2;
	Check("building visual: hidden, sensed: 3", visual(1, &friendly) == 3);
	void * const savedWindow = Game::hWnd;
	Game::hWnd = nullptr;
	Check("building visual: only the flag's low byte is read (0x100: as for the player, no window: 3)",
		visual(static_cast<short>(0x100), &friendly) == 3);
	cell.SensorsOfHouses[1] = 0;

	int const savedMode = SessionClass::Instance.GameMode;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	building.IsOwnedByCurrentPlayer = true;
	Check("building visual: the player's own: 3", visual(0, nullptr) == 3);
	building.IsOwnedByCurrentPlayer = false;
	building.SensorVisible = true;
	Check("building visual: seen by the player's sensors: 3", visual(0, nullptr) == 3);
	building.SensorVisible = false;
	Game::hWnd = nullptr;
	Check("building visual: no window: 3", visual(0, nullptr) == 3);
	Game::hWnd = &building;
	SessionClass::Instance.GameMode = 0;
	Check("building visual: a campaign: 5", visual(0, nullptr) == 5);
	SessionClass::Instance.GameMode = 1;
	HouseClass::CurrentPlayer = nullptr;
	Check("building visual: no player: 5", visual(0, nullptr) == 5);
	HouseClass::CurrentPlayer = &friendly;
	mine.Allies = 0;
	friendly.Allies = 0;
	Check("building visual: not allied: 5", visual(0, nullptr) == 5);
	friendly.Allies = 1u << 0;
	Check("building visual: allied one way: 5", visual(0, nullptr) == 5);
	mine.Allies = 1u << 1;
	Check("building visual: allied both ways: 3", visual(0, nullptr) == 3);
	Game::hWnd = savedWindow;
	SessionClass::Instance.GameMode = savedMode;
	HouseClass::CurrentPlayer = savedPlayer;
	building.Translucency = 0;
	Retire(building);
}

// --- 0x73B140 ---------------------------------------------------------------

struct Run
{
	int Index;
	void * Dst;
	unsigned char * Src;
	int Len;
	int Z;
	unsigned short * ZBuf;
	int Alvl;
	int Warp;
	unsigned short Tint;
	bool operator==(Run const & o) const
	{
		return Index == o.Index && Dst == o.Dst && Src == o.Src && Len == o.Len && Z == o.Z && ZBuf == o.ZBuf
			&& Alvl == o.Alvl && Warp == o.Warp && Tint == o.Tint;
	}
};

std::vector<Run> runs;

struct Recorder final : Blitter
{
	explicit Recorder(int index = -1) : Index(index) {}
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf, unsigned short *,
		int alvl, int warp) override
	{
		runs.push_back(Run{Index, dst, src, len, zval, zbuf, alvl, warp, 0});
	}
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short *, int alvl, int warp, unsigned short tint) override
	{
		runs.push_back(Run{Index, dst, src, len, zval, zbuf, alvl, warp, tint});
	}
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf, unsigned short *,
		int alvl) override
	{
		runs.push_back(Run{Index, dst, src, len, zval, zbuf, alvl, -1, 0});
	}
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short *, int alvl, unsigned short tint) override
	{
		runs.push_back(Run{Index, dst, src, len, zval, zbuf, alvl, -1, tint});
	}
	int Index;
};

// One piece BitBlitClip is expected to draw.
struct Piece
{
	RectangleStruct To;
	RectangleStruct From;
	int ZAdjust;
	int ZGradient;
};

void TestUnitDraw()
{
	world->Reset();
	// The palette: a LightConvertClass without its own blitters, whose
	// fifty plain entries are numbered recorders.
	BytePalette const palette{};
	BSurface screen(1, 1, 2, nullptr);
	LightConvertClass light(&palette, &palette, &screen, 1000, 1000, 1000, true, nullptr, 1);
	std::vector<Recorder> recorders;
	recorders.reserve(50);
	for (int i = 0; i < 50; ++i) {
		recorders.emplace_back(i);
	}
	for (int i = 0; i < 50; ++i) {
		light.Blitters[i] = &recorders[i];
	}
	int const scheme = ColorScheme::Array.Count;
	ColorScheme * const colours = new ColorScheme();
	colours->LightConvert = &light;
	auto const blitterOf = [&](unsigned flags) {
		return static_cast<Recorder *>(light.SelectPlainBlitter(static_cast<BlitterFlags>(flags)))->Index;
	};

	BSurface dest(128, 96, 2, nullptr);
	BSurface temp(64, 64, 2, nullptr);
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Temp = &temp;
	ZBuffer depth(RectangleStruct{0, 0, 128, 96});
	ZBuffer * const savedDepth = ZBuffer::Instance;
	ZBuffer::Instance = &depth;
	RectangleStruct const savedArea = UnitClass::TerrainPaletteArea;
	UnitClass::TerrainPaletteArea = RectangleStruct{10, 8, 20, 30};
	RectangleStruct const clip{0, 0, 128, 96};
	RectangleStruct const tempRect{0, 0, 64, 64};
	Point2D const location{200, 150};
	// TerrainPaletteArea moved to the point less 128 each way.
	RectangleStruct const to{10 - 128 + 200, 150 - 128 + 8, 20, 30};

	static UnitTypeClass type;
	HouseClass house;
	house.ColorSchemeIndex = scheme;
	Seen unit;
	unit.Type = &type;
	unit.Owner = &house;
	Place(unit, Centre(4, 4));
	Legs legs;
	legs.Gradient = 1;
	unit.Locomotor = &legs;
	unit.ZAdjustment = -7;
	CellClass & cell = world->At(4, 4);
	cell.AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped);

	auto const expect = [&](std::initializer_list<Piece> pieces, int index, int brightness, int tint) {
		std::vector<Run> got;
		got.swap(runs);
		for (Piece const & piece : pieces) {
			Drawing::BitBlitClip(&dest, &clip, &piece.To, &temp, &tempRect, &piece.From, &recorders[index],
				piece.ZAdjust, piece.ZGradient, brightness, tint, 0);
		}
		std::vector<Run> wanted;
		wanted.swap(runs);
		return !got.empty() && got == wanted;
	};
	RectangleStruct const area = UnitClass::TerrainPaletteArea;

	Check("unit draw: not shrouded (set up)", !cell.IsShrouded());
	unit.UnitClass::DrawObject(&dest, location, clip, 600, 0x10005);
	Check("unit draw: plain, the locomotor's gradient, slot 187's depth, 0x2800", expect({{to, area, -7, 1}},
		blitterOf(0x2800), 600, 0x10005));
	Check("unit draw: slot 26 asked for nobody", unit.VisualsAsked == 1 && unit.LastSpecific == 0
		&& unit.LastAsking == nullptr);

	struct Case
	{
		int Visual;
		int Cloak;
		unsigned Flags;
	};
	Case const cases[] = {{1, 0, 0x2802}, {2, 0, 0x2804}, {3, 0, 0x2804}, {4, 0, 0x280A}, {4, 3, 0x280C}, {5, 0, 0x2800},
		{0, 0, 0x2800}};
	for (Case const & c : cases) {
		unit.Visual = c.Visual;
		unit.CloakProgress.Value = c.Cloak;
		unit.UnitClass::DrawObject(&dest, location, clip, 600, 0x10005);
		char what[80];
		std::snprintf(what, sizeof what, "unit draw: visual %d, cloak %d: flags %#x", c.Visual, c.Cloak, c.Flags);
		Check(what, expect({{to, area, -7, 1}}, blitterOf(c.Flags), 600, 0x10005));
	}
	unit.Visual = 0;
	unit.CloakProgress.Value = 0;
	unit.BeingWarpedOut = true;
	unit.UnitClass::DrawObject(&dest, location, clip, 600, 0x10005);
	Check("unit draw: warping out adds 4", expect({{to, area, -7, 1}}, blitterOf(0x2804), 600, 0x10005));
	unit.BeingWarpedOut = false;

	// A disguised unit of the player's: slot 271's flags.
	int const savedMode = SessionClass::Instance.GameMode;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	SessionClass::Instance.GameMode = 1;
	HouseClass::CurrentPlayer = &house;
	unit.MaskOn = true;
	unit.DisguiseFlags = 0x2802;
	unit.UnitClass::DrawObject(&dest, location, clip, 600, 0x10005);
	Check("unit draw: the player's disguised unit, slot 271's flags", unit.DisguiseFlagsAsked == 1
		&& unit.LastExistingFlags == 0x2800 && expect({{to, area, -7, 1}}, blitterOf(0x2802), 600, 0x10005));
	HouseClass::CurrentPlayer = nullptr;
	unit.UnitClass::DrawObject(&dest, location, clip, 600, 0x10005);
	Check("unit draw: someone else's disguised unit, not asked", unit.DisguiseFlagsAsked == 1
		&& expect({{to, area, -7, 1}}, blitterOf(0x2800), 600, 0x10005));
	unit.MaskOn = false;
	SessionClass::Instance.GameMode = savedMode;
	HouseClass::CurrentPlayer = savedPlayer;

	// A shrouded cell: no tint.
	cell.AltFlags &= ~static_cast<unsigned>(AltCellFlag::Mapped);
	Check("unit draw: shrouded (set up)", cell.IsShrouded());
	unit.UnitClass::DrawObject(&dest, location, clip, 600, 0x10005);
	Check("unit draw: shrouded, tint 0", expect({{to, area, -7, 1}}, blitterOf(0x2800), 600, 0));
	cell.AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped);

	// Too big for a bridge, heading somewhere, linked to a weapons
	// factory: two pieces.
	static BuildingTypeClass factoryType;
	factoryType.Strength = 100;
	FakeBuilding factory;
	factory.Type = &factoryType;
	unit.RadioLinks.Items[0] = &factory;
	unit.Destination = &world->At(8, 8);
	type.TooBigToFitUnderBridge = true;
	unit.UnitClass::DrawObject(&dest, location, clip, 600, 0x10005);
	Check("unit draw: not a weapons factory, one piece", expect({{to, area, -7, 1}}, blitterOf(0x2800), 600,
		0x10005));
	factoryType.WeaponsFactory = true;
	unit.UnitClass::DrawObject(&dest, location, clip, 600, 0x10005);
	RectangleStruct const topTo{to.X, to.Y, 20, 14};
	RectangleStruct const topFrom{10, 8, 20, 14};
	RectangleStruct const lowTo{to.X, to.Y + 14, 20, 16};
	RectangleStruct const lowFrom{10, 8 + 14, 20, 16};
	Check("unit draw: two pieces, all but 16 rows at depth - 5 on gradient 0, then 16 rows on gradient 2",
		expect({{topTo, topFrom, -12, 0}, {lowTo, lowFrom, -7, 2}}, blitterOf(0x2800), 600, 0x10005));
	Check("unit draw: the area is left alone", UnitClass::TerrainPaletteArea.Height == 30
		&& UnitClass::TerrainPaletteArea.Y == 8);
	unit.Destination = nullptr;
	unit.UnitClass::DrawObject(&dest, location, clip, 600, 0x10005);
	Check("unit draw: not heading anywhere, one piece", expect({{to, area, -7, 1}}, blitterOf(0x2800), 600,
		0x10005));
	unit.Destination = &world->At(8, 8);
	UnitClass::TerrainPaletteArea.Height = 16;
	unit.UnitClass::DrawObject(&dest, location, clip, 600, 0x10005);
	RectangleStruct const shortTo{to.X, to.Y, 20, 16};
	RectangleStruct const shortArea{10, 8, 20, 16};
	Check("unit draw: an area of 16 rows or fewer, one piece", expect({{shortTo, shortArea, -7, 1}},
		blitterOf(0x2800), 600, 0x10005));
	UnitClass::TerrainPaletteArea.Height = 30;
	type.TooBigToFitUnderBridge = false;
	factoryType.WeaponsFactory = true;
	unit.UnitClass::DrawObject(&dest, location, clip, 600, 0x10005);
	Check("unit draw: not too big, one piece", expect({{to, area, -7, 1}}, blitterOf(0x2800), 600, 0x10005));
	unit.Destination = nullptr;
	unit.RadioLinks.Items[0] = nullptr;
	Retire(factory);

	unit.Locomotor = nullptr;
	for (int i = 0; i < 50; ++i) {
		light.Blitters[i] = nullptr;
	}
	colours->LightConvert = nullptr;
	DSurface::Temp = savedTemp;
	ZBuffer::Instance = savedDepth;
	UnitClass::TerrainPaletteArea = savedArea;
}

} // namespace

int main()
{
	world = new World;
	TestFootSlots();
	TestBuildingVisual();
	TestUnitDraw();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
