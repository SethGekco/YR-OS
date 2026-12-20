#include "building/buildingclass.h"

#include "anim/animclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "drawing/shapedraw.h"
#include "factory/factoryclass.h"
#include "game/globals.h"
#include "graphics/matrix3dmath.h"
#include "graphics/motlib.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "graphics/voxlib.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "library/delta2.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma12.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "radar/radarclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/indexclass.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "types/technotypeclass.h"
#include "ui/shapebuttonclass.h"

SHPStruct * BuildingClass::BuildingZShape = nullptr; // 0x89DDBC

namespace {

// The colour word DrawIt adds to the picture for entry `index` of
// [ColorAdd]. The executable's switch on the screen's colour mode has no
// breaks: mode 2 ors three packings together, mode 1 the last two, any
// other mode only the last (kept). The bytes are packed unmasked, so red
// spills past bit 15 and green into red's bits (kept); the bits above the
// word are dropped here, where the executable ors in what the address
// arithmetic before left in the upper halves of its registers.
unsigned TintWord(int index)
{
	ColorStruct const & colour = RulesClass::Instance->ColorAdd[index]; // +0x1874, unchecked
	unsigned const red = colour.R;
	unsigned const green = colour.G;
	unsigned const blue = colour.B;
	int const mode = Drawing::GetColorMode();
	unsigned word = 0;
	if (mode == 2) {
		word |= (((red << 6) | green) << 5) | blue;
	}
	if (mode == 1 || mode == 2) {
		word |= ((((green >> 1) | (red << 5)) << 6) | blue);
	}
	word |= ((((green >> 1) | (red << 5)) << 5) | blue);
	return word & 0xFFFFu;
}

// The cell under a lepton position, each coordinate divided by 256 toward
// zero (the sign-corrected shift the executable inlines).
CellStruct CellUnder(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>((coords.X + ((coords.X >> 31) & 0xFF)) >> 8),
		static_cast<short>((coords.Y + ((coords.Y >> 31) & 0xFF)) >> 8)};
}

} // namespace

