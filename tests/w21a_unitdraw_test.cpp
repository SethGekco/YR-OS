// UnitClass's voxel picture and DrawIt (wave 21a, foundation pass).
//
// DrawAsVXL (slot 341): the body composed on TerrainPaletteSurface about
// (128, 128) with the locomotor's draw matrix through the voxel camera,
// the cache key the locomotor starts (0 once VPLRead, else -1) with the
// body frame's low five bits, a NoSpawnAlt type's WO voxel under key bit
// 16, a barrel on a turretless body (turned against the body's Y rotation,
// moved to weapon 0's FLH, no flags), a turret with its barrel before or
// after it by the turret's quarter (a multi-turret type's charger turret
// and barrel, its number at bit 24 of the key; both cached: the
// locomotor's matrix as it is), DrawObject (flashing, Iron Curtain and
// berzerk colours, half as bright deactivated, cut at the sinking line or
// setting it), the canvas filled and the screen put back, and the key
// the shadow matrix is asked under (the locomotor's part with the shadow
// point's Y less 16, the part alone for a BalloonHover, tracked or
// wheeled type; none while sinking).
//
// DrawIt (slot 69): nothing while hidden or deploying; the selectable
// entry (14 lower on a carryall, 1 higher for +0x6B4); the light (the
// cell's, 500 less on a DrawDarkenIfInAir cell unless in the air, four
// times the ambient level more on a bridge, plus ExtraUnitLight); voxels
// or a shape (none in a tunnel or for a voxel type without a body), a
// harvester unloading drawn as its UnloadingClass for the moment, the ore
// gathering animation's depth asked only for a harvester harvesting at
// rest.
//
// Expected values by hand from the disassembly of 0x73B470 and 0x73CEC0;
// the turret and barrel matrices are built by the test from the converted
// (separately verified) Matrix3D operations in the order the disassembly
// applies them. Slots 281, 254, 187, 324, 341, 342 and 343 are scripted.
// The shadow's place and the flag (FLAGFLY.SHP, not loaded here) are not
// observed.
// VERIFIES 0x73B470
// VERIFIES 0x73CEC0
#include "w12n_common.h"

#include "drawing/drawing.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/matrix3d.h"
#include "graphics/matrix3dmath.h"
#include "graphics/motlib.h"
#include "graphics/surface.h"
#include "graphics/voxlib.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"
#include "spawn/spawnmanagerclass.h"
#include "tactical/tacticalclass.h"
#include "types/technotypeclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

constexpr double Step = -0.19634954084936207;

// The composing surface: its rectangle (0, 0, 200, 150); fills recorded.
struct Canvas : BSurface
{
	Canvas() : BSurface(200, 150, 1, nullptr) {}
	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		++Fills;
		LastFill = rect;
		LastColor = color;
		return true;
	}
	int Fills = 0;
	RectangleStruct LastFill{};
	unsigned LastColor = 1;
};

struct Asked
{
	char Kind = '?'; // V Draw_A_VXL, O DrawObject, X DrawAsVXL, S DrawAsSHP
	VoxelStruct const * Voxel = nullptr;
	int Frame = -9;
	int Key = -9;
	IndexClass<VoxelCacheStruct *> * Cache = nullptr;
	RectangleStruct Bounds{};
	Point2D Location{};
	Matrix3D Matrix{};
	int Brightness = -9;
	int Tint = -9;
	int Unknown10 = -9;
	Surface * Target = nullptr;
	Surface * Temp = nullptr;
	bool TerrainPalette = false;
	RectangleStruct Area{};
	UnitTypeClass * Type = nullptr;
};

std::vector<Asked> draws;

// The area the test's Draw_A_VXL leaves in TerrainPaletteArea.
RectangleStruct const grown{10, 20, 30, 40};

// A locomotor whose draw matrix (and the key it leaves), shadow matrix,
// shadow point and motion the test sets.
struct Legs : FakeLocomotion
{
	Matrix3D OPENYR_SYSTEM_CALL Draw_Matrix(VoxelIndexKey * key) override
	{
		KeysIn.push_back(key->Value);
		if (KeyOut != -2) {
			key->Value = KeyOut;
		}
		return Matrix;
	}
	Matrix3D OPENYR_SYSTEM_CALL Shadow_Matrix(VoxelIndexKey * key) override
	{
		ShadowKeys.push_back(key->Value);
		return Shadow;
	}
	Point2D OPENYR_SYSTEM_CALL Shadow_Point() override
	{
		++ShadowPoints;
		return ShadowAt;
	}
	bool OPENYR_SYSTEM_CALL Is_To_Have_Shadow() override { return false; }
	bool OPENYR_SYSTEM_CALL Is_Moving_Now() override
	{
		++MovingAsked;
		return Moving;
	}
	Matrix3D Matrix{};
	Matrix3D Shadow{};
	int KeyOut = -2; // -2: the key left alone
	std::vector<int> KeysIn;
	std::vector<int> ShadowKeys;
	Point2D ShadowAt{3, 21};
	int ShadowPoints = 0;
	bool Moving = false;
	int MovingAsked = 0;
};

