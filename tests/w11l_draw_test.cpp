// BuildingClass: what goes on top of a building's picture (wave 11b, lower
// range).
// VERIFIES 0x43DA80 (BuildingClass::Draw, slot 313)
// VERIFIES 0x458810 (BuildingClass::GetVoxelBarrelOffsetMatrix)
//
// Expected values by hand from the disassembly, except where a case says
// "model": there the expected transform is built with the converted
// Matrix3D functions (graphics/matrix3dmath.cpp, separately verified) in
// the order the disassembly calls them, and screen positions come from
// TacticalClass::CoordsToClient. The voxel draw (TechnoClass slot 273,
// 0x706640), the voxel camera's transform (0x754BE0, answered here with
// the identity, so a recorded transform is the part's own) and
// CC_Draw_Shape (0x4AED70) are pending seams whose handlers record the
// calls. The door goes through TechnoClass::DrawObject (0x705E00,
// converted in wave 11b) to CC_Draw_Shape; what DrawObject does to it
// (flags, depth less 2, light, tint) is worked out by hand from its
// disassembly, with shadows switched off (TechnoClass::DrawShadows).
#include "w11y_common.h"

#include "airstrike/airstrikeclass.h"
#include "anim/animclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "convert/convertclass.h"
#include "game/globals.h"
#include "graphics/matrix3dmath.h"
#include "graphics/motlib.h"
#include "graphics/voxlib.h"
#include "runtime/fpu.h"
#include "runtime/indexclass.h"
#include "scenario/scenarioclass.h"
#include "unittype/unittypeclass.h"

#include <vector>

using namespace W11y;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

// What happened, in order: 'm' the camera's transform asked, 'v' a voxel
// drawn, 'a' the turret animation drawn, 'o' a shape drawn.
std::vector<char> order;

struct VoxelDraw
{
	VoxelStruct const * Voxel;
	int Frame;
	int Key;
	IndexClass<VoxelCacheStruct *> * Cache;
	RectangleStruct const * Bounds;
	Point2D Location;
	Matrix3D Matrix;
	int Intensity;
	int Tint;
	int Unknown10;
};
std::vector<VoxelDraw> voxels;

Matrix3D * CameraMatrix(Matrix3D * result)
{
	order.push_back('m');
	Matrix3D_MakeIdentity(result);
	return result;
}

void RecordVoxel(TechnoClass *, VoxelStruct const * voxel, int frame, int key, IndexClass<VoxelCacheStruct *> * cache,
	RectangleStruct const * bounds, Point2D const * location, Matrix3D const * matrix, int intensity, int tint, int unknown10)
{
	order.push_back('v');
	voxels.push_back(VoxelDraw{voxel, frame, key, cache, bounds, *location, *matrix, intensity, tint, unknown10});
}

// One CC_Draw_Shape call. The position is copied: DrawObject passes a
// copy of its own.
struct ShapeDraw
{
	Surface * Target;
	ConvertClass * Convert;
	SHPStruct * Shape;
	int Frame;
	Point2D Location;
	RectangleStruct const * Bounds;
	unsigned Flags;
	int Remap;
	int ZAdjust;
	int ZGradient;
	int Brightness;
	int Tint;
	SHPStruct * ZShape;
	int ZFrame;
	int ZOffsetX;
	int ZOffsetY;
};
std::vector<ShapeDraw> shapes;

void RecordShape(Surface * surface, ConvertClass * convert, SHPStruct * shape, int frame, Point2D const * where,
	RectangleStruct const * bounds, unsigned flags, int remap, int zAdjust, int zGradient, int brightness, int tint,
	SHPStruct * zShape, int zFrame, int xOffset, int yOffset)
{
	order.push_back('o');
	shapes.push_back(ShapeDraw{surface, convert, shape, frame, *where, bounds, flags, remap, zAdjust, zGradient, brightness,
		tint, zShape, zFrame, xOffset, yOffset});
}