// gamemd 0x43D290 BuildingClass::DrawIt(Point2D const *, RectangleStruct const *) const
// (Ghidra's FUN_0043D290; slot 69 of BuildingClass's vtable. From the
// disassembly: the pseudocode loses the arguments of the draw calls.)
void BuildingClass::DrawIt(Point2D const * location, RectangleStruct const * bounds) const
{
	CellStruct temporary;
	CellStruct const origin = *GetMapCoords(&temporary); // slot 110
	SHPStruct * shape = GetImage();                      // slot 27
	if (shape == nullptr) {
		return;
	}
	// A building that is sold from its build-up state hides its
	// animations. (The null test of `this` and the kind test are the
	// executable's inlined cast.)
	if (WhatAmI() == AbstractType::Building && BState == 0 && GetCurrentMission() == Mission::Selling) { // slots 11, 97
		for (AnimClass * anim : Anims) { // +0x55C
			if (anim != nullptr) {
				anim->Invisible = true; // +0x19D
			}
		}
	}
	BuildingTypeClass const * const type = Type; // +0x520
	if (type->InvisibleInGame) { // +0x1701
		return;
	}
	int zAdjust = type->NormalZAdjust; // +0x1520
	int zShapeX = 198;
	int zShapeY = 446;

	// A unit driving out under a roof: the first radio link is a jumpjet
	// or a balloon hoverer.
	bool roof = false;
	if (GetCurrentMission() == Mission::Unload) {
		if (TechnoClass const * const link = GetNthLink(0)) {
			if (link->GetTechnoType()->JumpJet || link->GetTechnoType()->BalloonHover) { // slot 33, asked twice; +0xD94, +0xD6A
				roof = true;
			}
		}
	}

	unsigned tint = 0;
	// LIBRARY Delta6 (Phobos 0.5's fix): not for a strike of its own.
	if (Airstrike != nullptr && !(Library::Points && Library::Delta6::Strike_Owner(this, Airstrike))) { // +0x294
		// LIBRARY Delta6 LaserTargetColor= (Phobos 0.5): the designator's.
		tint |= TintWord(Library::Points ? Library::Delta6::Laser_Color(Airstrike, RulesClass::Instance->LaserTargetColor)
										: RulesClass::Instance->LaserTargetColor); // +0x18A4
	}
	// LIBRARY Delta4 (Phobos 0.4): the Iron Curtain's own colour too.
	if (IsIronCurtained() && (ForceShielded == 1 || (Library::Points && Library::Delta4::Curtain_Tinted(this)))) { // slot 88; +0x1C4
		tint |= TintWord(Library::Points ? Library::Delta4::Curtain_Color(this, RulesClass::Instance->ForceShieldColor)
										: RulesClass::Instance->ForceShieldColor); // +0x18B0
	}
	CoordStruct centre;
	GetCoords(&centre); // slot 18
	if (MapClass::Instance.GetCellAt(CellUnder(centre))->IsShrouded()) {
		tint = 0;
	}

	if (GetCurrentMission() == Mission::Open
		&& (UnloadTimer.AreStates11() || UnloadTimer.AreStates10() || UnloadTimer.AreStates01())) { // +0x350
		// A gate on the move: the stage is the transition's share of
		// GateStages (the x87 product, truncated), counted down while
		// closing.
		int const stages = type->GateStages; // +0x16F8
		int stage = FPU::Ftol(FPU::Chop_Multiply(UnloadTimer.PercentageDone(), static_cast<double>(stages)));
		if (UnloadTimer.AreStates10()) {
			stage = stages - stage;
		}
		if (UnloadTimer.AreStates00()) {
			stage = 0;
		}
		if (UnloadTimer.AreStates01()) {
			stage = stages - 1;
		}
		if (stage >= stages) {
			stage = stages - 1;
		}
		if (stage < 0) {
			stage = 0;
		}
		SHPStruct * const gate = GetImage(); // slot 27, asked again
		// fcomp against ConditionYellow with C0 | C3: the damaged set for
		// "not above" (an unordered compare included).
		int const first = GetHealthPercentage() > RulesClass::Instance->ConditionYellow ? 0 : stages + 1;
		// The gate is drawn with the cell's light alone (no ExtraLight).
		int const light = static_cast<short>(MapClass::Instance.GetCellAt(origin)->Intensity_Normal); // +0x10A
		int const height = TacticalClass::AdjustForZ(GetZ()); // slot 116
		DrawObject(gate, first + stage, location, bounds, 0, 0x100, zAdjust - height, 2, true, light,
			static_cast<int>(tint), nullptr, 0, 0, 0, 0); // 0x705E00
		return;
	}

	if (GetCurrentMission() == Mission::Unload) {
		if (roof) {
			if (type->RoofDeployingAnim != nullptr) { // +0x14FC
				shape = type->RoofDeployingAnim;
				zAdjust = -40;
			}
		} else if (type->DeployingAnim != nullptr) { // +0x14E4
			shape = type->DeployingAnim;
			zAdjust = -20;
		}
	}
	Mission const mission = GetCurrentMission();
	// LIBRARY Delta4 ZShapePointMove.OnBuildup= (Phobos 0.4).
	if ((mission != Mission::Construction && mission != Mission::Selling)
		|| (Library::Points && Library::Delta4::ZShape_On_Buildup(type))) {
		zShapeX = type->ZShapePointMove.X + 198; // +0x1530
		zShapeY = type->ZShapePointMove.Y + 446;
	}
	int const cellsDown = type->GetFoundationHeight(false);
	int const cellsAcross = type->GetFoundationWidth();
	Point2D const span{cellsAcross * 256 - 256, cellsDown * 256 - 256};
	Point2D moved;
	// 0x887324, unchecked as in the original (the function reads nothing
	// of the view).
	TacticalClass::Instance->AdjustForZShapeMove(&moved, &span);
	zShapeX -= moved.X;
	zShapeY -= moved.Y;
	// The depth shape (BUILDNGZ.SHA) covers footprints up to seven cells
	// across.
	SHPStruct * const zShape = type->GetFoundationWidth() >= 8 ? nullptr : BuildingZShape;

	if (bounds->Height > 0) {
		// The shape number, held to the first half of the frames (the
		// second half are the shadows); GetShapeNumber is asked twice.
		int frame;
		if (GetShapeNumber() < shape->Frames / 2) {
			frame = GetShapeNumber();
		} else {
			frame = shape->Frames / 2;
		}
		int const light = static_cast<short>(MapClass::Instance.GetCellAt(origin)->Intensity_Normal)
			+ static_cast<short>(type->ExtraLight); // +0x10A; type +0x1548
		int const height = TacticalClass::AdjustForZ(GetZ()); // slot 116
		DrawObject(shape, frame, location, bounds, 0, 0x100, zAdjust - height, 2, true, light, static_cast<int>(tint),
			zShape, 0, zShapeX, zShapeY, 0); // 0x705E00
	}

	// LIBRARY Delta4 (Phobos 0.4): none under the build-up shape.
	if (type->BibShape != nullptr && BState != 0 // +0x1518; +0x534
		&& !(Library::Points && Library::Delta4::Bib_Hidden(this))) {
		int const light = static_cast<short>(MapClass::Instance.GetCellAt(origin)->Intensity_Normal)
			+ static_cast<short>(type->ExtraLight);
		int const height = TacticalClass::AdjustForZ(GetZ());
		int const frame = GetShapeNumber();
		DrawObject(type->BibShape, frame, location, bounds, 0, 0x100, -1 - height, 0, true, light,
			static_cast<int>(tint), nullptr, 0, 0, 0, 0); // 0x705E00
	}

	if (GetCurrentMission() != Mission::Unload) {
		return;
	}
	// What shows under the open door: frame 1 when damaged.
	SHPStruct * const under = roof ? type->UnderRoofDoorAnim : type->UnderDoorAnim; // +0x1504, +0x14EC
	if (under == nullptr) {
		return;
	}
	int const frame = GetHealthPercentage() > RulesClass::Instance->ConditionYellow ? 0 : 1;
	int const light = static_cast<short>(MapClass::Instance.GetCellAt(origin)->Intensity_Normal)
		+ static_cast<short>(type->ExtraLight);
	int const height = TacticalClass::AdjustForZ(GetZ());
	DrawObject(under, frame, location, bounds, 0, 0x100, -height, 0, true, light, static_cast<int>(tint), nullptr, 0,
		0, 0, 0); // 0x705E00
}

