// UnitClass slot 342, DrawAsSHP (wave 13b, upper range): the frame (the
// body's facing as one of eight, plus one, for 8-facing types that are not
// disguised; the firing frames at half the firing counter; the walking
// frame of WalkedFramesSoFar when moving or idling; the death frames,
// capped at the last; the facing itself when not FrozenStill; the standing
// or walking frames when still; the divisions by zero turned into a step
// of 0), the turretless picture (depth -16 for a unit too big to fit under
// a bridge at a bridge head with no ramp behind, otherwise the locomotor's
// gradient), and the turreted one: the shadow half of the frames on the
// screen (14 higher on a carryall), then body, turret and barrel composed
// on TerrainPaletteSurface about (128, 128) with TerrainPalette set and
// TerrainPaletteArea emptied, the barrel before or after the turret by the
// turret's quarter, DrawObject copying it to the screen at the flashing
// intensity, the area filled with 0 and the screen surface put back.
// Expected values by hand from the disassembly; the barrel's matrix is
// built by the test from the converted (separately verified) Matrix3D
// operations in the order the disassembly applies them, with the turn and
// pitch directions worked out by hand. The shadow goes through the
// converted CC_Draw_Shape onto a byte surface with recorder blitters (each
// frame of the test shape is one pixel at its own place in the shape's
// data); slots 323, 324, 343, 27, 49, 187, 254 and 281 are scripted.
// VERIFIES 0x73C5F0
#include "w12n_common.h"

#include "bullettype/bullettypeclass.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "graphics/blitters.h"
#include "graphics/matrix3d.h"
#include "graphics/matrix3dmath.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "graphics/voxlib.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"
#include "ui/shapebuttonclass.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace W12n;

namespace Library {
namespace Delta6 {
extern void * (*Turret_Lookup)(char const * name);
} // namespace Delta6
} // namespace Library

namespace {

World * world = nullptr;

constexpr int Side = 64;
constexpr int Frames = 40;
constexpr int PixelBase = 0x400;

struct Pixel
{
	int Frame;
	int X;
	int Y;
	int Brightness;
};

std::vector<Pixel> shadows;

// A shape of 40 one-pixel frames, each frame's pixel at its own offset.
struct TestShape
{
	TestShape()
	{
		SHPStruct * const shape = Shape();
		shape->Type = 0;
		shape->Width = 1;
		shape->Height = 1;
		shape->Frames = Frames;
		for (int i = 0; i < Frames; ++i) {
			SHPFrame * const frame = SHPStruct::FrameHeader(shape, i);
			frame->Left = 0;
			frame->Top = 0;
			frame->Width = 1;
			frame->Height = 1;
			frame->Flags = 0;
			frame->Offset = PixelBase + i;
			Bytes[PixelBase + i] = static_cast<unsigned char>(i + 1);
		}
	}
	SHPStruct * Shape() { return reinterpret_cast<SHPStruct *>(Bytes); }
	alignas(8) unsigned char Bytes[PixelBase + Frames] = {};
};

TestShape shape;
BSurface * screen = nullptr;

// LIBRARY Delta6 (Phobos 0.5): the turret file's lookup, D6TSTUR.SHP found.
TestShape turretFile;
std::string lookedUp;
int lookups = 0;
void * Look_Up(char const * name)
{
	lookedUp = name;
	++lookups;
	return lookedUp == "D6TSTUR.SHP" ? turretFile.Shape() : nullptr;
}

struct Recorder final : Blitter
{
	void Note(void * dst, unsigned char * src, int alvl)
	{
		unsigned char * const base = static_cast<unsigned char *>(screen->Buffer.Block);
		int const at = static_cast<int>(static_cast<unsigned char *>(dst) - base);
		shadows.push_back(Pixel{static_cast<int>(src - shape.Bytes) - PixelBase, at % Side, at / Side, alvl});
	}
	void Blit_Copy(void * dst, unsigned char * src, int, int, unsigned short *, unsigned short *, int alvl, int) override
	{
		Note(dst, src, alvl);
	}
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int, int, unsigned short *, unsigned short *, int alvl, int,
		unsigned short) override
	{
		Note(dst, src, alvl);
	}
	void Blit_Move(void * dst, unsigned char * src, int, int, unsigned short *, unsigned short *, int alvl) override
	{
		Note(dst, src, alvl);
	}
	void Blit_Move_Tinted(void * dst, unsigned char * src, int, int, unsigned short *, unsigned short *, int alvl,
		unsigned short) override
	{
		Note(dst, src, alvl);
	}
};

struct Palette
{
	explicit Palette(Blitter * blitter) : Convert(BytePalette{}, BytePalette{}, &Screen, 1, true)
	{
		for (Blitter *& entry : Convert.Blitters) {
			entry = blitter;
		}
		for (RLEBlitter *& entry : Convert.RLEBlitters) {
			entry = nullptr;
		}
	}
	~Palette()
	{
		for (Blitter *& entry : Convert.Blitters) {
			entry = nullptr;
		}
	}
	BSurface Screen{1, 1, 1, nullptr};
	ConvertClass Convert;
};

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

