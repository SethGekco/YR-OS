#include "unit/unitclass.h"

#include "bullettype/bullettypeclass.h"
#include "drawing/shapedraw.h"
#include "game/initialvalues.h"
#include "graphics/matrix3d.h"
#include "graphics/matrix3dmath.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "graphics/voxlib.h"
#include "library/delta2.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"
#include "ui/shapebuttonclass.h"
#include "unittype/unittypeclass.h"

Surface * UnitClass::TerrainPaletteSurface = nullptr; // 0xB1D13C

namespace {

// -pi/16, the double at 0x7E4408: the turn of one of 32 facing steps.
constexpr double FacingStep = -0.19634954084936207;

// A facing as one of 32 directions counted from east: the nearest of the
// 32, less 8 (the code reads the facing's whole dword; the padding word
// cannot reach the five bits kept).
int Direction32FromEast(DirStruct const & facing)
{
	return static_cast<int>((((static_cast<unsigned>(facing.Raw) >> 10) + 1) >> 1) & 0x1F) - 8;
}

// An int stored as a float (fild, fstp DWORD) under the game's rounding.
float IntToFloat(int value)
{
	return FPU::Chop_To_Float(static_cast<double>(value));
}

// The barrel voxel through the voxel camera: VoxelDefaultMatrix times the
// barrel's matrix, frame 0, no cache key, no cache, on the composing
// surface at its centre. `flags` goes in the tint argument's place.
void DrawBarrel(UnitClass & unit, VoxelStruct const & voxel, Matrix3D const & barrel, Point2D const & center,
	RectangleStruct const & area, int brightness, int flags)
{
	Matrix3D camera;
	Matrix3D product;
	Matrix3D_MatrixMultiply(&product, GetVoxelDefaultMatrix(&camera), &barrel); // 0x754BE0; 0x5AF980
	unit.Draw_A_VXL(&voxel, 0, -1, nullptr, &area, &center, &product, brightness, flags, 0); // slot 324
}

} // namespace