struct Seams
{
	Seams() : SavedShadows(TechnoClass::DrawShadows) { TechnoClass::DrawShadows = false; }
	~Seams() { TechnoClass::DrawShadows = SavedShadows; }
	bool SavedShadows;
	Pending::Handler Camera{0x754BE0, &CameraMatrix};
	Pending::Handler Voxel{0x706640, &RecordVoxel};
	Pending::Handler Shape{0x4AED70, &RecordShape};
};

void Clear()
{
	order.clear();
	voxels.clear();
	shapes.clear();
}

// The turret animation: records its draws and whether it was visible.
class Anim : public FakeAnim
{
public:
	HouseClass * GetOwningHouse() const override { return nullptr; }
	ObjectTypeClass * GetType() const override { return nullptr; }
	bool DrawIfVisible(RectangleStruct * bounds, bool force, unsigned unknown) override
	{
		order.push_back('a');
		++Draws;
		VisibleWhenDrawn = !Invisible;
		Bounds = bounds;
		Forced = force;
		Unknown = unknown;
		return true;
	}
	int Draws = 0;
	bool VisibleWhenDrawn = false;
	RectangleStruct * Bounds = nullptr;
	bool Forced = false;
	unsigned Unknown = 99;
};

// A linked unit: records its draws; its render position is fixed.
class Link : public FakeUnit
{
public:
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override
	{
		++Draws;
		At = *location;
		Bounds = bounds;
	}
	CoordStruct * GetRenderCoords(CoordStruct * result) const override
	{
		*result = Render;
		return result;
	}
	CoordStruct * GetDestination(CoordStruct * result, TechnoClass *) const override
	{
		*result = Location;
		return result;
	}
	mutable int Draws = 0;
	mutable Point2D At{0, 0};
	mutable RectangleStruct const * Bounds = nullptr;
	CoordStruct Render{0, 0, 0};
};

void Face(FacingClass & facing, unsigned short raw)
{
	facing.DesiredFacing.Raw = raw;
	facing.StartFacing.Raw = raw;
}

unsigned short const East = 0x4000;
unsigned short const South = 0x8000;
unsigned short const West = 0xC000;
unsigned short const North = 0x0000;

struct Site
{
	Site()
	{
		world.Reset();
		Clear();
		Type.Strength = 100;
		Type.Shape = Foundation::_2x2;
		Building.Type = &Type;
		Building.Owner = &House;
		Building.Health = 100;
		Building.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
		Building.CurrentMission = Mission::Guard;
		Building.QueuedMission = Mission::None;
		world.At(5, 5).Intensity_Normal = 600;
		Face(Building.PrimaryFacing, East);
		Face(Building.BarrelFacing, East);
	}
	~Site()
	{
		Unsorted::VPLRead = false;
		Clear();
	}
	HouseClass House;
	BuildingTypeClass Type;
	FakeBuilding Building;
};

Point2D const At{300, 200};
RectangleStruct const Bounds{0, 0, 640, 400};

bool SameMatrix(Matrix3D const & a, Matrix3D const & b)
{
	for (int row = 0; row < 3; ++row) {
		for (int column = 0; column < 4; ++column) {
			if (a.row[row][column] != b.row[row][column]) {
				return false;
			}
		}
	}
	return true;
}

// The angle of `steps` facing steps under the game's rounding (model).
float Angle(int steps)
{
	return FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(steps), -0.19634954084936207));
}

// The identity moved by (x, y, z).
Matrix3D Moved(float x, float y, float z)
{
	Matrix3D matrix;
	Matrix3D_MakeIdentity(&matrix);
	matrix.row[0][3] = x;
	matrix.row[1][3] = y;
	matrix.row[2][3] = z;
	return matrix;
}