struct Painted : Vehicle
{
	WeaponStruct * GetWeapon(int index) override
	{
		++WeaponsAsked;
		(void)index;
		return &Weapon;
	}
	int GetFlashingIntensity(int currentIntensity) const override { return currentIntensity + 5; }
	int GetZAdjustment() const override
	{
		++DepthsAsked;
		return 7;
	}
	int VisualCharacter(short, HouseClass *) const override { return Visual; }
	void Draw_A_VXL(VoxelStruct const * voxel, int frame, int key, IndexClass<VoxelCacheStruct *> * cache,
		RectangleStruct const * bounds, Point2D const * location, Matrix3D const * matrix, int intensity, int tint,
		int unknown10) override
	{
		Asked d = Now('V');
		d.Voxel = voxel;
		d.Frame = frame;
		d.Key = key;
		d.Cache = cache;
		d.Bounds = *bounds;
		d.Location = *location;
		d.Matrix = *matrix;
		d.Brightness = intensity;
		d.Tint = tint;
		d.Unknown10 = unknown10;
		draws.push_back(d);
		UnitClass::TerrainPaletteArea = grown;
	}
	using UnitClass::DrawObject;
	void DrawObject(Surface * surface, Point2D location, RectangleStruct bounds, int brightness, int tint) override
	{
		Asked d = Now('O');
		d.Target = surface;
		d.Location = location;
		d.Bounds = bounds;
		d.Brightness = brightness;
		d.Tint = tint;
		draws.push_back(d);
	}
	void DrawAsVXL(Point2D location, RectangleStruct bounds, int brightness, int tint) override
	{
		if (RealVoxel) {
			UnitClass::DrawAsVXL(location, bounds, brightness, tint);
			return;
		}
		Asked d = Now('X');
		d.Location = location;
		d.Bounds = bounds;
		d.Brightness = brightness;
		d.Tint = tint;
		draws.push_back(d);
	}
	void DrawAsSHP(Point2D location, RectangleStruct bounds, int brightness, int tint) override
	{
		Asked d = Now('S');
		d.Location = location;
		d.Bounds = bounds;
		d.Brightness = brightness;
		d.Tint = tint;
		draws.push_back(d);
	}
	Asked Now(char kind) const
	{
		Asked d;
		d.Kind = kind;
		d.Temp = DSurface::Temp;
		d.TerrainPalette = TerrainPalette;
		d.Area = UnitClass::TerrainPaletteArea;
		d.Type = Type;
		return d;
	}
	WeaponStruct Weapon{};
	int WeaponsAsked = 0;
	mutable int DepthsAsked = 0;
	int Visual = 0;
	bool RealVoxel = true;
};