// One draw the unit asked for, with the state at the time.
struct Asked
{
	char Kind = '?'; // S Draw_A_SHP, V Draw_A_VXL, O DrawObject
	SHPStruct * Shape = nullptr;
	int Frame = -9;
	Point2D Location{};
	RectangleStruct Bounds{};
	int Unknown5 = -9;
	int Unknown6 = -9;
	int ZAdjust = -9;
	int ZGradient = -9;
	bool ZWrite = true;
	int Brightness = -9;
	int Tint = -9;
	SHPStruct * ZShape = reinterpret_cast<SHPStruct *>(1);
	int ZFrame = -9;
	int ZX = -9;
	int ZY = -9;
	unsigned Flags = 9;
	VoxelStruct const * Voxel = nullptr;
	int Key = -9;
	IndexClass<VoxelCacheStruct *> * Cache = reinterpret_cast<IndexClass<VoxelCacheStruct *> *>(1);
	Matrix3D Matrix{};
	int Unknown10 = -9;
	Surface * Target = nullptr;
	Surface * Temp = nullptr;
	bool TerrainPalette = false;
	RectangleStruct Area{};
};

std::vector<Asked> draws;

// A locomotor whose motion, gradient and draw matrix the test sets.
struct Legs : FakeLocomotion
{
	bool OPENYR_SYSTEM_CALL Is_Moving() override
	{
		++MovingAsked;
		return Moving;
	}
	int OPENYR_SYSTEM_CALL Z_Gradient() override { return Gradient; }
	Matrix3D OPENYR_SYSTEM_CALL Draw_Matrix(VoxelIndexKey * key) override
	{
		++MatricesAsked;
		LastKey = key != nullptr ? key->Value : 99;
		return Matrix;
	}
	bool Moving = false;
	int MovingAsked = 0;
	int Gradient = 3;
	Matrix3D Matrix{};
	int MatricesAsked = 0;
	int LastKey = 0;
};

// The area DrawObject grows: what the test's slot 323 leaves in it.
RectangleStruct const grown{10, 20, 30, 40};

struct Painted : FakeUnit
{
	SHPStruct * GetImage() const override
	{
		++ImagesAsked;
		return Image;
	}
	bool IsDisguised() const override { return Masked; }
	int GetZAdjustment() const override
	{
		++DepthsAsked;
		return 7;
	}
	WeaponStruct * GetWeapon(int index) override
	{
		++WeaponsAsked;
		LastWeaponIndex = index;
		return &Weapon;
	}
	int GetFlashingIntensity(int currentIntensity) const override
	{
		LastFlashAsked = currentIntensity;
		return currentIntensity + 5;
	}
	void Draw_A_SHP(SHPStruct * image, int frame, Point2D const * location, RectangleStruct const * bounds, int unknown5,
		int unknown6, int zAdjust, int zGradient, bool zWrite, int brightness, int tint, SHPStruct * zShape, int zFrame,
		int zOffsetX, int zOffsetY, unsigned removeFlags) override
	{
		Asked d = Now('S');
		d.Shape = image;
		d.Frame = frame;
		d.Location = *location;
		d.Bounds = *bounds;
		d.Unknown5 = unknown5;
		d.Unknown6 = unknown6;
		d.ZAdjust = zAdjust;
		d.ZGradient = zGradient;
		d.ZWrite = zWrite;
		d.Brightness = brightness;
		d.Tint = tint;
		d.ZShape = zShape;
		d.ZFrame = zFrame;
		d.ZX = zOffsetX;
		d.ZY = zOffsetY;
		d.Flags = removeFlags;
		draws.push_back(d);
		UnitClass::TerrainPaletteArea = grown;
	}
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
	Asked Now(char kind) const
	{
		Asked d;
		d.Kind = kind;
		d.Temp = DSurface::Temp;
		d.TerrainPalette = TerrainPalette;
		d.Area = UnitClass::TerrainPaletteArea;
		return d;
	}

	SHPStruct * Image = nullptr;
	mutable int ImagesAsked = 0;
	bool Masked = false;
	mutable int DepthsAsked = 0;
	WeaponStruct Weapon{};
	int WeaponsAsked = 0;
	int LastWeaponIndex = -1;
	mutable int LastFlashAsked = -1;
};