void Test_BarrelMatrix()
{
	Site site;
	site.Type.VoxelBarrelOffsetToBuildingPivotPoint = CoordStruct{10, 20, 30};
	site.Type.VoxelBarrelOffsetToRotatePivotPoint = CoordStruct{1, 2, 3};
	site.Type.VoxelBarrelOffsetToPitchPivotPoint = CoordStruct{100, 200, 300};
	site.Type.VoxelBarrelScale = 2.0;
	// Facing east and level: no turn; the three offsets add up and the
	// scale goes on the rotation part only.
	Matrix3D result;
	Matrix3D * const answer = site.Building.BuildingClass::GetVoxelBarrelOffsetMatrix(&result);
	Matrix3D expected = Moved(111.0f, 222.0f, 333.0f);
	expected.row[0][0] = expected.row[1][1] = expected.row[2][2] = 2.0f;
	Check("barrel matrix: answers its argument", answer == &result);
	Check("barrel matrix: the pivots added, scaled by 2", SameMatrix(result, expected));

	// Model: facing south (8 steps from east) and the barrel north (-8).
	Face(site.Building.PrimaryFacing, South);
	Face(site.Building.BarrelFacing, North);
	site.Type.VoxelBarrelScale = 0.5;
	site.Building.BuildingClass::GetVoxelBarrelOffsetMatrix(&result);
	Matrix3D model;
	Matrix3D_MakeIdentity(&model);
	Matrix3D_TranslateX(&model, 10.0f);
	Matrix3D_TranslateY(&model, 20.0f);
	Matrix3D_TranslateZ(&model, 30.0f);
	Matrix3D_RotateZ(&model, Angle(8));
	Matrix3D_TranslateX(&model, 1.0f);
	Matrix3D_TranslateY(&model, 2.0f);
	Matrix3D_TranslateZ(&model, 3.0f);
	Matrix3D_RotateY(&model, -Angle(-8));
	Matrix3D_TranslateX(&model, 100.0f);
	Matrix3D_TranslateY(&model, 200.0f);
	Matrix3D_TranslateZ(&model, 300.0f);
	Matrix3D_ScaleX(&model, 0.5f);
	Matrix3D_ScaleY(&model, 0.5f);
	Matrix3D_ScaleZ(&model, 0.5f);
	Check("barrel matrix: turned and pitched (model)", SameMatrix(result, model));
}

void Test_Tethered()
{
	Seams seams;
	Site site;
	FakeBuilding & building = site.Building;
	UnitTypeClass unitType;
	Link unit;
	unit.Type = &unitType;
	unit.InLimbo = false;
	unit.Render = CoordStruct{6 * 256, 7 * 256, 0};
	Link away;
	away.Type = &unitType;
	away.InLimbo = true;
	FakeBuilding other;
	BuildingTypeClass otherType;
	other.Type = &otherType;
	other.InLimbo = false;
	building.RadioLinks.SetCapacity(4, nullptr);
	building.RadioLinks.Items[0] = &other;
	building.RadioLinks.Items[1] = nullptr;
	building.RadioLinks.Items[2] = &away;
	building.RadioLinks.Items[3] = &unit;
	building.CurrentMission = Mission::Unload;
	building.IsTether = true;

	building.BuildingClass::Draw(At, Bounds);
	Point2D client{0, 0};
	TacticalClass::Instance->CoordsToClient(&unit.Render, &client);
	Check("tethered: the unit on the map is drawn", unit.Draws == 1);
	Check("tethered: at its screen position (CoordsToClient), cut to the rectangle", unit.At.X == client.X
		&& unit.At.Y == client.Y && unit.Bounds == &Bounds);
	Check("tethered: one in limbo and a building are not", away.Draws == 0 && other.BuildingDrawIts == 0);
	Check("tethered: nothing else is drawn", order.empty());

	// Fog of war with a game window: MapClass::IsLocationFogged answers
	// false, so the unit is still drawn.
	void * const savedWindow = Game::hWnd;
	unsigned const savedFlags = ScenarioClass::Instance->SpecialFlags;
	int windowMarker = 0;
	Game::hWnd = &windowMarker;
	ScenarioClass::Instance->SpecialFlags |= 0x1000u;
	building.BuildingClass::Draw(At, Bounds);
	Check("tethered: under fog of war, not fogged, drawn", unit.Draws == 2);
	Game::hWnd = savedWindow;
	ScenarioClass::Instance->SpecialFlags = savedFlags;

	building.IsTether = false;
	building.BuildingClass::Draw(At, Bounds);
	Check("tethered: not tethered, not drawn", unit.Draws == 2);
	building.IsTether = true;
	building.CurrentMission = Mission::Guard;
	building.BuildingClass::Draw(At, Bounds);
	Check("tethered: not unloading, not drawn", unit.Draws == 2);
	building.RadioLinks.Clear();
}