bool SameRect(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

bool SameMatrix(Matrix3D const & a, Matrix3D const & b)
{
	return std::memcmp(&a, &b, sizeof(Matrix3D)) == 0;
}

void Face(FacingClass & facing, unsigned short raw)
{
	facing.DesiredFacing = DirStruct{raw, 0};
	facing.StartFacing = DirStruct{raw, 0};
	facing.ROT = DirStruct{0, 0};
}

Matrix3D Camera(Matrix3D const & matrix)
{
	Matrix3D camera;
	Matrix3D product;
	Matrix3D_MatrixMultiply(&product, GetVoxelDefaultMatrix(&camera), &matrix);
	return product;
}

// A matrix with something in every place.
Matrix3D Sample(float base)
{
	Matrix3D m{};
	for (int r = 0; r < 3; ++r) {
		for (int c = 0; c < 4; ++c) {
			m.row[r][c] = base + static_cast<float>(r * 4 + c) * 0.25f;
		}
	}
	return m;
}

// Stand-ins for voxel bodies: only compared with null.
unsigned char bodies[8];
VoxLib * Body(int i)
{
	return reinterpret_cast<VoxLib *>(&bodies[i]);
}

struct Rig
{
	Rig()
	{
		Motion.FrameCount = 4;
		TurretMotion.FrameCount = 5;
		Type.MainVoxel.VXL = Body(0);
		Type.MainVoxel.HVA = &Motion;
		Unit.Type = &Type;
		Unit.Locomotor = &Loco;
	}
	MotLib Motion;
	MotLib TurretMotion;
	HouseClass House;
	HouseTypeClass Country;
	UnitTypeClass Type;
	UnitTypeClass Unloader;
	Painted Unit;
	Legs Loco;
	Canvas Paper;
	BSurface Screen{64, 64, 1, nullptr};
};

Point2D const Location{20, 30};
RectangleStruct const Bounds{1, 2, 300, 200};
RectangleStruct const Whole{0, 0, 200, 150};

void Arm(Rig & r)
{
	world->Reset();
	Unsorted::VPLRead = false;
	UnitTypeClass & t = r.Type;
	t.Turret = false;
	t.Voxel = true;
	t.TurretOffset = 0;
	t.TurretVoxel = VoxelStruct{};
	t.BarrelVoxel = VoxelStruct{};
	t.NoSpawnAlt = false;
	t.IsGattling = false;
	t.TurretCount = 0;
	t.SpeedType = 0;
	t.BalloonHover = false;
	t.HunterSeeker = false;
	t.UnloadingClass = nullptr;
	t.Harvester = false;
	t.ShadowIndex = 0;
	r.House.ArrayIndex = 0;
	r.House.Type = &r.Country;
	r.House.IsHumanPlayer = true;
	HouseClass::CurrentPlayer = &r.House; // the player's own: seen clearly
	Painted & u = r.Unit;
	u.Type = &t;
	u.Owner = &r.House;
	u.Locomotor = &r.Loco;
	Place(u, Centre(5, 5));
	u.WalkedFramesSoFar = 7; // 7 % 4: body frame 3
	u.TurretAnimFrame = 13;
	u.Deployed = false;
	u.CurrentTurretNumber = -1;
	u.SpawnManager = nullptr;
	u.SinkClipLine = 0;
	u.IsSinking = false;
	u.Berzerk = false;
	u.Deactivated = false;
	u.IronCurtainTimer = CDTimerClass{};
	u.IsOnCarryall = false;
	u.OnBridge = false;
	u.Height = 0;
	u.TerrainPalette = false;
	u.Weapon.FLH = CoordStruct{24, 0, 40};
	u.Visual = 0;
	u.RealVoxel = true;
	Face(u.PrimaryFacing, 0);
	Face(u.SecondaryFacing, 0x4000);
	Face(u.BarrelFacing, 0x1000);
	r.Loco.Matrix = Sample(1.0f);
	r.Loco.Shadow = Sample(2.0f);
	r.Loco.KeyOut = -2;
	r.Loco.KeysIn.clear();
	r.Loco.ShadowKeys.clear();
	r.Loco.ShadowPoints = 0;
	r.Paper.Fills = 0;
	UnitClass::TerrainPaletteSurface = &r.Paper;
	UnitClass::TerrainPaletteArea = RectangleStruct{1, 2, 3, 4};
	DSurface::Temp = &r.Screen;
	draws.clear();
}

void Draw(Rig & r)
{
	r.Unit.DrawAsVXL(Location, Bounds, 900, 4);
}

// ---- DrawAsVXL: the body and the copy to the screen ---------------------

void TestBody(Rig & r)
{
	Arm(r);
	Draw(r);
	RectangleStruct const empty{InitialValues::g_b1cfa8, InitialValues::g_b1cfac, InitialValues::g_b1cfb0,
		InitialValues::g_b1cfb4};
	Check("a body: one voxel, then DrawObject", draws.size() == 2 && draws[0].Kind == 'V' && draws[1].Kind == 'O');
	if (draws.size() == 2) {
		Asked const & b = draws[0];
		Check("the body: MainVoxel, frame 7 % 4, key -1 (no VPLRead), the main cache",
			b.Voxel == &r.Type.MainVoxel && b.Frame == 3 && b.Key == -1 && b.Cache == &r.Type.VoxelMainCache);
		Check("...on the canvas's rectangle about (128, 128), through the voxel camera",
			SameRect(b.Bounds, Whole) && b.Location == (Point2D{128, 128}) && SameMatrix(b.Matrix, Camera(r.Loco.Matrix)));
		Check("...brightness 900, 0x2800 in the tint's place, 0", b.Brightness == 900 && b.Tint == 0x2800 && b.Unknown10 == 0);
		Check("...on the canvas, TerrainPalette set, the area emptied", b.Temp == &r.Paper && b.TerrainPalette
			&& SameRect(b.Area, empty));
		Asked const & o = draws[1];
		Check("DrawObject: to the screen at the location within the bounds, flashing (+5), the tint",
			o.Target == &r.Screen && o.Location == Location && SameRect(o.Bounds, Bounds) && o.Brightness == 905
				&& o.Tint == 4 && o.Temp == &r.Paper);
	}
	Check("the locomotor asked for key -1", r.Loco.KeysIn.size() == 1 && r.Loco.KeysIn[0] == -1);
	Check("then the screen back, TerrainPalette cleared, the drawn area filled with 0",
		DSurface::Temp == &r.Screen && !r.Unit.TerrainPalette && r.Paper.Fills == 1 && SameRect(r.Paper.LastFill, grown)
			&& r.Paper.LastColor == 0);
	// The shadow's key: (-1 >> 5) & 0x3FF, then the shadow point's Y less
	// 16 (21 - 16 = 5) in the low five bits.
	Check("the shadow: key 0x3FF << 5 | 5; the shadow point asked three times",
		r.Loco.ShadowKeys.size() == 1 && r.Loco.ShadowKeys[0] == ((0x3FF << 5) | 5) && r.Loco.ShadowPoints == 3);

	// VPLRead: the locomotor gets key 0 and leaves 0x15.
	Arm(r);
	Unsorted::VPLRead = true;
	r.Loco.KeyOut = 0x15;
	Draw(r);
	Check("VPLRead: key 0 asked; 0x15 << 5 | 3 drawn under", r.Loco.KeysIn.size() == 1 && r.Loco.KeysIn[0] == 0
		&& draws.size() == 2 && draws[0].Key == ((0x15 << 5) | 3));
	Check("...the shadow's key 0x15 << 5 | 5", r.Loco.ShadowKeys.size() == 1 && r.Loco.ShadowKeys[0] == ((0x15 << 5) | 5));

	// A wheeled type: the shadow matrix asked under the locomotor's part
	// alone (the marking on the ground and the drop above it come after,
	// on the key handed to DrawLocomotorShadow, not observed); its shadow
	// point asked only for the point.
	Arm(r);
	Unsorted::VPLRead = true;
	r.Loco.KeyOut = 0x15;
	r.Type.SpeedType = 2;
	Draw(r);
	Check("wheeled: the shadow matrix asked under 0x15; the shadow point twice",
		r.Loco.ShadowKeys.size() == 1 && r.Loco.ShadowKeys[0] == 0x15 && r.Loco.ShadowPoints == 2);
	Arm(r);
	Unsorted::VPLRead = true;
	r.Loco.KeyOut = 0x15;
	r.Type.BalloonHover = true;
	r.Unit.Height = 10;
	Draw(r);
	Check("BalloonHover: the same", r.Loco.ShadowKeys.size() == 1 && r.Loco.ShadowKeys[0] == 0x15
		&& r.Loco.ShadowPoints == 2);

	// Frames: none in the body's motion data.
	Arm(r);
	r.Unit.WalkedFramesSoFar = 8;
	Draw(r);
	Check("8 % 4: body frame 0", draws.size() == 2 && draws[0].Frame == 0);

	// No canvas or no locomotor: a fault and a COM error in the executable
	// (FIX UnitVoxelNoCanvas, which draws nothing): only under Fixes.
	if constexpr (Fixes::Enabled) {
		Arm(r);
		UnitClass::TerrainPaletteSurface = nullptr;
		Draw(r);
		Check("no TerrainPaletteSurface: nothing", draws.empty() && DSurface::Temp == &r.Screen);
		Arm(r);
		r.Unit.Locomotor = nullptr;
		Draw(r);
		Check("no locomotor: nothing", draws.empty() && r.Paper.Fills == 0);
	}
}

void TestAlternate(Rig & r)
{
	Arm(r);
	Unsorted::VPLRead = true;
	r.Loco.KeyOut = 0x15;
	r.Type.NoSpawnAlt = true;
	r.Type.TurretVoxel.VXL = Body(1);
	// The spawn manager is asked unchecked (FIX UnitVoxelNoSpawnManager):
	// one with no spawn docked.
	SpawnManagerClass spawns;
	r.Unit.SpawnManager = &spawns;
	Draw(r);
	Check("NoSpawnAlt, no spawn docked: the WO voxel (TurretVoxel), key bit 16, the main cache",
		draws.size() == 2 && draws[0].Voxel == &r.Type.TurretVoxel && draws[0].Key == (0x10000 | (0x15 << 5) | 3)
			&& draws[0].Cache == &r.Type.VoxelMainCache);
	r.Unit.SpawnManager = nullptr;
	if constexpr (Fixes::Enabled) {
		Arm(r);
		Unsorted::VPLRead = true;
		r.Loco.KeyOut = 0x15;
		r.Type.NoSpawnAlt = true;
		r.Type.TurretVoxel.VXL = Body(1);
		Draw(r);
		Check("NoSpawnAlt, no spawn manager: the WO voxel as well", draws.size() == 2
			&& draws[0].Voxel == &r.Type.TurretVoxel && draws[0].Key == (0x10000 | (0x15 << 5) | 3));
	}
}

// ---- A barrel on a turretless body --------------------------------------

void TestBarrel(Rig & r)
{
	Arm(r);
	Unsorted::VPLRead = true;
	r.Loco.KeyOut = 0x15;
	r.Type.BarrelVoxel.VXL = Body(2);
	r.Type.BarrelVoxel.HVA = &r.TurretMotion;
	Draw(r);
	// The barrel: BarrelFacing 0x1000 is (4 + 1) / 2 = 2 of 32, from east
	// -6; the body's Y rotation subtracted, negated; FLH X 24, Z 40 scaled.
	Matrix3D m = r.Loco.Matrix;
	double const pitch = FPU::Chop_Multiply(-6.0, Step);
	Matrix3D_RotateY(&m, FPU::Chop_To_Float(-FPU::Chop_Subtract(pitch, Matrix3D_GetYRotation(&m))));
	float const x = FPU::Chop_To_Float(FPU::Chop_Multiply(24.0, InitialValues::g_b1d008));
	float const z = FPU::Chop_To_Float(FPU::Chop_Multiply(40.0, InitialValues::g_b1d008));
	Matrix3D_Translate(&m, x, 0.0f, z);
	// The key: Secondary 0x4000 is (16 + 1) / 2 = 8; no TurretOffset clears
	// bits 5 to 9 (0x2A3 -> 0x008); the turret frame 3 at bit 16.
	Check("body, barrel, DrawObject", draws.size() == 3 && draws[1].Kind == 'V' && draws[2].Kind == 'O');
	if (draws.size() == 3) {
		Asked const & b = draws[1];
		Check("the barrel: BarrelVoxel, the body frame, key 0x30008, the barrel cache, no flags",
			b.Voxel == &r.Type.BarrelVoxel && b.Frame == 3 && b.Key == 0x30008 && b.Cache == &r.Type.VoxelTurretBarrelCache
				&& b.Tint == 0 && b.Brightness == 900 && SameRect(b.Bounds, Whole));
		Check("...turned and moved to the muzzle", SameMatrix(b.Matrix, Camera(m)));
	}
	Check("weapon 0 asked twice", r.Unit.WeaponsAsked >= 2);

	Arm(r);
	Unsorted::VPLRead = true;
	r.Loco.KeyOut = 0x15;
	r.Type.BarrelVoxel.VXL = Body(2);
	r.Type.BarrelVoxel.HVA = &r.TurretMotion;
	r.Type.TurretOffset = 16;
	Draw(r);
	Check("with a TurretOffset: the locomotor's bits kept (0x302A8)", draws.size() == 3 && draws[1].Key == 0x302A8);

	Arm(r);
	r.Type.BarrelVoxel.VXL = Body(2);
	Draw(r);
	Check("a barrel without motion data: not drawn", draws.size() == 2);
}

// ---- A turret -----------------------------------------------------------

// The turret's and the barrel's matrices as the disassembly builds them.
void Expected(Matrix3D const & start, int turretOffset, int turretDir, int bodyDir, int pitchDir, Matrix3D & turret,
	Matrix3D & barrel)
{
	Matrix3D m = start;
	Matrix3D_TranslateX(&m, FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(turretOffset), InitialValues::g_b1d008)));
	Matrix3D_RotateZ(&m, FPU::Chop_To_Float(FPU::Chop_Subtract(FPU::Chop_Multiply(static_cast<double>(turretDir), Step),
		FPU::Chop_Multiply(static_cast<double>(bodyDir), Step))));
	Vector3D<float> const pivot(m.row[0][3], m.row[1][3], m.row[2][3]);
	Matrix3D b = m;
	Vector3D<float> const back(-pivot.X, -pivot.Y, -pivot.Z);
	Matrix3D_TranslateVector(&b, &back);
	Matrix3D_RotateY(&b, FPU::Chop_To_Float(-FPU::Chop_Multiply(static_cast<double>(pitchDir), Step)));
	Matrix3D_TranslateVector(&b, &pivot);
	turret = Camera(m);
	barrel = Camera(b);
}