namespace {

// -pi/16, the double at 0x7E4408: the turn of one of 32 facing steps.
constexpr double NegativePiBy16 = -0.19634954084936207;

// The 32-step direction of `facing` counted from east (8 steps taken off
// the one from north), as the executable inlines it.
int Direction32FromEast(DirStruct const & facing)
{
	return static_cast<int>((((static_cast<unsigned>(facing.Raw) >> 10) + 1) >> 1) & 0x1F) - 8;
}

// The angle of `steps` facing steps as the float Matrix3D's rotations take
// (fild, fmul by 0x7E4408, fstp DWORD under the game's rounding).
float StepAngle(int steps)
{
	return FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(steps), NegativePiBy16));
}

// An int stored as a float (fild, fstp DWORD).
float IntToFloat(int value)
{
	return FPU::Chop_To_Float(static_cast<double>(value));
}

// Whether a building is part-way through its build-up (its current or
// queued mission Construction and the animation short of the build-up
// state's last frame) or through being sold (Selling past the first
// stage). Read from the fields as the executable does.
bool Unfolding(BuildingClass const & building, BuildingTypeClass const * type)
{
	bool constructing = false;
	if ((building.CurrentMission == Mission::Construction || building.QueuedMission == Mission::Construction) // +0xAC, +0xB4
		&& building.Animation.Value < type->BuildingAnimFrame[0].Count + type->BuildingAnimFrame[0].Start - 1) { // +0xF8; +0xF08, +0xF04
		constructing = true;
	}
	return (building.CurrentMission == Mission::Selling && building.Animation.Value > 0) || constructing;
}

// One voxel part drawn as BuildingClass::Draw does: the cell's light read
// first, then the voxel camera's transform (0x754BE0) times `matrix`, then
// TechnoClass's slot 273.
void DrawVoxelPart(BuildingClass * building, CellStruct const & origin, VoxelStruct const * voxel, int frame, int key,
	IndexClass<VoxelCacheStruct *> * cache, RectangleStruct const & rect, Point2D const & at, Matrix3D const & matrix,
	int tint)
{
	int const light = static_cast<short>(MapClass::Instance.GetCellAt(origin)->Intensity_Normal); // +0x10A
	Matrix3D camera;
	Matrix3D const * const view = GetVoxelDefaultMatrix(&camera); // 0x754BE0
	Matrix3D product;
	Matrix3D_MatrixMultiply(&product, view, &matrix); // 0x5AF980
	building->DrawVoxel(*voxel, frame, key, cache, &rect, &at, &product, light, tint, 0); // slot 273
}

// The turret animation drawn beside the voxel barrel: made visible for
// the draw when 0x818CB4 says so, drawn over the whole view (DSurface's
// ViewBounds itself handed over) and hidden again.
void DrawTurretAnim(AnimClass * anim)
{
	if (Unsorted::ShowTurretAnimWithBarrel) { // 0x818CB4
		anim->Invisible = false; // +0x19D
	}
	anim->DrawIfVisible(&DSurface::ViewBounds, true, 0); // slot 65; 0x886FA0
	anim->Invisible = true;
}

} // namespace