void Test_Door()
{
	Seams seams;
	Site site;
	FakeBuilding & building = site.Building;
	Shape door(20, 20, 8);
	site.Type.DoorAnim = door.Get();
	site.Type.DoorStages = 4;
	world.Rules.ConditionYellow = 0.5;
	building.CurrentMission = Mission::Unload;
	TransitionTimer & timer = building.UnloadTimer;
	int const altitude = TacticalClass::AdjustForZ(0);

	// Opening (11), a quarter done: stage 1.
	timer.State1 = true;
	timer.State2 = true;
	timer.Rate2 = 8;
	timer.ActionTimer.StartTime = Unsorted::CurrentFrame - 2;
	timer.ActionTimer.TimeLeft = 8;
	building.BuildingClass::Draw(At, Bounds);
	Check("door: one shape drawn", shapes.size() == 1);
	if (shapes.size() == 1) {
		ShapeDraw const & d = shapes[0];
		Check("door: the door at stage 1", d.Shape == door.Get() && d.Frame == 1);
		Check("door: at the point, cut to the rectangle", d.Location.X == At.X && d.Location.Y == At.Y
			&& d.Bounds == &Bounds);
		// DrawObject: depth less 2, the temporary surface, no remap (the
		// fake has no colour scheme), flags 0x600 | 0x800 | 0x2000 (depth
		// gradient 0, not -1), the depth not written (no 0x4000).
		CheckIs("door: 5 above the altitude, less 2", d.ZAdjust, -5 - altitude - 2);
		CheckIs("door: the cell's light alone", d.Brightness, 600);
		CheckIs("door: the flags", d.Flags, 0x600u | 0x800u | 0x2000u);
		Check("door: the fixed words, no tint, no depth shape", d.Target == DSurface::Temp && d.Convert == nullptr
			&& d.Remap == 0 && d.ZGradient == 0 && d.Tint == 0 && d.ZShape == nullptr && d.ZFrame == 0
			&& d.ZOffsetX == 0 && d.ZOffsetY == 0);
	}
	Check("door: no redraw asked while opening", !building.NeedsRedraw);
	Clear();

	// Damaged (40 of 100, yellow at 0.5): the damaged set with DamagedDoor.
	building.Health = 40;
	building.BuildingClass::Draw(At, Bounds);
	Check("door: damaged without DamagedDoor, the first set", shapes.size() == 1 && shapes[0].Frame == 1);
	Clear();
	site.Type.DamagedDoor = true;
	building.BuildingClass::Draw(At, Bounds);
	Check("door: damaged with DamagedDoor, stage 1 of the second set", shapes.size() == 1 && shapes[0].Frame == 5);
	Clear();
	building.Health = 100;

	// Closing (10), a quarter done: counted down, 4 - 1.
	timer.State2 = false;
	building.BuildingClass::Draw(At, Bounds);
	Check("door: closing, stage 3", shapes.size() == 1 && shapes[0].Frame == 3 && !building.NeedsRedraw);
	Clear();
	// Closing, done: stage 0 and a redraw asked.
	timer.ActionTimer.StartTime = Unsorted::CurrentFrame - 8;
	building.BuildingClass::Draw(At, Bounds);
	Check("door: closed, stage 0", shapes.size() == 1 && shapes[0].Frame == 0);
	Check("door: closed, a redraw asked", building.NeedsRedraw);
	Clear();
	building.NeedsRedraw = false;
	// Opening, done: 4 is held to 3.
	timer.State2 = true;
	building.BuildingClass::Draw(At, Bounds);
	Check("door: open, held to stage 3", shapes.size() == 1 && shapes[0].Frame == 3 && !building.NeedsRedraw);
	Clear();
	// At rest (00): stage 0, no redraw.
	timer.State1 = false;
	timer.State2 = false;
	building.BuildingClass::Draw(At, Bounds);
	Check("door: at rest, stage 0", shapes.size() == 1 && shapes[0].Frame == 0 && !building.NeedsRedraw);
	Clear();
	// Not unloading: no door.
	building.CurrentMission = Mission::Guard;
	building.BuildingClass::Draw(At, Bounds);
	Check("door: not unloading, nothing", order.empty());
}