// LIBRARY Delta6 turret recoil (Phobos 0.5): Expected with the turret
// pushed back along its facing and the barrel about the turret's pivot
// before its pitch (as gamemd draws a building's).
void Expected_Recoil(Matrix3D const & start, int turretOffset, int turretDir, int bodyDir, int pitchDir, float turretBack,
	float barrelBack, Matrix3D & turret, Matrix3D & barrel)
{
	Matrix3D m = start;
	Matrix3D_TranslateX(&m, FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(turretOffset), InitialValues::g_b1d008)));
	Matrix3D_RotateZ(&m, FPU::Chop_To_Float(FPU::Chop_Subtract(FPU::Chop_Multiply(static_cast<double>(turretDir), Step),
		FPU::Chop_Multiply(static_cast<double>(bodyDir), Step))));
	Vector3D<float> const pivot(m.row[0][3], m.row[1][3], m.row[2][3]);
	Matrix3D b = m;
	Vector3D<float> const back(-pivot.X, -pivot.Y, -pivot.Z);
	Matrix3D_TranslateVector(&b, &back);
	Matrix3D_TranslateX(&m, -turretBack);
	Matrix3D_TranslateX(&b, -barrelBack);
	Matrix3D_RotateY(&b, FPU::Chop_To_Float(-FPU::Chop_Multiply(static_cast<double>(pitchDir), Step)));
	Matrix3D_TranslateVector(&b, &pivot);
	turret = Camera(m);
	barrel = Camera(b);
}