// gamemd 0x43DA80 BuildingClass::Draw(Point2D const &, RectangleStruct const &)
void BuildingClass::Draw(Point2D const & point, RectangleStruct const & rect)
{
	CellStruct temporary;
	CellStruct const origin = *GetMapCoords(&temporary); // slot 110

	// A unit driving out of a tethered building: the building draws what
	// is linked to it on top. The four transition tests cover every
	// state; they are asked as in the original.
	if (GetCurrentMission() == Mission::Unload // slot 97
		&& (UnloadTimer.AreStates11() || UnloadTimer.AreStates01() || UnloadTimer.AreStates00()
			|| UnloadTimer.AreStates10()) // +0x350
		&& IsTether) { // +0x418
		for (int i = 0; i < RadioLinks.Capacity; ++i) { // +0xE8, read again on every pass
			TechnoClass * const link = GetNthLink(i); // 0x65AD40
			if (link == nullptr || link->InLimbo || link->WhatAmI() == AbstractType::Building) { // +0x81; slot 11
				continue;
			}
			CoordStruct buffer;
			CoordStruct destination = *link->GetDestination(&buffer, nullptr); // slot 19
			// Quirk kept: the height tested is the link's own.
			destination.Z = link->Location.Z; // +0x9C
			if (Game::hWnd != nullptr && !Unsorted::ArmageddonMode // 0xB73550, 0xA8ED6B
				&& (ScenarioClass::Instance->SpecialFlags & 0x1000u) != 0) { // 0xA8B230; FogOfWar
				CoordStruct const location = link->Location;
				if (MapClass::Instance.IsLocationFogged(location) || MapClass::Instance.IsLocationFogged(destination)) { // 0x5865E0
					continue;
				}
			}
			CoordStruct render;
			Point2D client;
			TacticalClass::Instance->CoordsToClient(link->GetRenderCoords(&render), &client); // slot 43; 0x887324, 0x6D2140
			link->DrawIt(&client, &rect); // slot 69
		}
	}

	// The tint: the airstrike's laser colour, the force shield's (both
	// [ColorAdd] entries), none on a shrouded cell.
	unsigned tint = 0;
	// LIBRARY Delta6 (Phobos 0.5's fix): not for a strike of its own.
	if (Airstrike != nullptr && !(Library::Points && Library::Delta6::Strike_Owner(this, Airstrike))) { // +0x294
		// LIBRARY Delta6 LaserTargetColor= (Phobos 0.5): the designator's.
		tint = TintWord(Library::Points ? Library::Delta6::Laser_Color(Airstrike, RulesClass::Instance->LaserTargetColor)
									   : RulesClass::Instance->LaserTargetColor); // +0x18A4
	}
	// LIBRARY Delta4 (Phobos 0.4): the Iron Curtain's own colour too.
	if (IsIronCurtained() && (ForceShielded == 1 || (Library::Points && Library::Delta4::Curtain_Tinted(this)))) { // slot 88; +0x1C4
		tint |= TintWord(Library::Points ? Library::Delta4::Curtain_Color(this, RulesClass::Instance->ForceShieldColor)
										: RulesClass::Instance->ForceShieldColor); // +0x18B0
	}
	CoordStruct centre;
	if (MapClass::Instance.GetCellAt(CellUnder(*GetCoords(&centre)))->IsShrouded()) { // slot 18; 0x487950
		tint = 0;
	}

	BuildingTypeClass const * type = Type; // +0x520
	if (GetCurrentMission() == Mission::Unload && type->DoorAnim != nullptr // +0x150C
		&& (UnloadTimer.AreStates00() || UnloadTimer.AreStates11() || UnloadTimer.AreStates10()
			|| UnloadTimer.AreStates01())) {
		// The door's stage: the transition's share of DoorStages (fimul,
		// truncated), counted down while closing, held in range; the
		// damaged set follows the first when DamagedDoor.
		int stage = FPU::Ftol(FPU::Chop_Multiply(UnloadTimer.PercentageDone(), static_cast<double>(type->DoorStages))); // +0xF00
		if (UnloadTimer.AreStates10()) {
			stage = type->DoorStages - stage;
		}
		if (UnloadTimer.AreStates00()) {
			stage = 0;
		}
		if (stage >= type->DoorStages) {
			stage = type->DoorStages - 1;
		}
		if (stage < 0) {
			stage = 0;
		}
		// fcomp with C0 | C3: damaged when "not above" ConditionYellow.
		if (!(GetHealthPercentage() > RulesClass::Instance->ConditionYellow) && type->DamagedDoor) { // +0x1700
			stage += type->DoorStages;
		}
		int const height = TacticalClass::AdjustForZ(GetZ()); // slot 116
		int const light = static_cast<short>(MapClass::Instance.GetCellAt(origin)->Intensity_Normal); // +0x10A
		DrawObject(type->DoorAnim, stage, &point, &rect, 0, 0x100, -5 - height, 0, false, light, 0, nullptr, 0, 0, 0,
			0); // 0x705E00
		// A door closed again asks for the building to be drawn anew.
		if (UnloadTimer.AreStates10() && stage == 0) {
			NeedsRedraw = true; // +0x80
		}
	}

	type = Type;
	if (type->TurretAnimIsVoxel) { // +0x16C5
		if (Unfolding(*this, type) && !type->Artillary) { // +0x16CA
			return;
		}
		// The cache keys: the turret's 32-step facing (asked twice) when
		// voxels are cached, -1 otherwise; the motion frame goes in the
		// third byte.
		int turretKey = -1;
		int barrelKey = -1;
		if (Unsorted::VPLRead) { // 0x887418
			turretKey = Direction32FromEast(PrimaryFacing.Current()) + 8; // +0x388
			barrelKey = Direction32FromEast(PrimaryFacing.Current()) + 8;
		}
		int turretFrame = 0;
		if (type->TurretVoxel.HVA != nullptr) { // +0xBC
			turretFrame = TurretAnimFrame % static_cast<int>(type->TurretVoxel.HVA->FrameCount); // +0x148; +0x8, idiv
		}
		int barrelFrame = 0;
		if (type->BarrelVoxel.HVA != nullptr) { // +0xC4
			barrelFrame = TurretAnimFrame % static_cast<int>(type->BarrelVoxel.HVA->FrameCount);
		}
		turretKey |= (turretFrame & 0xFF) << 16;
		barrelKey |= (barrelFrame & 0xFF) << 16;

		Matrix3D turret;
		Matrix3D_MakeIdentity(&turret); // 0x5AE860
		BuildingTypeClass::BuildingAnimData const & anim = type->BuildingAnim[static_cast<int>(BuildingAnimSlot::Turret)];
		if (type->TurretVoxel.VXL != nullptr) { // +0xB8
			Matrix3D_RotateZ(&turret, StepAngle(Direction32FromEast(PrimaryFacing.Current()))); // 0x5AF1A0
			Matrix3D_TranslateX(&turret, IntToFloat(type->TurretOffset / 8)); // +0x720; 0x5AE980
			if constexpr (Library::Points) {
				// LIBRARY Delta2 TurretOffset=F,L,H (Phobos 0.2).
				Library::Delta2::Turret_Draw(&turret, type, 0.125);
			}
			// The barrel starts from the turret's transform, moved back to
			// the turret's pivot, recoils, pitches and is moved out again.
			Vector3D<float> const out(turret.row[0][3], turret.row[1][3], turret.row[2][3]);
			Vector3D<float> const back(-out.X, -out.Y, -out.Z);
			Matrix3D barrel = turret;
			Matrix3D_TranslateVector(&barrel, &back); // 0x5AE8F0
			if (TurretRecoil.State != 0) { // +0x3F0
				Matrix3D_TranslateX(&turret, -TurretRecoil.TravelSoFar); // +0x3EC
				turretKey = -1;
			}
			if (BarrelRecoil.State != 0) { // +0x410
				Matrix3D_TranslateX(&barrel, -BarrelRecoil.TravelSoFar); // +0x40C
				// Quirk kept: the turret's key is dropped, which the barrel
				// is drawn under (below).
				turretKey = -1;
			}
			Matrix3D_RotateY(&barrel, -StepAngle(Direction32FromEast(BarrelFacing.Current()))); // +0x370; 0x5AF080
			Matrix3D_TranslateVector(&barrel, &out);
			Point2D const at{point.X + anim.Position.X, point.Y + anim.Position.Y}; // +0x11E0, +0x11E4

			// The barrel goes after the turret when the facing's eighth
			// (rounded) is 1 or 2 within its quarter, before it otherwise
			// (the original asks the facing a second time for the "< 3").
			// Quirk kept: in this branch the barrel is drawn with motion
			// frame 0 and under the turret's key.
			int const eighth = static_cast<int>(((static_cast<unsigned>(PrimaryFacing.Current().Raw) >> 13) + 1) >> 1) & 3;
			bool const barrelAfter = eighth != 0 && eighth < 3;
			bool const hasBarrel = type->BarrelVoxel.VXL != nullptr && type->BarrelVoxel.HVA != nullptr; // +0xC0, +0xC4
			if (!barrelAfter && hasBarrel) {
				DrawVoxelPart(this, origin, &type->BarrelVoxel, 0, turretKey,
					const_cast<IndexClass<VoxelCacheStruct *> *>(&type->VoxelTurretBarrelCache), rect, at, barrel,
					static_cast<int>(tint)); // +0x280
			}
			DrawVoxelPart(this, origin, &type->TurretVoxel, turretFrame, turretKey,
				const_cast<IndexClass<VoxelCacheStruct *> *>(&type->VoxelTurretWeaponCache), rect, at, turret,
				static_cast<int>(tint)); // +0x258
			if (barrelAfter && hasBarrel) {
				DrawVoxelPart(this, origin, &type->BarrelVoxel, 0, turretKey,
					const_cast<IndexClass<VoxelCacheStruct *> *>(&type->VoxelTurretBarrelCache), rect, at, barrel,
					static_cast<int>(tint));
			}
			return;
		}
		// No turret: the barrel alone, turned and pitched about the
		// identity's (zero) translation.
		if (type->BarrelVoxel.VXL == nullptr || type->BarrelVoxel.HVA == nullptr) {
			return;
		}
		Vector3D<float> const out(turret.row[0][3], turret.row[1][3], turret.row[2][3]);
		Vector3D<float> const back(-out.X, -out.Y, -out.Z);
		Matrix3D_TranslateVector(&turret, &back);
		Matrix3D_RotateZ(&turret, StepAngle(Direction32FromEast(PrimaryFacing.Current())));
		Matrix3D_RotateY(&turret, -StepAngle(Direction32FromEast(BarrelFacing.Current())));
		Matrix3D_TranslateVector(&turret, &out);
		Point2D const at{point.X + anim.Position.X, point.Y + anim.Position.Y};
		DrawVoxelPart(this, origin, &type->BarrelVoxel, barrelFrame, barrelKey,
			const_cast<IndexClass<VoxelCacheStruct *> *>(&type->VoxelTurretBarrelCache), rect, at, turret,
			static_cast<int>(tint));
		return;
	}

	if (!type->BarrelAnimIsVoxel) { // +0x16C6
		return;
	}
	// A voxel barrel on a shape turret: not while built up or sold.
	if (Unfolding(*this, type)) {
		return;
	}
	Matrix3D buffer;
	Matrix3D const barrel = *GetVoxelBarrelOffsetMatrix(&buffer); // 0x458810
	// The turret animation goes behind the barrel when the facing, moved
	// on by 0x818CB0 (28) steps, is at most 16, in front otherwise.
	int const facing = (Direction32FromEast(PrimaryFacing.Current()) + 8 + Unsorted::BarrelTurretFacingBias) % 32; // 0x818CB0
	bool const behind = facing <= 16;
	AnimClass * const turretAnim = Anims[static_cast<int>(BuildingAnimSlot::Turret)]; // +0x580
	if (behind && turretAnim != nullptr) {
		DrawTurretAnim(turretAnim);
	}
	BuildingTypeClass::BuildingAnimData const & anim = Type->BuildingAnim[static_cast<int>(BuildingAnimSlot::Turret)];
	Point2D const at{point.X + anim.Position.X, point.Y + anim.Position.Y};
	DrawVoxelPart(this, origin, &Type->BarrelVoxel, 0, -1, const_cast<IndexClass<VoxelCacheStruct *> *>(&Type->VoxelMainCache),
		rect, at, barrel, static_cast<int>(tint)); // +0x244
	if (!behind && turretAnim != nullptr) {
		DrawTurretAnim(turretAnim);
	}
}