// The index into [ColorAdd] the air-strike tint uses: RulesClass's
// LaserTargetColor when it is declared (set to 3 here), else entry 0.
template<class Rules>
int UseLaserTargetColor(Rules & rules)
{
	if constexpr (requires { rules.LaserTargetColor; }) {
		rules.LaserTargetColor = 3;
		return 3;
	} else {
		return 0;
	}
}

struct Voxels
{
	explicit Voxels(Site & site)
	{
		TurretMotion.FrameCount = 3;
		BarrelMotion.FrameCount = 4;
		site.Type.TurretAnimIsVoxel = true;
		site.Type.TurretVoxel.VXL = reinterpret_cast<VoxLib *>(&Marker);
		site.Type.TurretVoxel.HVA = &TurretMotion;
		site.Type.BarrelVoxel.VXL = reinterpret_cast<VoxLib *>(&Marker);
		site.Type.BarrelVoxel.HVA = &BarrelMotion;
		site.Type.TurretOffset = 80;
		site.Type.BuildingAnim[static_cast<int>(BuildingAnimSlot::Turret)].Position = Point2D{7, -3};
		site.Building.TurretAnimFrame = 5;
		Type = &site.Type;
	}
	~Voxels()
	{
		// The type must not free these.
		Type->TurretVoxel = VoxelStruct{};
		Type->BarrelVoxel = VoxelStruct{};
	}
	int Marker = 0;
	MotLib TurretMotion;
	MotLib BarrelMotion;
	BuildingTypeClass * Type;
};