void TestTurret(Rig & r)
{
	auto arm = [&r] {
		Arm(r);
		Unsorted::VPLRead = true;
		r.Loco.KeyOut = 0x15;
		r.Type.Turret = true;
		r.Type.TurretOffset = 16;
		r.Type.TurretVoxel.VXL = Body(1);
		r.Type.TurretVoxel.HVA = &r.TurretMotion;
		r.Type.BarrelVoxel.VXL = Body(2);
		r.Type.BarrelVoxel.HVA = &r.TurretMotion;
	};
	Matrix3D turret;
	Matrix3D barrel;
	// Secondary 0x4000 (8 of 32, from east 0), body 0 (-8), barrel 0x1000
	// (-6); quarter (2 + 1) / 2 = 1: the barrel after the turret.
	Expected(Sample(1.0f), 16, 0, -8, -6, turret, barrel);
	arm();
	Draw(r);
	Check("a turret: body, turret, barrel, DrawObject", draws.size() == 4 && draws[1].Kind == 'V' && draws[2].Kind == 'V'
		&& draws[3].Kind == 'O');
	if (draws.size() == 4) {
		Asked const & t = draws[1];
		Asked const & b = draws[2];
		Check("the turret: TurretVoxel, the turret frame 3, key 0x302A8, the turret cache, its matrix",
			t.Voxel == &r.Type.TurretVoxel && t.Frame == 3 && t.Key == 0x302A8 && t.Cache == &r.Type.VoxelTurretWeaponCache
				&& t.Tint == 0x2800 && SameMatrix(t.Matrix, turret));
		Check("the barrel after it: frame 0, the barrel cache, pitched about the turret's place",
			b.Voxel == &r.Type.BarrelVoxel && b.Frame == 0 && b.Key == 0x302A8 && b.Cache == &r.Type.VoxelTurretBarrelCache
				&& b.Tint == 0x2800 && SameMatrix(b.Matrix, barrel));
	}

	// Turret 0 (quarter 0): the barrel first. Body frame 0: the turret's
	// own frame, TurretAnimFrame 13 % 5.
	arm();
	Face(r.Unit.SecondaryFacing, 0);
	r.Unit.WalkedFramesSoFar = 4;
	Expected(Sample(1.0f), 16, -8, -8, -6, turret, barrel);
	Draw(r);
	Check("turret north: barrel, then turret (frame 13 % 5)", draws.size() == 4 && draws[1].Voxel == &r.Type.BarrelVoxel
		&& draws[2].Voxel == &r.Type.TurretVoxel && draws[2].Frame == 3 && SameMatrix(draws[1].Matrix, barrel)
		&& SameMatrix(draws[2].Matrix, turret) && draws[2].Key == (0x30000 | (0x15 << 5)));

	// Both pictures cached under the key: the locomotor's matrix as it is.
	arm();
	VoxelCacheStruct * const any = reinterpret_cast<VoxelCacheStruct *>(&bodies[7]);
	r.Type.VoxelTurretWeaponCache.Add_Index(0x302A8, any);
	r.Type.VoxelTurretBarrelCache.Add_Index(0x302A8, any);
	Draw(r);
	Check("both cached: the matrices left as the locomotor's", draws.size() == 4
		&& SameMatrix(draws[1].Matrix, r.Loco.Matrix) && SameMatrix(draws[2].Matrix, r.Loco.Matrix));
	r.Type.VoxelTurretBarrelCache.Remove_Index(0x302A8);
	arm();
	Expected(Sample(1.0f), 16, 0, -8, -6, turret, barrel);
	Draw(r);
	Check("only the turret cached: both built", draws.size() == 4 && SameMatrix(draws[1].Matrix, turret)
		&& SameMatrix(draws[2].Matrix, barrel));
	r.Type.VoxelTurretWeaponCache.Remove_Index(0x302A8);

	// LIBRARY Delta6 turret recoil (Phobos 0.5): TurretRecoil=yes, the
	// turret 2 back, the barrel 1; not from the caches (key -1). Delta 5:
	// gamemd's, no recoil drawn.
	{
		auto recoil = [&r](Library::Id id) {
			Library::Clear();
			Library::Select(id);
			r.Type.TurretRecoil = true;
			r.Unit.TurretRecoil.State = RecoilData::Holding;
			r.Unit.TurretRecoil.TravelSoFar = 2.0f;
			r.Unit.BarrelRecoil.State = RecoilData::Compressing;
			r.Unit.BarrelRecoil.TravelSoFar = 1.0f;
		};
		arm();
		recoil(Library::Id::Delta5);
		Expected(Sample(1.0f), 16, 0, -8, -6, turret, barrel);
		Draw(r);
		Check("delta5 TurretRecoil: no recoil drawn", draws.size() == 4 && SameMatrix(draws[1].Matrix, turret)
			&& SameMatrix(draws[2].Matrix, barrel) && draws[1].Key == 0x302A8);
		arm();
		recoil(Library::Id::Delta6);
		Expected_Recoil(Sample(1.0f), 16, 0, -8, -6, 2.0f, 1.0f, turret, barrel);
		Draw(r);
		Check("delta6 TurretRecoil: the turret 2 back, the barrel 1, no cache key", draws.size() == 4
			&& SameMatrix(draws[1].Matrix, turret) && SameMatrix(draws[2].Matrix, barrel) && draws[1].Key == -1
			&& draws[2].Key == -1);
		arm();
		recoil(Library::Id::Delta6);
		r.Unit.TurretRecoil.State = RecoilData::Inactive;
		Expected_Recoil(Sample(1.0f), 16, 0, -8, -6, 0.0f, 1.0f, turret, barrel);
		Draw(r);
		Check("delta6 TurretRecoil: the barrel alone", draws.size() == 4 && SameMatrix(draws[1].Matrix, turret)
			&& SameMatrix(draws[2].Matrix, barrel) && draws[1].Key == -1);
		arm();
		recoil(Library::Id::Delta6);
		r.Type.TurretRecoil = false;
		Expected(Sample(1.0f), 16, 0, -8, -6, turret, barrel);
		Draw(r);
		Check("delta6 TurretRecoil=no: none drawn", draws.size() == 4 && SameMatrix(draws[1].Matrix, turret)
			&& draws[1].Key == 0x302A8);
		r.Unit.TurretRecoil = RecoilData{};
		r.Unit.BarrelRecoil = RecoilData{};
		Library::Clear();
	}

	// A multi-turret type: charger turret 2, its number at bit 24.
	arm();
	r.Type.TurretCount = 3;
	r.Unit.CurrentTurretNumber = 2;
	r.Type.ChargerTurrets[2].VXL = Body(3);
	r.Type.ChargerBarrels[2].VXL = Body(4);
	r.Type.ChargerBarrels[2].HVA = &r.TurretMotion;
	Draw(r);
	Check("multi-turret: charger turret 2 (the body frame), then its barrel; key bit 24",
		draws.size() == 4 && draws[1].Voxel == &r.Type.ChargerTurrets[2] && draws[1].Frame == 3
			&& draws[1].Key == (0x302A8 | (2 << 24)) && draws[2].Voxel == &r.Type.ChargerBarrels[2] && draws[2].Frame == 0);
	arm();
	r.Type.TurretCount = 3;
	r.Type.IsGattling = true;
	r.Unit.CurrentTurretNumber = 2;
	Draw(r);
	Check("a gattling type: the plain turret and barrel", draws.size() == 4 && draws[1].Voxel == &r.Type.TurretVoxel
		&& draws[1].Key == 0x302A8);
	r.Type.ChargerTurrets[2] = VoxelStruct{};
	r.Type.ChargerBarrels[2] = VoxelStruct{};

	// Turretless with a current turret number: the turret's way.
	arm();
	r.Type.Turret = false;
	r.Type.TurretCount = 1;
	r.Unit.CurrentTurretNumber = 0;
	r.Type.ChargerTurrets[0].VXL = Body(5);
	Draw(r);
	Check("turretless, multi-turret with a number: charger turret 0 (no barrel)", draws.size() == 3
		&& draws[1].Voxel == &r.Type.ChargerTurrets[0]);
	r.Type.ChargerTurrets[0] = VoxelStruct{};
}