// gamemd 0x43E7B0 BuildingClass::DrawInfoTipAndSpiedSelection(Point2D *, RectangleStruct *)
void BuildingClass::DrawInfoTipAndSpiedSelection(Point2D const * location, RectangleStruct const * bounds)
{
	CellStruct cell;
	GetMapCoords(&cell); // slot 110; the answer is not read
	HouseClass * const player = HouseClass::CurrentPlayer; // 0xA83D4C
	if (IsSelected) { // +0x83
		// LIBRARY Gamma7 SpyEffect.RevealProduction= (Ares 0.B): observers.
		if (Owner->IsAlliedWith(player)
			|| ((Library::Points ? Library::Gamma7::Spied_Mask(this, player) : DisplayProductionTo)
				& (1u << (player->Type->ArrayIndex & 0x1F))) != 0) { // +0x210; +0x34, +0xB8
			// LIBRARY Gamma12 SpyEffect.RevealProduction= (Ares 3.0p1): no
			// power or money while the production is shown.
			if (Library::Points ? !Library::Gamma12::Production_Shown(this, player) : true) {
				Point2D const corner{location->X - 10, location->Y + 10};
				DrawExtraInfo(&corner, location, bounds); // slot 278
			}
		}
	}
	if (((Library::Points ? Library::Gamma7::Spied_Mask(this, player) : DisplayProductionTo)
		& (1u << (player->Type->ArrayIndex & 0x1F))) == 0 || !IsSelected) {
		return;
	}
	FactoryClass * factory;
	if (Owner->IsControlledByHuman()) {
		factory = Owner->GetPrimaryFactory(Type->Factory, Type->Naval, 0); // +0xEB8, +0xCCE
	} else {
		factory = Factory; // +0x524
	}
	if (factory == nullptr) {
		return;
	}
	TechnoClass * const product = factory->GetObject();
	if (product == nullptr) {
		return;
	}
	SHPStruct * const cameo = product->GetTechnoType()->GetCameo(); // slots 33 and 38
	CC_Draw_Shape(DSurface::Temp, ShapeButtonClass::PalettePal, cameo, 0, location, bounds, 0xE00, nullptr, 0, 0,
		1000, 0, nullptr, 0, 0, 0); // 0x887314, 0x87F6C4
}