bool SameRect(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

bool SameMatrix(Matrix3D const & a, Matrix3D const & b)
{
	return std::memcmp(&a, &b, sizeof(Matrix3D)) == 0;
}

DirStruct Dir(unsigned short raw)
{
	return DirStruct{raw, 0};
}

// Every facing set at once, not turning.
void Face(FacingClass & facing, unsigned short raw)
{
	facing.DesiredFacing = Dir(raw);
	facing.StartFacing = Dir(raw);
	facing.ROT = Dir(0);
}

// The frame a turretless unit is drawn with (its one Draw_A_SHP).
int FrameDrawn(Painted & unit, Point2D location, RectangleStruct bounds)
{
	draws.clear();
	unit.UnitClass::DrawAsSHP(location, bounds, 900, 4);
	return draws.size() == 1 && draws[0].Kind == 'S' ? draws[0].Frame : -999;
}

void TestFrames(UnitTypeClass & type)
{
	world->Reset();
	type.Turret = false;
	type.Facings = 8;
	type.FiringFrames = 6;
	type.StartFiringFrame = 100;
	type.WalkFrames = 6;
	type.StartWalkFrame = 10;
	type.StandingFrames = 4;
	type.StartStandFrame = 60;
	type.DeathFrames = 5;
	type.DeathFrameRate = 2;
	type.StartDeathFrame = 50;
	type.IdleRate = 0;
	type.TooBigToFitUnderBridge = false;
	Legs legs;
	Painted unit;
	unit.Type = &type;
	unit.Image = shape.Shape();
	unit.Locomotor = &legs;
	Place(unit, Centre(5, 5));
	Point2D const location{20, 30};
	RectangleStruct const bounds{0, 0, Side, Side};

	// Facing 0x4000: (4 + 1) / 2 = 2, plus 1: 3.
	Face(unit.PrimaryFacing, 0x4000);
	unit.CurrentFiringFrame = 5;
	Check("firing: 6 x 3 + 100 + 5 / 2", FrameDrawn(unit, location, bounds) == 120 && legs.MovingAsked == 0);
	unit.Masked = true;
	Check("firing, disguised: facing 0", FrameDrawn(unit, location, bounds) == 102);
	unit.Masked = false;
	type.Facings = 32;
	Check("firing, 32 facings: facing 0", FrameDrawn(unit, location, bounds) == 102);
	type.Facings = 8;
	// 0xF000: (15 + 1) / 2 = 8, plus 1 is 9, wrapped: 1.
	Face(unit.PrimaryFacing, 0xF000);
	Check("firing, facing wraps to 1", FrameDrawn(unit, location, bounds) == 108);
	Face(unit.PrimaryFacing, 0x4000);

	// Moving, or idling: the walking frame.
	unit.CurrentFiringFrame = -1;
	unit.WalkedFramesSoFar = 13;
	legs.Moving = true;
	Check("moving: 13 % 6 + 6 x 3 + 10", FrameDrawn(unit, location, bounds) == 29 && legs.MovingAsked == 1);
	legs.Moving = false;
	type.IdleRate = 2;
	Check("idling: the same", FrameDrawn(unit, location, bounds) == 29);
	type.IdleRate = 0;
	if constexpr (Fixes::Enabled) {
		// The executable divides by zero.
		type.WalkFrames = 0;
		legs.Moving = true;
		Check("moving, no walking frames: step 0 (fix)", FrameDrawn(unit, location, bounds) == 10);
		type.WalkFrames = 6;
		legs.Moving = false;
	}

	// Still: dying, then standing.
	unit.DeathFrameCounter = 7;
	Check("dying: 50 + 7 / 2", FrameDrawn(unit, location, bounds) == 53);
	unit.DeathFrameCounter = 20;
	Check("dying: capped at the last of 5", FrameDrawn(unit, location, bounds) == 54);
	if constexpr (Fixes::Enabled) {
		// The executable divides by zero.
		type.DeathFrameRate = 0;
		Check("dying, rate 0: step 0 (fix)", FrameDrawn(unit, location, bounds) == 50);
		type.DeathFrameRate = 2;
	}
	unit.DeathFrameCounter = -1;
	unit.FrozenStill = false;
	Check("not FrozenStill: the facing itself", FrameDrawn(unit, location, bounds) == 3);
	unit.FrozenStill = true;
	Check("standing: 4 x 3 + 60", FrameDrawn(unit, location, bounds) == 72);
	type.StandingFrames = 0;
	Check("no standing frames: 6 x 3 + 10", FrameDrawn(unit, location, bounds) == 28);
	if constexpr (Fixes::Enabled) {
		// The executable raises a COM error.
		unit.Locomotor = nullptr;
		Check("no locomotor: not moving (fix)", FrameDrawn(unit, location, bounds) == 28);
	}

	// The turretless draw: the frame at the location, gradient 2 without
	// a locomotor (with the fix; the locomotor's 3 otherwise), the
	// locomotor's with one.
	Check("turretless: everything handed on", draws.size() == 1 && draws[0].Shape == shape.Shape()
		&& draws[0].Location == location && SameRect(draws[0].Bounds, bounds) && draws[0].Unknown5 == 0
		&& draws[0].Unknown6 == 0x100 && draws[0].ZAdjust == 0 && draws[0].ZGradient == (Fixes::Enabled ? 2 : 3)
		&& !draws[0].ZWrite
		&& draws[0].Brightness == 900 && draws[0].Tint == 0 && draws[0].ZShape == nullptr && draws[0].ZFrame == 0
		&& draws[0].ZX == 0 && draws[0].ZY == 0 && draws[0].Flags == 0 && unit.DepthsAsked == 0);
	unit.Locomotor = &legs;
	FrameDrawn(unit, location, bounds);
	Check("turretless: the locomotor's gradient", draws.size() == 1 && draws[0].ZGradient == 3 && draws[0].ZAdjust == 0);

	// Too big to fit under a bridge: depth -16 on gradient 0 at a bridge
	// head with no ramp tile behind.
	type.TooBigToFitUnderBridge = true;
	FrameDrawn(unit, location, bounds);
	Check("too big, not at a bridge head", draws.size() == 1 && draws[0].ZGradient == 3 && draws[0].ZAdjust == 0);
	world->At(5, 5).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	FrameDrawn(unit, location, bounds);
	Check("too big, at a bridge head: depth -16", draws.size() == 1 && draws[0].ZAdjust == -16 && draws[0].ZGradient == 0
		&& draws[0].Unknown6 == 0x100 && draws[0].Brightness == 900 && draws[0].Flags == 0);
	int const savedSet = IsometricTileTypeClass::BridgeSet;
	IsometricTileTypeClass::BridgeSet = 100;
	world->At(5, 6).IsoTileTypeIndex = 106; // a ramp tile south
	FrameDrawn(unit, location, bounds);
	Check("too big, a ramp behind: the gradient", draws.size() == 1 && draws[0].ZAdjust == 0 && draws[0].ZGradient == 3);
	IsometricTileTypeClass::BridgeSet = savedSet;
	type.TooBigToFitUnderBridge = false;
	world->Reset();
	unit.Locomotor = nullptr;
}

// The barrel's matrix as the disassembly builds it, from the locomotor's
// matrix, with the directions worked out by hand.
Matrix3D ExpectedBarrel(Matrix3D const & start, int turretOffset, int turretDir, int bodyDir, int flhX, int flhZ,
	float barrelRecoil, int pitchDir)
{
	Matrix3D turret = start;
	Matrix3D_TranslateX(&turret, FPU::Chop_To_Float(static_cast<double>(turretOffset / 8)));
	double const turn = FPU::Chop_Subtract(FPU::Chop_Multiply(static_cast<double>(turretDir), -0.19634954084936207),
		FPU::Chop_Multiply(static_cast<double>(bodyDir), -0.19634954084936207));
	Matrix3D_RotateZ(&turret, FPU::Chop_To_Float(turn));
	Vector3D<float> const pivot(turret.row[0][3], turret.row[1][3], turret.row[2][3]);
	Matrix3D barrel = turret;
	Vector3D<float> const back(-pivot.X, -pivot.Y, -pivot.Z);
	Matrix3D_TranslateVector(&barrel, &back);
	float const mx = FPU::Chop_To_Float(static_cast<double>(-(flhX / 8)));
	float const mz = FPU::Chop_To_Float(static_cast<double>(-(flhZ / 8)));
	Vector3D<float> const muzzleBack(-mx, 0.0f, -mz);
	Matrix3D_TranslateVector(&barrel, &muzzleBack);
	if (barrelRecoil != 0.0f) {
		Matrix3D_TranslateX(&barrel, -barrelRecoil);
	}
	Matrix3D_RotateY(&barrel,
		FPU::Chop_To_Float(-FPU::Chop_Multiply(static_cast<double>(pitchDir), -0.19634954084936207)));
	Vector3D<float> const muzzle(mx, 0.0f, mz);
	Matrix3D_TranslateVector(&barrel, &muzzle);
	Matrix3D_TranslateVector(&barrel, &pivot);
	Matrix3D camera;
	Matrix3D product;
	Matrix3D_MatrixMultiply(&product, GetVoxelDefaultMatrix(&camera), &barrel);
	return product;
}

void TestTurret(UnitTypeClass & type)
{
	world->Reset();
	type.Turret = true;
	type.Facings = 8;
	type.WalkFrames = 6;
	type.StartWalkFrame = 2;
	type.StandingFrames = 0;
	type.IdleRate = 0;
	type.TurretOffset = 0;
	type.BarrelVoxel = VoxelStruct{};
	Legs legs;
	Painted unit;
	unit.Type = &type;
	unit.Image = shape.Shape();
	unit.Locomotor = &legs;
	unit.CurrentFiringFrame = -1;
	unit.DeathFrameCounter = -1;
	unit.FrozenStill = true;
	Place(unit, Centre(5, 5));
	// Body facing 0: 1; the frame 6 x 1 + 2 = 8, its shadow 8 + 20 = 28.
	Face(unit.PrimaryFacing, 0);
	// Turret 0x2000: (8 + 1) / 2 = 4, four on: 8, after 48 walking frames.
	Face(unit.SecondaryFacing, 0x2000);
	Point2D const location{20, 30};
	RectangleStruct const bounds{0, 0, Side, Side};
	Canvas canvas;
	UnitClass::TerrainPaletteSurface = &canvas;
	UnitClass::TerrainPaletteArea = RectangleStruct{1, 2, 3, 4};
	unit.TerrainPalette = false;

	shadows.clear();
	draws.clear();
	unit.UnitClass::DrawAsSHP(location, bounds, 900, 4);
	Check("turret: the shadow half on the screen, at full brightness", shadows.size() == 1 && shadows[0].Frame == 28
		&& shadows[0].X == 20 && shadows[0].Y == 30 && shadows[0].Brightness == 1000 && unit.DepthsAsked == 1);
	Check("turret: body, turret, DrawObject", draws.size() == 3 && draws[0].Kind == 'S' && draws[1].Kind == 'S'
		&& draws[2].Kind == 'O');
	RectangleStruct const whole{0, 0, 200, 150};
	if (draws.size() == 3) {
		Asked const & body = draws[0];
		Check("turret: the body on the canvas about its centre", body.Frame == 8 && body.Shape == shape.Shape()
			&& body.Location == (Point2D{128, 128}) && SameRect(body.Bounds, whole) && body.Temp == &canvas
			&& body.TerrainPalette && SameRect(body.Area, RectangleStruct{0, 0, 0, 0}));
		Check("turret: the body's arguments", body.Unknown5 == 0 && body.Unknown6 == 0x100 && body.ZAdjust == 0
			&& body.ZGradient == 0 && !body.ZWrite && body.Brightness == 900 && body.Tint == 0 && body.ZShape == nullptr
			&& body.ZFrame == 0 && body.ZX == 0 && body.ZY == 0 && body.Flags == 0x2800);
		Asked const & turret = draws[1];
		Check("turret: 8 + 6 x 8, flags 0x2820", turret.Frame == 56 && turret.Location == (Point2D{128, 128})
			&& SameRect(turret.Bounds, whole) && turret.Temp == &canvas && turret.Flags == 0x2820
			&& turret.Brightness == 900 && turret.Unknown6 == 0x100 && turret.ZGradient == 0 && turret.ZAdjust == 0);
		Asked const & copy = draws[2];
		Check("turret: DrawObject to the screen at the flashing intensity", copy.Target == screen
			&& copy.Location == location && SameRect(copy.Bounds, bounds) && copy.Brightness == 905 && copy.Tint == 4
			&& unit.LastFlashAsked == 900 && copy.Temp == &canvas && copy.TerrainPalette);
	}
	Check("turret: the area filled with 0 on the canvas", canvas.Fills == 1 && SameRect(canvas.LastFill, grown)
		&& canvas.LastColor == 0);
	Check("turret: the screen put back, TerrainPalette cleared", DSurface::Temp == screen && !unit.TerrainPalette);
	Check("turret: no barrel, no matrix asked", legs.MatricesAsked == 0 && unit.WeaponsAsked == 0);

	// The turret's frame wraps: 0xF800 is 31, four on is 3.
	Face(unit.SecondaryFacing, 0xF800);
	draws.clear();
	unit.UnitClass::DrawAsSHP(location, bounds, 900, 4);
	Check("turret: the frame wraps", draws.size() == 3 && draws[1].Frame == 51);
	Face(unit.SecondaryFacing, 0x2000);

	// LIBRARY Delta6 (Phobos 0.5): <image>TUR.SHP's own frames from 0.
	{
		void * (*const saved)(char const *) = Library::Delta6::Turret_Lookup;
		Library::Delta6::Turret_Lookup = &Look_Up;
		std::strcpy(type.ImageFile, "D6TS");
		lookups = 0;
		Library::Clear();
		Library::Select(Library::Id::Delta5);
		draws.clear();
		unit.UnitClass::DrawAsSHP(location, bounds, 900, 4);
		Check("delta5 tur.shp: the body's 56, no lookup", draws.size() == 3 && draws[1].Shape == shape.Shape()
			&& draws[1].Frame == 56 && lookups == 0);
		Library::Clear();
		Library::Select(Library::Id::Delta6);
		draws.clear();
		unit.UnitClass::DrawAsSHP(location, bounds, 900, 4);
		Check("delta6 tur.shp: D6TSTUR.SHP's frame 8", draws.size() == 3 && draws[1].Shape == turretFile.Shape()
			&& draws[1].Frame == 8 && lookedUp == "D6TSTUR.SHP" && lookups == 1);
		Check("delta6 tur.shp: the body and its shadow its own", draws.size() == 3 && draws[0].Shape == shape.Shape()
			&& draws[0].Frame == 8);
		draws.clear();
		unit.UnitClass::DrawAsSHP(location, bounds, 900, 4);
		Check("delta6 tur.shp: looked up once", lookups == 1 && draws.size() == 3 && draws[1].Shape == turretFile.Shape());
		std::strcpy(type.ImageFile, "D6NONE");
		Library::Clear();
		Library::Select(Library::Id::Delta6);
		draws.clear();
		unit.UnitClass::DrawAsSHP(location, bounds, 900, 4);
		Check("delta6 tur.shp: none: the body's 56", draws.size() == 3 && draws[1].Shape == shape.Shape()
			&& draws[1].Frame == 56 && lookedUp == "D6NONETUR.SHP");
		Library::Clear();
		type.ImageFile[0] = '\0';
		Library::Delta6::Turret_Lookup = saved;
	}

	// On a carryall the shadow is 14 higher.
	unit.IsOnCarryall = true;
	shadows.clear();
	unit.UnitClass::DrawAsSHP(location, bounds, 900, 4);
	Check("carryall: the shadow 14 higher", shadows.size() == 1 && shadows[0].X == 20 && shadows[0].Y == 16);
	unit.IsOnCarryall = false;

	// LIBRARY Delta4 (Phobos 0.4): the turret at its TurretOffset, turned
	// by the locomotor's matrix (here none), onto the screen: a cell
	// forward is 30 pixels right and 15 down.
	Matrix3D_MakeIdentity(&legs.Matrix);
	type.TurretOffset = 256;
	draws.clear();
	unit.UnitClass::DrawAsSHP(location, bounds, 900, 4);
	Check("no series: the turret at the centre", draws.size() == 3 && draws[1].Location == (Point2D{128, 128}));
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	draws.clear();
	unit.UnitClass::DrawAsSHP(location, bounds, 900, 4);
	Check("delta4: the turret a cell forward", draws.size() == 3 && draws[1].Location == (Point2D{158, 143})
		&& draws[0].Location == (Point2D{128, 128}));
	type.TurretOffset = 0;
	draws.clear();
	unit.UnitClass::DrawAsSHP(location, bounds, 900, 4);
	Check("delta4: no offset, the centre", draws.size() == 3 && draws[1].Location == (Point2D{128, 128}));
	// Berzerk and under the Iron Curtain: as a voxel vehicle, the effect's
	// light, IronCurtainColor and BerserkColor or'd into the tint; gamemd
	// draws an SHP vehicle as it is.
	{
		int const savedMode = Drawing::ColorMode;
		Drawing::ColorMode = 0;
		RulesClass & rules = *RulesClass::Instance;
		ColorStruct const savedColour = rules.ColorAdd[3];
		rules.ColorAdd[3] = ColorStruct{1, 1, 2}; // 0x402 in mode 0
		rules.BerserkColor = 3;
		unit.Berzerk = true;
		draws.clear();
		unit.UnitClass::DrawAsSHP(location, bounds, 900, 4);
		Check("delta4 berzerk: BerserkColor or'd in", draws.size() == 3 && draws[2].Tint == (4 | 0x402)
			&& draws[2].Brightness == 905);
		unit.Berzerk = false;
		rules.IronCurtainColor = 3;
		unit.IronCurtainTimer.Start(100);
		draws.clear();
		unit.UnitClass::DrawAsSHP(location, bounds, 900, 4);
		Check("delta4 iron curtained: the effect's light, IronCurtainColor", draws.size() == 3
			&& draws[2].Tint == (4 | 0x402) && draws[2].Brightness == unit.GetEffectTintIntensity(905));
		Library::Clear();
		draws.clear();
		unit.UnitClass::DrawAsSHP(location, bounds, 900, 4);
		Check("iron curtained: as it is", draws.size() == 3 && draws[2].Tint == 4 && draws[2].Brightness == 905);
		unit.IronCurtainTimer.Start(0);
		rules.BerserkColor = 0;
		rules.IronCurtainColor = 0;
		rules.ColorAdd[3] = savedColour;
		Drawing::ColorMode = savedMode;
	}
	Library::Clear();

	if constexpr (Fixes::Enabled) {
		// No composing surface: the shadow only (the executable calls the
		// null surface).
		UnitClass::TerrainPaletteSurface = nullptr;
		shadows.clear();
		draws.clear();
		unit.UnitClass::DrawAsSHP(location, bounds, 900, 4);
		Check("no canvas: the shadow only (fix)", shadows.size() == 1 && draws.empty() && DSurface::Temp == screen
			&& !unit.TerrainPalette);
		UnitClass::TerrainPaletteSurface = &canvas;

		// No image: the shadow's half is 0 and nothing is drawn by it (the
		// executable reads the null shape's frame count).
		unit.Image = nullptr;
		shadows.clear();
		draws.clear();
		unit.UnitClass::DrawAsSHP(location, bounds, 900, 4);
		Check("no image: no shadow, the rest asked for (fix)", shadows.empty() && draws.size() == 3
			&& draws[0].Shape == nullptr);
		unit.Image = shape.Shape();
	}
	unit.Locomotor = nullptr;
	UnitClass::TerrainPaletteSurface = nullptr;
}

void TestBarrel(UnitTypeClass & type)
{
	world->Reset();
	type.Turret = true;
	type.Facings = 8;
	type.WalkFrames = 6;
	type.StartWalkFrame = 2;
	type.StandingFrames = 0;
	type.TurretOffset = 28; // 28 / 8 = 3
	alignas(8) static unsigned char fakeVoxel[16];
	type.BarrelVoxel.VXL = reinterpret_cast<VoxLib *>(fakeVoxel);
	type.BarrelVoxel.HVA = reinterpret_cast<MotLib *>(fakeVoxel + 8);
	static BulletTypeClass bullet;
	static WeaponTypeClass weapon;
	weapon.Projectile = &bullet;
	bullet.Inviso = false;

	Legs legs;
	Matrix3D_MakeIdentity(&legs.Matrix);
	Matrix3D_Translate(&legs.Matrix, 2.0f, -1.0f, 4.0f);
	// The voxel camera: turned about X (sine 0.6, cosine 0.8) and moved,
	// so the product shows every part of the barrel's matrix.
	Matrix3D const savedCamera = VoxelDefaultMatrix;
	Matrix3D_MakeIdentity(&VoxelDefaultMatrix);
	Matrix3D_RotateX(&VoxelDefaultMatrix, 0.6f, 0.8f);
	Matrix3D_Translate(&VoxelDefaultMatrix, 5.0f, 6.0f, 7.0f);
	Painted unit;
	unit.Type = &type;
	unit.Image = shape.Shape();
	unit.Locomotor = &legs;
	unit.CurrentFiringFrame = -1;
	unit.DeathFrameCounter = -1;
	unit.FrozenStill = true;
	unit.Weapon.WeaponType = &weapon;
	unit.Weapon.FLH = CoordStruct{84, 999, -20}; // X 84 / 8 = 10, Z -20 / 8 = -2
	Place(unit, Centre(5, 5));
	// Body 0x4000: 32-direction (16 + 1) / 2 = 8, less 8: 0. Turret
	// 0x2000: 4, less 8: -4 (a quarter of (1 + 1) / 2 = 1: after).
	Face(unit.PrimaryFacing, 0x4000);
	Face(unit.SecondaryFacing, 0x2000);
	// Barrel 0x6000: (24 + 1) / 2 = 12, less 8: 4.
	Face(unit.BarrelFacing, 0x6000);
	Point2D const location{20, 30};
	RectangleStruct const bounds{0, 0, Side, Side};
	Canvas canvas;
	UnitClass::TerrainPaletteSurface = &canvas;
	RectangleStruct const whole{0, 0, 200, 150};

	draws.clear();
	unit.UnitClass::DrawAsSHP(location, bounds, 900, 4);
	Matrix3D const plain = ExpectedBarrel(legs.Matrix, 28, -4, 0, 84, -20, 0.0f, 4);
	Check("barrel after the turret: body, turret, barrel, DrawObject", draws.size() == 4 && draws[0].Kind == 'S'
		&& draws[1].Kind == 'S' && draws[2].Kind == 'V' && draws[3].Kind == 'O');
	if (draws.size() == 4) {
		Asked const & barrel = draws[2];
		Check("barrel: the type's voxel, frame 0, no key or cache, on the canvas", barrel.Voxel == &type.BarrelVoxel
			&& barrel.Frame == 0 && barrel.Key == -1 && barrel.Cache == nullptr && SameRect(barrel.Bounds, whole)
			&& barrel.Location == (Point2D{128, 128}) && barrel.Temp == &canvas);
		Check("barrel: brightness, then 0x2820 and 0", barrel.Brightness == 900 && barrel.Tint == 0x2820
			&& barrel.Unknown10 == 0);
		Matrix3D zero{};
		Check("barrel: the matrix", SameMatrix(barrel.Matrix, plain) && !SameMatrix(plain, zero));
	}
	Check("barrel: the draw matrix asked with key -1", legs.MatricesAsked == 1 && legs.LastKey == -1);
	Check("barrel: weapon 0 asked three times", unit.WeaponsAsked == 3 && unit.LastWeaponIndex == 0);

	// The turret's recoil moves a matrix nothing reads; the barrel's
	// moves the barrel back.
	unit.TurretRecoil.State = 1;
	unit.TurretRecoil.TravelSoFar = 3.0f;
	draws.clear();
	unit.UnitClass::DrawAsSHP(location, bounds, 900, 4);
	Check("turret recoil: no change", draws.size() == 4 && SameMatrix(draws[2].Matrix, plain));
	unit.TurretRecoil.State = 0;
	unit.BarrelRecoil.State = 2;
	unit.BarrelRecoil.TravelSoFar = 2.5f;
	draws.clear();
	unit.UnitClass::DrawAsSHP(location, bounds, 900, 4);
	Matrix3D const recoiled = ExpectedBarrel(legs.Matrix, 28, -4, 0, 84, -20, 2.5f, 4);
	Check("barrel recoil: moved back", draws.size() == 4 && SameMatrix(draws[2].Matrix, recoiled)
		&& !SameMatrix(recoiled, plain));
	unit.BarrelRecoil.State = 0;

	// An Inviso projectile raises the barrel: 0x6000 is 96 of 256, (96 -
	// 64) / 3 + 64 = 74, 0x4A00: (18 + 1) / 2 = 9, less 8: 1.
	bullet.Inviso = true;
	draws.clear();
	unit.UnitClass::DrawAsSHP(location, bounds, 900, 4);
	Check("Inviso, 96: pitch 1", draws.size() == 4
		&& SameMatrix(draws[2].Matrix, ExpectedBarrel(legs.Matrix, 28, -4, 0, 84, -20, 0.0f, 1)));
	// 0xC000 is 192: (64 - 192) / 3 = -42 (toward zero), + 64 = 22, 0x1600:
	// (5 + 1) / 2 = 3, less 8: -5.
	Face(unit.BarrelFacing, 0xC000);
	draws.clear();
	unit.UnitClass::DrawAsSHP(location, bounds, 900, 4);
	Check("Inviso, 192: pitch -5", draws.size() == 4
		&& SameMatrix(draws[2].Matrix, ExpectedBarrel(legs.Matrix, 28, -4, 0, 84, -20, 0.0f, -5)));
	// 0x4000 is 64, not above it: (64 - 64) / 3 + 64 = 64, 0x4000: 0.
	Face(unit.BarrelFacing, 0x4000);
	draws.clear();
	unit.UnitClass::DrawAsSHP(location, bounds, 900, 4);
	Check("Inviso, 64: pitch 0", draws.size() == 4
		&& SameMatrix(draws[2].Matrix, ExpectedBarrel(legs.Matrix, 28, -4, 0, 84, -20, 0.0f, 0)));
	// 0x2000 is 32: (64 - 32) / 3 + 64 = 74, 0x4A00: 1.
	Face(unit.BarrelFacing, 0x2000);
	draws.clear();
	unit.UnitClass::DrawAsSHP(location, bounds, 900, 4);
	Check("Inviso, 32: pitch 1", draws.size() == 4
		&& SameMatrix(draws[2].Matrix, ExpectedBarrel(legs.Matrix, 28, -4, 0, 84, -20, 0.0f, 1)));
	// 0x8000 is 128, the last of the raised run: (128 - 64) / 3 + 64 = 85,
	// 0x5500: (21 + 1) / 2 = 11, less 8: 3. 0x8100 is 129: (64 - 129) / 3
	// = -21, + 64 = 43, 0x2B00: (10 + 1) / 2 = 5, less 8: -3.
	Face(unit.BarrelFacing, 0x8000);
	draws.clear();
	unit.UnitClass::DrawAsSHP(location, bounds, 900, 4);
	Check("Inviso, 128: pitch 3", draws.size() == 4
		&& SameMatrix(draws[2].Matrix, ExpectedBarrel(legs.Matrix, 28, -4, 0, 84, -20, 0.0f, 3)));
	Face(unit.BarrelFacing, 0x8100);
	draws.clear();
	unit.UnitClass::DrawAsSHP(location, bounds, 900, 4);
	Check("Inviso, 129: pitch -3", draws.size() == 4
		&& SameMatrix(draws[2].Matrix, ExpectedBarrel(legs.Matrix, 28, -4, 0, 84, -20, 0.0f, -3)));
	Face(unit.BarrelFacing, 0x2000);
	if constexpr (Fixes::Enabled) {
		// A weapon slot without a type: the pitch left alone (the
		// executable reads it unchecked). 0x2000 itself: (8 + 1) / 2 = 4,
		// less 8: -4.
		unit.Weapon.WeaponType = nullptr;
		unit.Weapon.FLH = CoordStruct{0, 0, 0};
		draws.clear();
		unit.UnitClass::DrawAsSHP(location, bounds, 900, 4);
		Check("no weapon type: pitch as it is (fix)", draws.size() == 4
			&& SameMatrix(draws[2].Matrix, ExpectedBarrel(legs.Matrix, 28, -4, 0, 0, 0, 0.0f, -4)));
		unit.Weapon.WeaponType = &weapon;
	}
	unit.Weapon.FLH = CoordStruct{84, 999, -20};
	bullet.Inviso = false;
	Face(unit.BarrelFacing, 0x6000);

	// The turret's quarter: 0 (0x0000), 3 (0xC000) and 0 again (0xE000,
	// 4 wrapped) draw the barrel first, at 0x2800; 2 (0x8000) after.
	unsigned short const before[] = {0x0000, 0xC000, 0xE000};
	for (unsigned short raw : before) {
		Face(unit.SecondaryFacing, raw);
		draws.clear();
		unit.UnitClass::DrawAsSHP(location, bounds, 900, 4);
		char text[64];
		std::snprintf(text, sizeof text, "barrel before the turret at 0x%04X", raw);
		Check(text, draws.size() == 4 && draws[0].Kind == 'S' && draws[1].Kind == 'V' && draws[1].Tint == 0x2800
			&& draws[2].Kind == 'S' && draws[2].Flags == 0x2820 && draws[3].Kind == 'O');
	}
	Face(unit.SecondaryFacing, 0x8000);
	draws.clear();
	unit.UnitClass::DrawAsSHP(location, bounds, 900, 4);
	Check("barrel after the turret at 0x8000", draws.size() == 4 && draws[1].Kind == 'S' && draws[2].Kind == 'V'
		&& draws[2].Tint == 0x2820);
	// The turn: turret 0x8000 (16, less 8: 8) less body 0.
	Check("barrel: the turret's turn less the body's", draws.size() == 4
		&& SameMatrix(draws[2].Matrix, ExpectedBarrel(legs.Matrix, 28, 8, 0, 84, -20, 0.0f, 4)));

	if constexpr (Fixes::Enabled) {
		// Without a locomotor the barrel is not drawn (a COM error in the
		// executable).
		unit.Locomotor = nullptr;
		draws.clear();
		unit.UnitClass::DrawAsSHP(location, bounds, 900, 4);
		Check("no locomotor: no barrel (fix)", draws.size() == 3 && draws[0].Kind == 'S' && draws[1].Kind == 'S');
		unit.Locomotor = &legs;
	}
	// Half a barrel (no motion data) is not drawn either.
	type.BarrelVoxel.HVA = nullptr;
	draws.clear();
	unit.UnitClass::DrawAsSHP(location, bounds, 900, 4);
	Check("no motion data: no barrel", draws.size() == 3 && draws[2].Kind == 'O');
	type.BarrelVoxel = VoxelStruct{};
	unit.Locomotor = nullptr;
	UnitClass::TerrainPaletteSurface = nullptr;
	VoxelDefaultMatrix = savedCamera;
}

} // namespace

int main()
{
	world = new World;
	static BSurface surface(Side, Side, 1, nullptr);
	screen = &surface;
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Temp = &surface;
	static Recorder recorder;
	static Palette palette(&recorder);
	ShapeButtonClass::PalettePal = &palette.Convert;

	static UnitTypeClass type;
	TestFrames(type);
	TestTurret(type);
	TestBarrel(type);

	ShapeButtonClass::PalettePal = nullptr;
	DSurface::Temp = savedTemp;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