// ---- The copy: effects, the sinking line --------------------------------

void TestCopy(Rig & r)
{
	int const savedMode = Drawing::ColorMode;
	Drawing::ColorMode = -1; // only the last packing
	RulesClass & rules = *RulesClass::Instance;
	rules.ColorAdd[3] = ColorStruct{2, 6, 1};
	rules.ColorAdd[5] = ColorStruct{1, 2, 3};
	rules.IronCurtainColor = 3;
	rules.BerserkColor = 5;
	unsigned const curtain = (((6u >> 1) | (2u << 5)) << 5) | 1u; // 0x861
	unsigned const berserk = (((2u >> 1) | (1u << 5)) << 5) | 3u; // 0x423

	Arm(r);
	r.Unit.Berzerk = true;
	Draw(r);
	Check("berzerk: BerserkColor or'd into the tint", draws.size() == 2 && draws[1].Tint == static_cast<int>(4u | berserk)
		&& draws[1].Brightness == 905);

	Arm(r);
	r.Unit.IronCurtainTimer.Start(100);
	Draw(r);
	Check("Iron Curtained: the effect's light, IronCurtainColor", draws.size() == 2
		&& draws[1].Brightness == r.Unit.GetEffectTintIntensity(905) && draws[1].Tint == static_cast<int>(4u | curtain));
	// A force shield: gamemd IronCurtainColor still; Library Delta 4
	// (Phobos 0.4) ForceShieldColor.
	rules.ForceShieldColor = 5;
	Arm(r);
	r.Unit.IronCurtainTimer.Start(100);
	r.Unit.ForceShielded = 1;
	Draw(r);
	Check("force shielded: IronCurtainColor", draws.size() == 2 && draws[1].Tint == static_cast<int>(4u | curtain));
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	Arm(r);
	r.Unit.IronCurtainTimer.Start(100);
	Draw(r);
	Check("delta4 force shielded: ForceShieldColor", draws.size() == 2 && draws[1].Tint == static_cast<int>(4u | berserk));
	r.Unit.ForceShielded = 0;
	Arm(r);
	r.Unit.IronCurtainTimer.Start(100);
	Draw(r);
	Check("delta4 Iron Curtained: IronCurtainColor", draws.size() == 2 && draws[1].Tint == static_cast<int>(4u | curtain));
	Library::Clear();
	rules.ForceShieldColor = 0;

	Arm(r);
	r.Unit.Deactivated = true;
	Draw(r);
	Check("deactivated: half as bright ((900 + 5) / 2)", draws.size() == 2 && draws[1].Brightness == 452);
	Drawing::ColorMode = savedMode;

	// The sinking line: 50, the view at 10 on the map: cut at 40.
	Arm(r);
	r.Unit.SinkClipLine = 50;
	TacticalClass::Instance->TacticalPos.Y = 10;
	Draw(r);
	RectangleStruct cut;
	Drawing::Intersect(&cut, Bounds, RectangleStruct{0, 0, DSurface::ViewBounds.Width, 40}, nullptr, nullptr);
	Check("a sinking line: the bounds cut", draws.size() == 2 && SameRect(draws[1].Bounds, cut));
	Arm(r);
	r.Unit.IsSinking = true;
	TacticalClass::Instance->TacticalPos.Y = 10;
	Draw(r);
	// 10 + 30 + grown's 40 + 20 - 128.
	Check("sinking without a line: set at the picture's bottom (-28), no shadow, the canvas filled",
		r.Unit.SinkClipLine == -28 && r.Loco.ShadowKeys.empty() && r.Paper.Fills == 1 && draws.size() == 2
			&& SameRect(draws[1].Bounds, Bounds));
	TacticalClass::Instance->TacticalPos.Y = 0;
	r.Unit.SinkClipLine = 0;
}