// gamemd 0x73C5F0 UnitClass::DrawAsSHP(Point2D, RectangleStruct, int, int)
void UnitClass::DrawAsSHP(Point2D location, RectangleStruct bounds, int brightness, int tint)
{
	SHPStruct * const image = GetImage(); // slot 27

	// The body's facing as the nearest of eight, plus one (0 to 7), for
	// types with 8 facings that are not disguised; 0 otherwise.
	int facing = 0;
	if (Type->Facings == 8 && !IsDisguised()) { // +0x6C4, +0xE3C; slot 49
		DirStruct const body = PrimaryFacing.Current(); // +0x388; 0x4C93D0
		facing = static_cast<int>(((((static_cast<unsigned>(body.Raw) >> 12) + 1) >> 1) + 1) & 7);
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma7 Facings= (Ares 0.9): past eight.
		facing = Library::Gamma7::Shape_Facing(this, facing);
	}

	int frame = facing;
	if (CurrentFiringFrame >= 0) { // +0x6C0
		frame = Type->FiringFrames * facing + Type->StartFiringFrame + CurrentFiringFrame / 2; // +0xE5D, +0xE30
	} else {
		// FIX UnitShapeNoLocomotor: the executable raises a COM error
		// (0x7DC720 with E_POINTER) for a unit without a locomotor (one
		// whose type names no locomotor that can be made), here and for
		// the barrel below; this takes such a unit as not moving and
		// draws no barrel.
		if constexpr (!Fixes::Enabled) {
			if (Locomotor == nullptr) {
				ComSupport::Issue_Error(ComSupport::PointerError);
			}
		}
		if (!(Locomotor != nullptr && Locomotor->Is_Moving()) && Type->IdleRate == 0) { // +0x674; ILocomotion slot 4; +0x298
			if (DeathFrameCounter >= 0) { // +0x6D8
				// FIX UnitDeathFrameRateZero: the executable divides by a
				// DeathFrameRate of 0 (a fault); this makes the step 0.
				int step = !Fixes::Enabled || Type->DeathFrameRate != 0 ? DeathFrameCounter / Type->DeathFrameRate : 0; // +0xE24
				int const last = Type->DeathFrames - 1; // +0xE20
				if (step >= last) {
					step = last;
				}
				frame = Type->StartDeathFrame + step; // +0xE34
			} else if (!FrozenStill) { // +0x6B6
				// Quirk kept: the frame is the facing itself, with no start
				// frame added.
			} else if (Type->StandingFrames != 0) { // +0xE1C
				frame = Type->StandingFrames * facing + Type->StartStandFrame; // +0xE28
			} else {
				frame = Type->WalkFrames * facing + Type->StartWalkFrame; // +0xE5C, +0xE2C
			}
		} else {
			// FIX UnitWalkFramesZero: the executable divides by WalkFrames
			// of 0 (a fault); this makes the step 0.
			int const walk = Type->WalkFrames;
			int const step = !Fixes::Enabled || walk != 0 ? WalkedFramesSoFar % walk : 0; // +0x538
			frame = step + walk * facing + Type->StartWalkFrame;
		}
	}

	bool disguised = false;
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 (Ares 0.2): seen as its disguise, no turret.
		disguised = Library::Gamma2::Turret_Disguised(this);
	}
	if (!Type->Turret || disguised) { // +0xCA1
		if (Type->TooBigToFitUnderBridge && IsAtBridgeHead() && CountBridgeTilesBehind() == 0) { // +0xE16; 0x703B10; 0x703E70
			Draw_A_SHP(image, frame, &location, &bounds, 0, 0x100, -16, 0, false, brightness, 0, nullptr, 0, 0, 0, 0); // slot 323
		} else {
			int const gradient = GetZGradient(); // slot 188 (FootClass's entry, 0x4DB0A0)
			Draw_A_SHP(image, frame, &location, &bounds, 0, 0x100, 0, gradient, false, brightness, 0, nullptr, 0, 0, 0, 0);
		}
		return;
	}

	// The shadow: the frame in the shape's second half, on the screen, 14
	// pixels higher on a carryall.
	// FIX UnitShapeNoImage: the executable reads the frame count of a null
	// shape (a fault); this makes the half 0, and CC_Draw_Shape draws
	// nothing for it.
	Point2D shadow = location;
	if (IsOnCarryall) { // +0x424
		shadow.Y -= 14;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): an airborne jumpjet's, on the ground.
		if (Library::Gamma1::Ground_Shadow(this)) {
			shadow.Y += Library::Gamma1::Shadow_Drop(this);
		}
	}
	int const half = !Fixes::Enabled || image != nullptr ? image->Frames / 2 : 0; // +0x06
	int const shadowDepth = GetZAdjustment() - 2; // slot 187
	CC_Draw_Shape(DSurface::Temp, ShapeButtonClass::PalettePal, image, frame + half, &shadow, &bounds, 0x2E01, nullptr,
		shadowDepth, 0, 1000, 0, nullptr, 0, 0, 0); // 0x4AED70; 0x887314, 0x87F6C4

	// The rest is composed on TerrainPaletteSurface, about its centre.
	// FIX UnitShapeNoTerrainSurface: the executable calls the surface
	// unchecked (a fault when none was made); this stops the vehicle at
	// its shadow.
	Surface * const screen = DSurface::Temp;
	Surface * const canvas = TerrainPaletteSurface; // 0xB1D13C
	if constexpr (Fixes::Enabled) {
		if (canvas == nullptr) {
			return;
		}
	}
	DSurface::Temp = canvas;
	Point2D const center{128, 128};
	RectangleStruct area;
	canvas->GetRect(&area); // slot 30
	TerrainPalette = true; // +0x6D3
	// The empty rectangle at 0xB1CFA8 (written only by its initializer).
	UnitClass::TerrainPaletteArea = RectangleStruct{InitialValues::g_b1cfa8, InitialValues::g_b1cfac,
		InitialValues::g_b1cfb0, InitialValues::g_b1cfb4}; // 0xB1CFC0

	// The barrel's matrix and side. Without a locomotor the executable
	// raises a COM error (UnitShapeNoLocomotor above).
	bool const hasBarrel = Type->BarrelVoxel.VXL != nullptr && Type->BarrelVoxel.HVA != nullptr // +0xC0, +0xC4
		&& (!Fixes::Enabled || Locomotor != nullptr);
	bool barrelAfter = true;
	Matrix3D barrel{};
	if (hasBarrel) {
		VoxelIndexKey key{-1};
		if constexpr (!Fixes::Enabled) {
			if (Locomotor == nullptr) {
				ComSupport::Issue_Error(ComSupport::PointerError); // 0x7DC720 (UnitShapeNoLocomotor)
			}
		}
		// The locomotor's draw matrix, the turret pushed forward by
		// TurretOffset / 8 and turned by the turret's facing less the
		// body's (the products and the difference on the x87 stack).
		Matrix3D turret = Locomotor->Draw_Matrix(&key); // ILocomotion slot 9; 0x5AE610
		Matrix3D_TranslateX(&turret, IntToFloat(Type->TurretOffset / 8)); // +0x720; 0x5AE980
		if constexpr (Library::Points) {
			// LIBRARY Delta2 TurretOffset=F,L,H (Phobos 0.2).
			Library::Delta2::Turret_Draw(&turret, Type, 0.125);
		}
		int const turretDir = Direction32FromEast(SecondaryFacing.Current()); // +0x3A0
		int const bodyDir = Direction32FromEast(PrimaryFacing.Current());
		double const turn = FPU::Chop_Subtract(FPU::Chop_Multiply(static_cast<double>(turretDir), FacingStep),
			FPU::Chop_Multiply(static_cast<double>(bodyDir), FacingStep)); // 0x7E4408
		Matrix3D_RotateZ(&turret, FPU::Chop_To_Float(turn)); // 0x5AF1A0
		// The barrel turns about the turret's place: moved back to the
		// origin first, and back again last.
		Vector3D<float> const pivot(turret.row[0][3], turret.row[1][3], turret.row[2][3]);
		barrel = turret;
		Vector3D<float> const toOrigin(-pivot.X, -pivot.Y, -pivot.Z);
		Matrix3D_TranslateVector(&barrel, &toOrigin); // 0x5AE8F0
		if (TurretRecoil.State != 0) { // +0x3F0
			// Quirk kept: the turret's recoil moves the turret's matrix,
			// which is overwritten before anything reads it.
			Matrix3D_TranslateX(&turret, -TurretRecoil.TravelSoFar); // +0x3EC
		}
		// The muzzle: weapon 0's FLH, X and Z by 8 (rounded toward zero),
		// turned around; Y is not used. The weapon is asked for each time.
		float const muzzleZ = IntToFloat(-(GetWeapon(0)->FLH.Z / 8)); // slot 254; +0x0C
		float const muzzleX = IntToFloat(-(GetWeapon(0)->FLH.X / 8)); // +0x04
		Vector3D<float> const muzzle(muzzleX, 0.0f, muzzleZ);
		Vector3D<float> const fromMuzzle(-muzzleX, 0.0f, -muzzleZ);
		Matrix3D_TranslateVector(&barrel, &fromMuzzle);

		// The barrel's pitch: a copy of BarrelFacing, raised for an Inviso
		// projectile: the facing as one of 256, then (d - 64) / 3 + 64
		// from 65 to 128, (64 - d) / 3 + 64 otherwise (both rounded toward
		// zero), its low byte as the facing's high byte.
		// FIX UnitBarrelNoWeapon: the executable reads weapon 0's type and
		// projectile unchecked, so a barrel on a type without a Primary
		// (or a weapon without a Projectile) reads through null (a fault);
		// this leaves the pitch alone.
		FacingClass pitch = BarrelFacing; // +0x370
		WeaponTypeClass const * const weaponType = GetWeapon(0)->WeaponType;
		if ((!Fixes::Enabled || (weaponType != nullptr && weaponType->Projectile != nullptr))
			&& weaponType->Projectile->Inviso) { // +0xA0; +0x29E
			DirStruct const current = pitch.Current();
			int dir = static_cast<int>((((static_cast<unsigned>(current.Raw) >> 7) + 1) >> 1) & 0xFF);
			if (dir > 0x40 && dir <= 0x80) {
				dir = (dir - 0x40) / 3 + 0x40;
			} else {
				dir = (0x40 - dir) / 3 + 0x40;
			}
			// The original leaves the padding word as it found it on the
			// stack; the copy is only asked for its 16 bits after this.
			DirStruct const raised{static_cast<unsigned short>((dir & 0xFF) << 8), 0};
			pitch.SetCurrent(raised); // 0x4C9300
		}
		if (BarrelRecoil.State != 0) { // +0x410
			Matrix3D_TranslateX(&barrel, -BarrelRecoil.TravelSoFar); // +0x40C
		}
		int const pitchDir = Direction32FromEast(pitch.Current());
		Matrix3D_RotateY(&barrel, FPU::Chop_To_Float(-FPU::Chop_Multiply(static_cast<double>(pitchDir), FacingStep))); // 0x5AF080
		Matrix3D_TranslateVector(&barrel, &muzzle);
		Matrix3D_TranslateVector(&barrel, &pivot);

		// Drawn after the turret when the turret faces the second or third
		// quarter (of four, counted from the nearest); the original asks
		// for the facing a second time for that test.
		unsigned const quarter = (((static_cast<unsigned>(SecondaryFacing.Current().Raw) >> 13) + 1) >> 1) & 3;
		barrelAfter = quarter == 1 || quarter == 2;
	}

	Draw_A_SHP(image, frame, &center, &area, 0, 0x100, 0, 0, false, brightness, 0, nullptr, 0, 0, 0, 0x2800); // slot 323
	if (hasBarrel && !barrelAfter) {
		DrawBarrel(*this, Type->BarrelVoxel, barrel, center, area, brightness, 0x2800);
	}
	// The turret: one of the 32 frames after the eight facings' walking
	// frames, SecondaryFacing as the nearest of 32 counted from north,
	// four steps on.
	int const turretStep = static_cast<int>((((static_cast<unsigned>(SecondaryFacing.Current().Raw) >> 10) + 1) >> 1) & 0x1F);
	// LIBRARY Gamma7 Facings= (Ares 0.9): after that many walking blocks.
	int turretFrame = ((turretStep + 4) & 0x1F) + Type->WalkFrames * (Library::Points ? Library::Gamma7::Shape_Facings(Type) : 8);
	SHPStruct * turretImage = image;
	if constexpr (Library::Points) {
		// LIBRARY Delta6 (Phobos 0.5): <image>TUR.SHP's own, from frame 0.
		if (SHPStruct * const own = Library::Delta6::Turret_Shape(Type)) {
			turretImage = own;
			turretFrame = (turretStep + 4) & 0x1F;
		}
	}
	// LIBRARY Delta4 (Phobos 0.4): at the TurretOffset.
	Draw_A_SHP(turretImage, turretFrame, Library::Points ? Library::Delta4::Shp_Turret_At(this, &center) : &center, &area, 0, 0x100,
		0, 0, false, brightness, 0, nullptr, 0, 0, 0, 0x2820);
	if (hasBarrel && barrelAfter) {
		DrawBarrel(*this, Type->BarrelVoxel, barrel, center, area, brightness, 0x2820);
	}

	int const intensity = GetFlashingIntensity(brightness); // slot 281
	// LIBRARY Delta4 (Phobos 0.4): the Iron Curtain's light and tint and
	// the berzerk's tint, as a voxel vehicle's; LIBRARY Delta6 (Phobos
	// 0.5's fix): not when seen as a tree or an overlay (its disguise).
	DrawObject(screen, location, bounds,
		Library::Points && !Library::Delta6::Scenery_Disguise(this) ? Library::Delta4::Effect_Light(this, intensity) : intensity,
		Library::Points && !Library::Delta6::Scenery_Disguise(this) ? Library::Delta4::Effect_Tint(this, tint) : tint); // slot 343
	DSurface::Temp->FillRect(UnitClass::TerrainPaletteArea, 0); // slot 5; 0xB1CFC0
	DSurface::Temp = screen;
	TerrainPalette = false;
}