// gamemd 0x458810 BuildingClass::GetVoxelBarrelOffsetMatrix(Matrix3D &)
Matrix3D * BuildingClass::GetVoxelBarrelOffsetMatrix(Matrix3D * result)
{
	Matrix3D matrix;
	Matrix3D_MakeIdentity(&matrix);
	CoordStruct const building = Type->VoxelBarrelOffsetToBuildingPivotPoint; // +0x1748
	Matrix3D_TranslateX(&matrix, IntToFloat(building.X));
	Matrix3D_TranslateY(&matrix, IntToFloat(building.Y)); // 0x5AE9B0
	Matrix3D_TranslateZ(&matrix, IntToFloat(building.Z)); // 0x5AE9E0
	Matrix3D_RotateZ(&matrix, StepAngle(Direction32FromEast(PrimaryFacing.Current()))); // +0x388
	CoordStruct const rotate = Type->VoxelBarrelOffsetToRotatePivotPoint; // +0x173C
	Matrix3D_TranslateX(&matrix, IntToFloat(rotate.X));
	Matrix3D_TranslateY(&matrix, IntToFloat(rotate.Y));
	Matrix3D_TranslateZ(&matrix, IntToFloat(rotate.Z));
	Matrix3D_RotateY(&matrix, -StepAngle(Direction32FromEast(BarrelFacing.Current()))); // +0x370
	CoordStruct const pitch = Type->VoxelBarrelOffsetToPitchPivotPoint; // +0x1730
	Matrix3D_TranslateX(&matrix, IntToFloat(pitch.X));
	Matrix3D_TranslateY(&matrix, IntToFloat(pitch.Y));
	Matrix3D_TranslateZ(&matrix, IntToFloat(pitch.Z));
	float const scale = FPU::Chop_To_Float(Type->VoxelBarrelScale); // +0x1728
	Matrix3D_ScaleX(&matrix, scale); // 0x5AEAD0
	Matrix3D_ScaleY(&matrix, scale); // 0x5AEAF0
	Matrix3D_ScaleZ(&matrix, scale); // 0x5AEB20
	*result = matrix;
	return result;
}