void Test_VoxelTurret()
{
	Seams seams;
	Site site;
	Voxels parts(site);
	FakeBuilding & building = site.Building;
	BuildingTypeClass & type = site.Type;
	Point2D const turretAt{At.X + 7, At.Y - 3};
	Unsorted::VPLRead = true;

	// Facing east: the turret (32-step facing 8, motion frame 5 % 3 = 2),
	// then the barrel (motion frame 0, the turret's key). Both moved out
	// by TurretOffset / 8.
	building.BuildingClass::Draw(At, Bounds);
	Check("turret: camera, turret, camera, barrel", order == std::vector<char>{'m', 'v', 'm', 'v'});
	if (voxels.size() == 2) {
		VoxelDraw const & turret = voxels[0];
		VoxelDraw const & barrel = voxels[1];
		Check("turret: the turret voxel, motion frame 2", turret.Voxel == &type.TurretVoxel && turret.Frame == 2);
		CheckIs("turret: key facing 8, frame 2", turret.Key, 8 | 0x20000);
		Check("turret: the turret cache", turret.Cache == &type.VoxelTurretWeaponCache);
		Check("turret: at the turret animation's place, cut to the rectangle", turret.Location.X == turretAt.X
			&& turret.Location.Y == turretAt.Y && turret.Bounds == &Bounds);
		Check("turret: moved out by 10", SameMatrix(turret.Matrix, Moved(10.0f, 0.0f, 0.0f)));
		Check("turret: lit by the cell, no tint", turret.Intensity == 600 && turret.Tint == 0 && turret.Unknown10 == 0);
		Check("turret: the barrel voxel, motion frame 0", barrel.Voxel == &type.BarrelVoxel && barrel.Frame == 0);
		CheckIs("turret: the barrel under the turret's key", barrel.Key, 8 | 0x20000);
		Check("turret: the barrel cache", barrel.Cache == &type.VoxelTurretBarrelCache);
		Check("turret: the barrel moved out alike", SameMatrix(barrel.Matrix, Moved(10.0f, 0.0f, 0.0f))
			&& barrel.Location.X == turretAt.X && barrel.Location.Y == turretAt.Y);
	}
	Clear();

	// Facing north: the barrel first (model transforms).
	Face(building.PrimaryFacing, North);
	Face(building.BarrelFacing, North);
	building.BuildingClass::Draw(At, Bounds);
	Check("turret north: barrel, then turret", voxels.size() == 2 && voxels[0].Voxel == &type.BarrelVoxel
		&& voxels[1].Voxel == &type.TurretVoxel);
	if (voxels.size() == 2) {
		CheckIs("turret north: key facing 0", voxels[1].Key, 0x20000);
		Matrix3D turret;
		Matrix3D_MakeIdentity(&turret);
		Matrix3D_RotateZ(&turret, Angle(-8));
		Matrix3D_TranslateX(&turret, 10.0f);
		Matrix3D barrel = turret;
		Vector3D<float> const out(turret.row[0][3], turret.row[1][3], turret.row[2][3]);
		Vector3D<float> const back(-out.X, -out.Y, -out.Z);
		Matrix3D_TranslateVector(&barrel, &back);
		Matrix3D_RotateY(&barrel, -Angle(-8));
		Matrix3D_TranslateVector(&barrel, &out);
		Check("turret north: the turret's transform (model)", SameMatrix(voxels[1].Matrix, turret));
		Check("turret north: the barrel's transform (model)", SameMatrix(voxels[0].Matrix, barrel));
	}
	Clear();
	Face(building.PrimaryFacing, East);
	Face(building.BarrelFacing, East);

	// Recoils: the turret's moves the turret back, the barrel's the
	// barrel; either drops the key both are drawn under.
	building.TurretRecoil.State = 1;
	building.TurretRecoil.TravelSoFar = 2.5f;
	building.BuildingClass::Draw(At, Bounds);
	Check("recoil: the turret back by 2.5, no key", voxels.size() == 2 && voxels[0].Key == -1 && voxels[1].Key == -1
		&& SameMatrix(voxels[0].Matrix, Moved(7.5f, 0.0f, 0.0f)) && SameMatrix(voxels[1].Matrix, Moved(10.0f, 0.0f, 0.0f)));
	Clear();
	building.TurretRecoil.State = 0;
	building.BarrelRecoil.State = 3;
	building.BarrelRecoil.TravelSoFar = 1.5f;
	building.BuildingClass::Draw(At, Bounds);
	Check("recoil: the barrel back by 1.5, no key", voxels.size() == 2 && voxels[0].Key == -1 && voxels[1].Key == -1
		&& SameMatrix(voxels[0].Matrix, Moved(10.0f, 0.0f, 0.0f)) && SameMatrix(voxels[1].Matrix, Moved(8.5f, 0.0f, 0.0f)));
	Clear();
	building.BarrelRecoil.State = 0;

	// Without the voxel palette, keys are -1 (the frame bits or'd in
	// change nothing).
	Unsorted::VPLRead = false;
	building.BuildingClass::Draw(At, Bounds);
	Check("no VPL: no keys", voxels.size() == 2 && voxels[0].Key == -1 && voxels[1].Key == -1);
	Clear();
	Unsorted::VPLRead = true;

	// The air-strike tint (colour mode 0: 0x4205 for (0x10, 0x21, 0x05)).
	int const entry = UseLaserTargetColor(world.Rules);
	ColorStruct const savedColour = world.Rules.ColorAdd[entry];
	world.Rules.ColorAdd[entry] = ColorStruct{0x10, 0x21, 0x05};
	int const savedMode = Drawing::ColorMode;
	Drawing::ColorMode = 0;
	int airstrikeMarker = 0;
	building.Airstrike = reinterpret_cast<AirstrikeClass *>(&airstrikeMarker); // only tested against null
	// The world's cells start under the shroud: no tint at all.
	building.BuildingClass::Draw(At, Bounds);
	Check("tint: none on a shrouded centre cell", voxels.size() == 2 && voxels[0].Tint == 0 && voxels[1].Tint == 0);
	Clear();
	for (int y = 5; y <= 6; ++y) {
		for (int x = 5; x <= 6; ++x) {
			world.At(x, y).AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped);
		}
	}
	building.BuildingClass::Draw(At, Bounds);
	Check("tint: the air strike's colour on both", voxels.size() == 2 && voxels[0].Tint == 0x4205
		&& voxels[1].Tint == 0x4205);
	Clear();
	for (int y = 5; y <= 6; ++y) {
		for (int x = 5; x <= 6; ++x) {
			world.At(x, y).AltFlags = 0;
		}
	}
	building.Airstrike = nullptr;
	Drawing::ColorMode = savedMode;
	world.Rules.ColorAdd[entry] = savedColour;

	// Being built up: nothing, unless Artillary.
	building.CurrentMission = Mission::Construction;
	type.BuildingAnimFrame[0].Start = 0;
	type.BuildingAnimFrame[0].Count = 5;
	building.Animation.Value = 3;
	building.BuildingClass::Draw(At, Bounds);
	Check("build-up: nothing drawn", order.empty());
	type.Artillary = true;
	building.BuildingClass::Draw(At, Bounds);
	Check("build-up: Artillary draws", voxels.size() == 2);
	Clear();
	type.Artillary = false;
	building.Animation.Value = 4; // the last build-up frame
	building.BuildingClass::Draw(At, Bounds);
	Check("build-up: at the last frame, drawn", voxels.size() == 2);
	Clear();
	building.CurrentMission = Mission::Guard;
	building.QueuedMission = Mission::Construction;
	building.Animation.Value = 0;
	building.BuildingClass::Draw(At, Bounds);
	Check("build-up: queued Construction counts", order.empty());
	building.QueuedMission = Mission::None;
	building.CurrentMission = Mission::Selling;
	building.Animation.Value = 1;
	building.BuildingClass::Draw(At, Bounds);
	Check("selling: nothing drawn past the first stage", order.empty());
	building.Animation.Value = 0;
	building.BuildingClass::Draw(At, Bounds);
	Check("selling: drawn at the first stage", voxels.size() == 2);
	Clear();
	building.CurrentMission = Mission::Guard;

	// No turret voxel: the barrel alone, its own frame (5 % 4) and key.
	type.TurretVoxel.VXL = nullptr;
	building.BuildingClass::Draw(At, Bounds);
	Check("barrel only: one draw", order == std::vector<char>{'m', 'v'});
	if (voxels.size() == 1) {
		VoxelDraw const & barrel = voxels[0];
		Check("barrel only: the barrel voxel, motion frame 1", barrel.Voxel == &type.BarrelVoxel && barrel.Frame == 1);
		CheckIs("barrel only: key facing 8, frame 1", barrel.Key, 8 | 0x10000);
		Check("barrel only: the barrel cache, at the turret's place", barrel.Cache == &type.VoxelTurretBarrelCache
			&& barrel.Location.X == turretAt.X && barrel.Location.Y == turretAt.Y);
		Check("barrel only: no move", SameMatrix(barrel.Matrix, Moved(0.0f, 0.0f, 0.0f)));
	}
	Clear();
	// No barrel motion either: nothing.
	type.BarrelVoxel.HVA = nullptr;
	building.BuildingClass::Draw(At, Bounds);
	Check("no voxels: nothing drawn", order.empty());
	type.TurretAnimIsVoxel = false;
	type.TurretVoxel.VXL = reinterpret_cast<VoxLib *>(&parts.Marker);
	type.BarrelVoxel.HVA = &parts.BarrelMotion;
	building.BuildingClass::Draw(At, Bounds);
	Check("not a voxel turret: nothing drawn", order.empty());
}