// ---- DrawIt -------------------------------------------------------------

void ArmDrawIt(Rig & r)
{
	Arm(r);
	r.Unit.RealVoxel = false;
	r.Unit.IonRippleBump = 0;
	r.Unit.TubeIndex = -1;
	r.Unit.Deploying = false;
	r.Unit.Undeploying = false;
	r.Unit.FlagHouseIndex = -1;
	r.Unit.IsHarvesting = false;
	r.Unit.Unloading = false;
	r.Unit.TemporalTargetingMe = nullptr;
	r.Unit.TargetLaserTimer = CDTimerClass{};
	r.Unit.DepthsAsked = 0;
	r.Loco.MovingAsked = 0;
	r.Loco.Moving = false;
	RulesClass::Instance->ExtraUnitLight = 30;
	world->At(5, 5).Intensity_Normal = 600;
	world->At(5, 5).Flags = 0;
	TacticalClass::Instance->SelectableCount = 0;
}

void DrawIt(Rig & r)
{
	r.Unit.UnitClass::DrawIt(&Location, &Bounds);
}

void TestDrawIt(Rig & r)
{
	ArmDrawIt(r);
	DrawIt(r);
	Check("a voxel unit: DrawAsVXL at the location, the bounds, the cell's light plus ExtraUnitLight, tint 0",
		draws.size() == 1 && draws[0].Kind == 'X' && draws[0].Location == Location && SameRect(draws[0].Bounds, Bounds)
			&& draws[0].Brightness == 630 && draws[0].Tint == 0);
	TacticalSelectableStruct const & entry = TacticalClass::TacticalSelectables[0];
	Check("...selectable at the location", TacticalClass::Instance->SelectableCount == 1 && entry.Object == &r.Unit
		&& entry.X == 20 && entry.Y == 30);

	ArmDrawIt(r);
	r.Unit.IsOnCarryall = true;
	r.Unit.IonRippleBump = 1;
	DrawIt(r);
	Check("on a carryall, +0x6B4 set: 1 higher, then 14 lower", draws.size() == 1 && draws[0].Location == (Point2D{20, 43})
		&& TacticalClass::TacticalSelectables[0].Y == 43);
	ArmDrawIt(r);
	r.Unit.IsOnCarryall = true;
	r.Unit.IonRippleBump = 6;
	DrawIt(r);
	Check("on a carryall, +0x6B4 6: 6 higher, then 14 lower", draws.size() == 1 && draws[0].Location == (Point2D{20, 38}));
	r.Unit.IonRippleBump = 1;

	ArmDrawIt(r);
	r.Type.Voxel = false;
	DrawIt(r);
	Check("a shape unit: DrawAsSHP", draws.size() == 1 && draws[0].Kind == 'S' && draws[0].Brightness == 630);
	ArmDrawIt(r);
	r.Type.MainVoxel.VXL = nullptr;
	DrawIt(r);
	r.Type.MainVoxel.VXL = Body(0);
	Check("a voxel type without a body: nothing drawn", draws.empty() && TacticalClass::Instance->SelectableCount == 1);
	ArmDrawIt(r);
	r.Unit.TubeIndex = 2;
	DrawIt(r);
	Check("in a tunnel: nothing drawn", draws.empty());

	ArmDrawIt(r);
	r.Unit.Visual = 5;
	DrawIt(r);
	Check("hidden (VisualCharacter 5): nothing, not selectable", draws.empty()
		&& TacticalClass::Instance->SelectableCount == 0);
	ArmDrawIt(r);
	r.Unit.Deploying = true;
	DrawIt(r);
	Check("deploying: nothing", draws.empty() && TacticalClass::Instance->SelectableCount == 0);

	// The light.
	ArmDrawIt(r);
	world->At(5, 5).Flags = static_cast<unsigned>(CellFlag::DrawDarkenIfInAir);
	DrawIt(r);
	Check("a DrawDarkenIfInAir cell: 500 darker", draws.size() == 1 && draws[0].Brightness == 130);
	ArmDrawIt(r);
	world->At(5, 5).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	world->At(4, 5).Flags = static_cast<unsigned>(CellFlag::BridgeHead); // west
	ScenarioClass::Instance->NormalLighting.Level = 25;
	r.Unit.OnBridge = true;
	DrawIt(r);
	Check("on a bridge (bridge heads here and west): four times the level more", draws.size() == 1
		&& draws[0].Brightness == 730);
	r.Unit.Height = -1;
	draws.clear();
	DrawIt(r);
	Check("on a bridge but below the ground: the plain light", draws.size() == 1 && draws[0].Brightness == 630);
	world->At(4, 5).Flags = 0;
	r.Unit.OnBridge = false;
	r.Unit.Height = 0;

	// Library Delta 4: JumpjetLevelLightMultiplier=2.0, a jumpjet 500 in
	// the air: 500 / 208 x 3 x 2 = 12 more; not a jumpjet, or out of the
	// series: nothing more.
	{
		CCINIClass rules;
		rules.WriteString("AudioVisual", "JumpjetLevelLightMultiplier", "2.0");
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		Library::Delta4::Read_Looks_Rules(&rules);
		ScenarioClass::Instance->NormalLighting.Level = 3;
		ArmDrawIt(r);
		r.Unit.Height = 500;
		DrawIt(r);
		Check("delta4: not a jumpjet: no share", draws.size() == 1 && draws[0].Brightness == 630);
		ArmDrawIt(r);
		r.Unit.Height = 500;
		r.Type.JumpJet = true;
		DrawIt(r);
		Check("delta4 JumpjetLevelLightMultiplier=2.0: a jumpjet in the air", draws.size() == 1 && draws[0].Brightness == 642);
		Library::Clear();
		ArmDrawIt(r);
		r.Unit.Height = 500;
		DrawIt(r);
		Check("out of the series: no share", draws.size() == 1 && draws[0].Brightness == 630);
		r.Type.JumpJet = false;
		r.Unit.Height = 0;
	}

	// A harvester unloading: drawn as its UnloadingClass, then its own.
	ArmDrawIt(r);
	r.Type.Harvester = true;
	r.Type.UnloadingClass = &r.Unloader;
	r.Unit.Unloading = true;
	r.Unloader.Voxel = true;
	r.Unloader.MainVoxel.VXL = Body(6);
	DrawIt(r);
	Check("a harvester unloading: drawn as its UnloadingClass, the type put back", draws.size() == 1
		&& draws[0].Type == &r.Unloader && r.Unit.Type == &r.Type);

	// The ore gathering animation: its depth asked of a harvester
	// harvesting at rest.
	ArmDrawIt(r);
	r.Type.Harvester = true;
	r.Unit.IsHarvesting = true;
	DrawIt(r);
	Check("harvesting at rest: the gathering drawn (its depth asked)", r.Unit.DepthsAsked == 1 && r.Loco.MovingAsked == 1);
	ArmDrawIt(r);
	r.Type.Harvester = true;
	r.Unit.IsHarvesting = true;
	r.Loco.Moving = true;
	DrawIt(r);
	Check("harvesting on the move: none", r.Unit.DepthsAsked == 0 && r.Loco.MovingAsked == 1);
	ArmDrawIt(r);
	r.Type.Harvester = true;
	r.Unit.IsHarvesting = true;
	r.Unit.BeingWarpedOut = true;
	DrawIt(r);
	r.Unit.BeingWarpedOut = false;
	Check("harvesting while warped out: none", r.Unit.DepthsAsked == 0);
	ArmDrawIt(r);
	r.Unit.IsHarvesting = true;
	DrawIt(r);
	Check("not a harvester: the locomotor not asked", r.Loco.MovingAsked == 0);
}

} // namespace

int main()
{
	world = new World;
	Surface * const savedTemp = DSurface::Temp;
	Rig & rig = *new Rig; // never deleted (its type holds stand-in voxel bodies)
	TestBody(rig);
	TestAlternate(rig);
	TestBarrel(rig);
	TestTurret(rig);
	TestCopy(rig);
	TestDrawIt(rig);
	UnitClass::TerrainPaletteSurface = nullptr;
	HouseClass::CurrentPlayer = nullptr;
	Unsorted::VPLRead = false;
	DSurface::Temp = savedTemp;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