// gamemd 0x455C20 BuildingClass::GetRenderDimensions(RectangleStruct *)
// (Ghidra's FUN_00455C20; slot 75 of BuildingClass's vtable.)
RectangleStruct * BuildingClass::GetRenderDimensions(RectangleStruct * result)
{
	CoordStruct temporary;
	CoordStruct const where = *GetRenderCoords(&temporary); // slot 43
	// 0x887324. The original reads the view unchecked; without one the
	// corner counts as (0, 0) and the position as the screen's corner, as
	// ObjectClass's slot 75 has it.
	TacticalClass * const view = TacticalClass::Instance;
	Point2D const corner = view != nullptr ? view->TacticalPos : Point2D{0, 0}; // +0xB0
	if (where.X == RenderCoordsDrawn.X && where.Y == RenderCoordsDrawn.Y && where.Z == RenderCoordsDrawn.Z
		&& corner.X == TacticalPosDrawn.X && corner.Y == TacticalPosDrawn.Y) {
		*result = RenderDimensionsDrawn;
		return result;
	}
	Point2D point{0, 0};
	if (view != nullptr) {
		view->CoordsToClient(&where, &point);
	}
	RectangleStruct picture;
	Type->GetImageBounds(&picture);
	picture.X += point.X;
	picture.Y += point.Y;
	RenderCoordsDrawn = where;      // +0x64C
	TacticalPosDrawn = corner;      // +0x658
	RenderDimensionsDrawn = picture; // +0x63C
	*result = picture;
	return result;
}