void Test_VoxelBarrel()
{
	Seams seams;
	Site site;
	Voxels parts(site);
	FakeBuilding & building = site.Building;
	BuildingTypeClass & type = site.Type;
	type.TurretAnimIsVoxel = false;
	type.BarrelAnimIsVoxel = true;
	type.VoxelBarrelScale = 1.0;
	type.VoxelBarrelOffsetToBuildingPivotPoint = CoordStruct{4, 0, 0};
	Anim anim;
	building.Anims[static_cast<int>(BuildingAnimSlot::Turret)] = &anim;
	anim.Invisible = true;
	Unsorted::VPLRead = true;
	Point2D const turretAt{At.X + 7, At.Y - 3};

	// Facing east: (8 + 28) % 32 = 4, the animation goes behind.
	building.BuildingClass::Draw(At, Bounds);
	Check("barrel anim east: animation, then the barrel", order == std::vector<char>{'a', 'm', 'v'});
	Check("barrel anim: drawn visible over the view, forced", anim.VisibleWhenDrawn
		&& anim.Bounds == &DSurface::ViewBounds && anim.Forced && anim.Unknown == 0);
	Check("barrel anim: hidden again", anim.Invisible);
	if (voxels.size() == 1) {
		VoxelDraw const & barrel = voxels[0];
		Check("barrel anim: the barrel voxel, frame 0, no key", barrel.Voxel == &type.BarrelVoxel && barrel.Frame == 0
			&& barrel.Key == -1);
		Check("barrel anim: the main cache, at the turret's place", barrel.Cache == &type.VoxelMainCache
			&& barrel.Location.X == turretAt.X && barrel.Location.Y == turretAt.Y);
		Check("barrel anim: GetVoxelBarrelOffsetMatrix's transform", SameMatrix(barrel.Matrix, Moved(4.0f, 0.0f, 0.0f)));
	}
	Clear();

	// Facing west: (24 + 28) % 32 = 20, in front.
	Face(building.PrimaryFacing, West);
	building.BuildingClass::Draw(At, Bounds);
	Check("barrel anim west: the barrel, then the animation", order == std::vector<char>{'m', 'v', 'a'});
	Clear();

	// 0x818CB4 clear: the animation is drawn as it is (hidden).
	Unsorted::ShowTurretAnimWithBarrel = false;
	building.BuildingClass::Draw(At, Bounds);
	Check("barrel anim: left hidden for its draw", anim.Draws == 3 && !anim.VisibleWhenDrawn && anim.Invisible);
	Unsorted::ShowTurretAnimWithBarrel = true;
	Clear();

	// No animation: the barrel alone. Being built up: nothing, even
	// Artillary.
	building.Anims[static_cast<int>(BuildingAnimSlot::Turret)] = nullptr;
	building.BuildingClass::Draw(At, Bounds);
	Check("barrel anim: no animation, the barrel alone", order == std::vector<char>{'m', 'v'});
	Clear();
	building.CurrentMission = Mission::Construction;
	type.BuildingAnimFrame[0].Count = 5;
	building.Animation.Value = 0;
	type.Artillary = true;
	building.BuildingClass::Draw(At, Bounds);
	Check("barrel anim: being built up, nothing", order.empty());
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	Test_BarrelMatrix();
	Test_Tethered();
	Test_Door();
	Test_VoxelTurret();
	Test_VoxelBarrel();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