// gamemd 0x456580 BuildingClass::RadarTrackingStart()
// (Ghidra's FUN_00456580; slot 293 of BuildingClass's vtable.)
void BuildingClass::RadarTrackingStart()
{
	DynamicVectorClass<Point2D> const * const pixels = RadarClass::Instance.GetFoundationPixels(Type); // 0x656580
	for (int i = 0; i < pixels->Count; ++i) {
		RadarClass::Instance.TrackObject(this, RadarPosition.X + pixels->Items[i].X, RadarPosition.Y + pixels->Items[i].Y); // +0x208, +0x20C
	}
	IsRadarTracked = true; // +0x423
}

// gamemd 0x4565E0 BuildingClass::RadarTrackingStop()
// (Ghidra's FUN_004565E0; slot 294 of BuildingClass's vtable.)
void BuildingClass::RadarTrackingStop()
{
	DynamicVectorClass<Point2D> const * const pixels = RadarClass::Instance.GetFoundationPixels(Type); // 0x656580
	for (int i = 0; i < pixels->Count; ++i) {
		RadarClass::Instance.UntrackObject(this, RadarPosition.X + pixels->Items[i].X, RadarPosition.Y + pixels->Items[i].Y);
	}
	IsRadarTracked = false;
}

// gamemd 0x43D030 BuildingClass::DrawAgain(Point2D const &, RectangleStruct const &) const
void BuildingClass::DrawAgain(Point2D const & location, RectangleStruct const & bounds) const
{
	CellStruct buffer;
	CellStruct const cell = *GetMapCoords(&buffer); // slot 110
	SHPStruct * image = GetImage(); // slot 27
	if (image == nullptr || Type->InvisibleInGame) { // +0x520; +0x1701
		return;
	}
	if (GetCurrentMission() == Mission::Open && !UnloadTimer.AreStates00()) { // slot 97; +0x350; 0x4A51D0
		return;
	}
	if (GetCurrentMission() == Mission::Unload && Type->DeployingAnim != nullptr) { // +0x14E4
		// The factory is asked its object unchecked.
		TechnoClass const * object;
		if constexpr (Fixes::Enabled) {
			// FIX DrawAgainNoFactory: the executable reads the object of a
			// missing factory (GetObject on null, +0x58: a fault); this
			// takes no factory as no object.
			object = Factory != nullptr ? Factory->GetObject() : nullptr; // +0x524; 0x4CA160
		} else {
			object = Factory->GetObject(); // +0x524; 0x4CA160
		}
		if (object != nullptr && object->GetTechnoType()->JumpJet) { // slot 33; +0xD94
			image = Type->RoofDeployingAnim; // +0x14FC
		} else {
			image = Type->DeployingAnim;
		}
	}
	int const height = image->Height; // +0x04, a signed word
	// Half the height toward zero (cdq; sub; sar).
	int const split = location.Y - height / 2;

	// The top band.
	Point2D top = location;
	RectangleStruct band = bounds;
	if (band.Height > split) {
		band.Height = split;
	}
	if (band.Height > 0) {
		int const brightness = static_cast<short>(MapClass::Instance.GetCellAt(cell)->Intensity_Normal); // 0x5657A0; +0x10A, sign-extended
		int const zAdjust = -2 - TacticalClass::AdjustForZ(GetZ()); // slot 116; 0x6D20E0
		DrawObject(image, GetShapeNumber(), &top, &band, 0, 0x100, zAdjust, 2, false, brightness, 0, nullptr, 0, 0, 0, 0); // 0x43EF90; 0x705E00
	}

	// The bottom band.
	Point2D bottom{location.X, location.Y - split};
	band.X = bounds.X;
	band.Y = bounds.Y + split;
	band.Width = bounds.Width;
	band.Height = height;
	int const end = bounds.Y + bounds.Height;
	if (band.Y + height > end) {
		band.Height = end - band.Y;
	}
	if (band.Y < bounds.Y) {
		int const above = band.Y - bounds.Y;
		band.Y = bounds.Y;
		band.Height += above;
		bottom.Y += above;
	}
	if (band.Height <= 0) {
		return;
	}
	int const brightness = static_cast<short>(MapClass::Instance.GetCellAt(cell)->Intensity_Normal);
	int const zAdjust = -TacticalClass::AdjustForZ(GetZ());
	DrawObject(image, GetShapeNumber(), &bottom, &band, 0, 0x100, zAdjust, 0, false, brightness, 0, nullptr, 0, 0, 0, 0);
}
