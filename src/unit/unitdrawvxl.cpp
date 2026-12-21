// UnitClass's voxel picture (wave 21a, foundation pass): DrawAsVXL (slot
// 341), read in the disassembly of 0x73B470 (the pseudocode loses most
// of the stack arguments).
#include "unit/unitclass.h"

#include "library/beta4.h"
#include "library/delta2.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma10.h"
#include "library/gamma12.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/matrix3d.h"
#include "graphics/matrix3dmath.h"
#include "graphics/motlib.h"
#include "graphics/surface.h"
#include "graphics/voxlib.h"
#include "house/houseclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "spawn/spawnmanagerclass.h"
#include "tactical/tacticalclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

namespace {

// -pi/16, the double at 0x7E4408: the turn of one of 32 facing steps.
constexpr double FacingStep = -0.19634954084936207;

// The cell flag bits the shadow's bridge test reads.
constexpr unsigned BridgeHead = static_cast<unsigned>(CellFlag::BridgeHead);
constexpr unsigned BridgeDir = static_cast<unsigned>(CellFlag::BridgeDir);

// A facing as the nearest of 32 directions (0 to 31, from north).
int Direction32(DirStruct const & facing)
{
	return static_cast<int>((((static_cast<unsigned>(facing.Raw) >> 10) + 1) >> 1) & 0x1F);
}

// The same counted from east (less 8).
int Direction32FromEast(DirStruct const & facing)
{
	return Direction32(facing) - 8;
}

// Whether the turret faces the second or third quarter (of four, counted
// from the nearest): the barrel is drawn after the turret then.
bool BarrelAfter(DirStruct const & facing)
{
	unsigned const quarter = (((static_cast<unsigned>(facing.Raw) >> 13) + 1) >> 1) & 3;
	return quarter == 1 || quarter == 2;
}

// An int times a double, kept as a float (fild, fmul QWORD, fstp DWORD).
float ScaledToFloat(int value, double scale)
{
	return FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(value), scale));
}

// The frame of a voxel's motion data `stage` falls on: the stage modulo
// the frame count (signed), read unchecked: without motion data a null
// read, without frames a division by zero (see FIX UnitVoxelMotionFrame in
// DrawAsVXL).
int MotionFrame(VoxelStruct const & voxel, int stage)
{
	if constexpr (Fixes::Enabled) {
		if (voxel.HVA == nullptr || voxel.HVA->FrameCount == 0) {
			return 0; // FIX UnitVoxelMotionFrame
		}
	}
	return stage % static_cast<int>(voxel.HVA->FrameCount); // idiv
}

// The colour word for entry `index` of [ColorAdd], packed as
// InfantryClass::DrawIt, BuildingClass::DrawIt and AnimClass's drawing
// pack it: the switch on the screen's colour mode has no breaks (mode 2
// ors three packings, mode 1 the last two, any other mode the last); the
// bytes are packed unmasked (red spills past bit 15, green into red's
// bits; kept). The executable also ors in what GetColorMode and its
// address arithmetic left in the upper halves of EDX and ECX (garbage C++
// cannot reproduce): here the word's own bits only (see FIX
// UnitTintUpperBits in DrawAsVXL).
unsigned TintWord(int index)
{
	ColorStruct const & colour = RulesClass::Instance->ColorAdd[index]; // +0x1874, unchecked
	unsigned const red = colour.R;
	unsigned const green = colour.G;
	unsigned const blue = colour.B;
	int const mode = Drawing::GetColorMode(); // 0x4BBC90
	unsigned word = 0;
	if (mode == 2) {
		word |= (((red << 6) | green) << 5) | blue;
	}
	if (mode == 1 || mode == 2) {
		word |= (((green >> 1) | (red << 5)) << 6) | blue;
	}
	word |= (((green >> 1) | (red << 5)) << 5) | blue;
	if constexpr (Fixes::Enabled) {
		return word & 0xFFFFu; // FIX UnitTintUpperBits
	}
	return word; // red's bits past 15 kept
}

// A techno type, or null for any other type.
TechnoTypeClass * AsTechnoType(ObjectTypeClass * type)
{
	if (type == nullptr) {
		return nullptr;
	}
	switch (type->WhatAmI()) {
	case AbstractType::UnitType:
	case AbstractType::InfantryType:
	case AbstractType::AircraftType:
	case AbstractType::BuildingType:
		return static_cast<TechnoTypeClass *>(type);
	default:
		return nullptr;
	}
}

} // namespace

// gamemd 0x73B470 UnitClass::DrawAsVXL(Point2D, RectangleStruct, int, int)
// (slot 341 of UnitClass's vtable, 0x7F5C70; `ret 0x20`.)
void UnitClass::DrawAsVXL(Point2D location, RectangleStruct bounds, int brightness, int tint)
{
	// The type drawn: the disguise against allies (slot 51) when the
	// player does not see the unit clearly (slot 272); a deployed unit's
	// type's UnloadingClass when it has one. A disguise that is no techno
	// type, or none, is read as one all the same (past or through).
	// FIX UnitVoxelDisguiseType: the executable draws whatever the
	// disguise is as a techno type (reading past another type, through
	// null for none); this keeps the own type for those.
	// FIX UnitVoxelMotionFrame: the executable reads the motion data's frame
	// count unchecked (through null without motion data) and divides by it
	// (an integer divide fault without frames); this takes frame 0 then.
	// FIX UnitTintUpperBits: the executable ors the upper halves of EDX and
	// ECX that GetColorMode and its address arithmetic left into the tint
	// word (garbage C++ cannot reproduce); this keeps the word's 16 bits.
	TechnoTypeClass * art = Type; // +0x6C4
	if (!IsClearlyVisibleTo(HouseClass::CurrentPlayer)) { // 0xA83D4C
		if constexpr (Fixes::Enabled) {
			if (TechnoTypeClass * const disguise = AsTechnoType(GetDisguise(true))) {
				art = disguise;
			}
		} else {
			art = static_cast<TechnoTypeClass *>(GetDisguise(true)); // slot 51, unchecked
		}
	}
	if (Deployed && Type->UnloadingClass != nullptr) { // +0x6E0; +0x6B8
		art = Type->UnloadingClass;
	}
	// The body's motion frame from WalkedFramesSoFar; the turret's the
	// same, or (when that is 0) its own from TurretAnimFrame.
	int const bodyFrame = MotionFrame(art->MainVoxel, WalkedFramesSoFar); // +0xB4; +0x538
	int turretFrame = bodyFrame;
	if (bodyFrame == 0 && art->TurretVoxel.HVA != nullptr) { // +0xBC
		turretFrame = MotionFrame(art->TurretVoxel, TurretAnimFrame); // +0x148
	}

	// TerrainPaletteSurface and the locomotor are called unchecked (a
	// missing locomotor raises E_POINTER through 0x7DC720).
	Surface * const canvas = TerrainPaletteSurface; // 0xB1D13C
	if constexpr (Fixes::Enabled) {
		// FIX UnitVoxelNoCanvas: the executable calls TerrainPaletteSurface
		// unchecked (through null) and raises a COM error (E_POINTER) for
		// a missing locomotor; this draws nothing then.
		if (canvas == nullptr || Locomotor == nullptr) { // +0x674
			return;
		}
	}
	// The picture is composed on TerrainPaletteSurface about its centre.
	Surface * const screen = DSurface::Temp; // 0x887314
	DSurface::Temp = canvas;
	Point2D const center{128, 128};
	RectangleStruct area;
	canvas->GetRect(&area); // slot 30
	TerrainPalette = true; // +0x6D3

	// The body's matrix, its cache key asked of the locomotor (0 to start
	// with once VPLRead, else -1 for none); a key gets the body frame's low
	// five bits under it.
	VoxelIndexKey key{Unsorted::VPLRead ? 0 : -1}; // 0x887418
	if (Locomotor == nullptr) { // +0x674
		ComSupport::Issue_Error(ComSupport::PointerError); // 0x7DC720
	}
	Matrix3D body = Locomotor->Draw_Matrix(&key); // ILocomotion slot 9; 0x5AE610
	if (key.Value != -1) {
		key.Value = (key.Value << 5) | (bodyFrame & 0x1F);
	}
	int const locomotorKey = (key.Value >> 5) & 0x3FF;
	RectangleStruct const bodyArea = area;
	// The empty rectangle at 0xB1CFA8 (written only by its initializer).
	TerrainPaletteArea = RectangleStruct{InitialValues::g_b1cfa8, InitialValues::g_b1cfac, InitialValues::g_b1cfb0,
		InitialValues::g_b1cfb4}; // 0xB1CFC0

	// The body: a NoSpawnAlt type with no spawn docked shows its alternate
	// (WO) voxel, kept in the turret's place, under the key with bit 16
	// set (kept for the turret's key as well). The spawn manager is asked
	// unchecked.
	{
		Matrix3D camera;
		Matrix3D product;
		bool docked = false;
		if (Type->NoSpawnAlt) { // +0x1E8
			if constexpr (Fixes::Enabled) {
				// FIX UnitVoxelNoSpawnManager: the executable asks the spawn
				// manager unchecked (through null without one); this takes
				// none as docked.
				docked = SpawnManager != nullptr && SpawnManager->CountDockedSpawns() != 0;
			} else {
				docked = SpawnManager->CountDockedSpawns() != 0; // +0x2D0; 0x6B7D50
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma12 "NoSpawnAlt and Temporal Warheads" (Ares
				// 3.0): a frozen spawner keeps the body it had.
				docked = Library::Gamma12::Frozen_Docked(this, docked);
			}
		}
		bool alternate = Type->NoSpawnAlt && !docked;
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 (Ares 0.1): WaterVoxel= on water.
			alternate = alternate || Library::Gamma1::Water_Body(this, art);
		}
		if (alternate) {
			key.Value |= 0x10000;
		}
		Matrix3D_MatrixMultiply(&product, GetVoxelDefaultMatrix(&camera), &body); // 0x754BE0; 0x5AF980
		// LIBRARY Gamma12 "NoSpawnAlt and Turret" (Ares 3.0): a turreted
		// one's alternate from the library's pair.
		Draw_A_VXL(alternate ? (Library::Points ? Library::Gamma12::Spawn_Alt_Voxel(art, &art->TurretVoxel) : &art->TurretVoxel)
							 : &art->MainVoxel,
			bodyFrame, key.Value, &art->VoxelMainCache, // +0xB8, +0xB0; +0x244
			&bodyArea, &center, &product, brightness, 0x2800, 0); // slot 324
	}

	// The turret's key: the body's with the turret's facing (one of 32) in
	// the low five bits, the locomotor's low five cleared for a type with
	// no TurretOffset (slot 33, the own type's), the turret frame's low
	// byte at bit 16.
	int turretKey = key.Value;
	if (turretKey != -1) {
		turretKey = (turretKey & ~0x1F) | Direction32(SecondaryFacing.Current()); // +0x3A0; 0x4C93D0
		// LIBRARY Delta2 TurretOffset=F,L,H (Phobos 0.2): the turn kept.
		if (GetTechnoType()->TurretOffset == 0
			&& !(Library::Points && Library::Delta2::Turret_Sideways(GetTechnoType()))) { // +0x720
			turretKey &= ~0x3E0;
		}
		turretKey |= (turretFrame & 0xFF) << 16;
	}

	bool const multiple = HasMultipleTurrets(); // 0x70DC60
	if (!art->Turret && !(multiple && HasCurrentTurretNumber())) { // +0xCA1; 0x70DCE0
		// No turret: a barrel on the body, turned to BarrelFacing against
		// the body's Y rotation and moved to weapon 0's FLH (X and Z
		// scaled by 0xB1D008), drawn after the body with no flags.
		if (art->BarrelVoxel.VXL != nullptr && art->BarrelVoxel.HVA != nullptr) { // +0xC0, +0xC4
			double const pitch = FPU::Chop_Multiply(static_cast<double>(Direction32FromEast(BarrelFacing.Current())),
				FacingStep); // +0x370; 0x7E4408
			double const turn = FPU::Chop_Subtract(pitch, Matrix3D_GetYRotation(&body)); // 0x5AF410
			Matrix3D_RotateY(&body, FPU::Chop_To_Float(-turn)); // 0x5AF080
			float const z = ScaledToFloat(GetWeapon(0)->FLH.Z, InitialValues::g_b1d008); // slot 254; +0x0C
			float const x = ScaledToFloat(GetWeapon(0)->FLH.X, InitialValues::g_b1d008); // +0x04
			Matrix3D_Translate(&body, x, 0.0f, z); // 0x5AE890
			Matrix3D camera;
			Matrix3D product;
			Matrix3D_MatrixMultiply(&product, GetVoxelDefaultMatrix(&camera), &body);
			Draw_A_VXL(&art->BarrelVoxel, bodyFrame, turretKey, &art->VoxelTurretBarrelCache, &area, &center, // +0x280
				&product, brightness, 0, 0);
		}
	} else {
		// A turret (one of a multi-turret type's, not gattling: the
		// current one, its number at bit 24 of the key).
		int turretNumber = 0;
		bool hasBarrel;
		if (multiple && !Type->IsGattling) { // +0xCD5
			turretNumber = GetCurrentTurretNumber(); // 0x70DCF0
			turretKey |= turretNumber << 24;
			// LIBRARY Gamma10 (Ares 0.E): a turret past the 18 from the
			// library's table (here and in the draw below).
			hasBarrel = (Library::Points ? Library::Gamma10::Charger_Barrel(art, turretNumber)
					: &art->ChargerBarrels[turretNumber])->VXL != nullptr // +0x158
				&& (Library::Points ? Library::Gamma10::Charger_Barrel(art, turretNumber)
					: &art->ChargerBarrels[turretNumber])->HVA != nullptr;
		} else {
			hasBarrel = art->BarrelVoxel.VXL != nullptr && art->BarrelVoxel.HVA != nullptr;
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta6 turret recoil (Phobos 0.5): not from the
			// caches while the turret or barrel recoils.
			if (Library::Delta6::Recoil_Drawn(this) && (TurretRecoil.State != 0 || BarrelRecoil.State != 0)) { // +0x3F0, +0x410
				turretKey = -1;
			}
		}
		// Whether the turret's and the barrel's pictures are cached under
		// the key (IndexClass::operator[] inlined, its search the voxel
		// caches' copy, 0x7107E0).
		bool const turretCached = turretKey != -1 && art->VoxelTurretWeaponCache[turretKey] != nullptr; // +0x258
		bool const barrelCached = hasBarrel && turretKey != -1 && art->VoxelTurretBarrelCache[turretKey] != nullptr;
		Matrix3D turret;
		Matrix3D barrel;
		if (turretCached && (!hasBarrel || barrelCached)) {
			// Both cached: the matrices go unused (the body's is copied).
			turret = body;
			barrel = body;
		} else {
			// The turret pushed forward by TurretOffset (scaled by
			// 0xB1D008) and turned by the turret's facing less the body's;
			// the barrel pitched by BarrelFacing about the turret's place.
			Matrix3D_TranslateX(&body, ScaledToFloat(art->TurretOffset, InitialValues::g_b1d008)); // 0x5AE980
			if constexpr (Library::Points) {
				// LIBRARY Delta2 TurretOffset=F,L,H (Phobos 0.2).
				Library::Delta2::Turret_Draw(&body, art, InitialValues::g_b1d008);
			}
			double const turretTurn = FPU::Chop_Multiply(static_cast<double>(Direction32FromEast(SecondaryFacing.Current())),
				FacingStep);
			double const bodyTurn = FPU::Chop_Multiply(static_cast<double>(Direction32FromEast(PrimaryFacing.Current())),
				FacingStep); // +0x388
			Matrix3D_RotateZ(&body, FPU::Chop_To_Float(FPU::Chop_Subtract(turretTurn, bodyTurn))); // 0x5AF1A0
			Vector3D<float> const pivot(body.row[0][3], body.row[1][3], body.row[2][3]);
			Matrix3D pitched = body;
			Vector3D<float> const toOrigin(-pivot.X, -pivot.Y, -pivot.Z);
			Matrix3D_TranslateVector(&pitched, &toOrigin); // 0x5AE8F0
			if constexpr (Library::Points) {
				// LIBRARY Delta6 turret recoil (Phobos 0.5): as a building's,
				// the turret pushed back along its facing, the barrel about
				// the turret's pivot before its pitch.
				if (Library::Delta6::Recoil_Drawn(this)) {
					if (TurretRecoil.State != 0) {
						Matrix3D_TranslateX(&body, -TurretRecoil.TravelSoFar);
					}
					if (BarrelRecoil.State != 0) {
						Matrix3D_TranslateX(&pitched, -BarrelRecoil.TravelSoFar);
					}
				}
			}
			Matrix3D_RotateY(&pitched, FPU::Chop_To_Float(-FPU::Chop_Multiply(
				static_cast<double>(Direction32FromEast(BarrelFacing.Current())), FacingStep)));
			Matrix3D_TranslateVector(&pitched, &pivot);
			Matrix3D camera;
			Matrix3D_MatrixMultiply(&turret, GetVoxelDefaultMatrix(&camera), &body);
			Matrix3D_MatrixMultiply(&barrel, GetVoxelDefaultMatrix(&camera), &pitched);
		}
		// The executable asks for the turret's facing twice for the
		// quarter test.
		bool const after = BarrelAfter(SecondaryFacing.Current());
		if (multiple && !Type->IsGattling) { // asked again
			VoxelStruct const & charger = *(Library::Points ? Library::Gamma10::Charger_Barrel(art, turretNumber)
				: &art->ChargerBarrels[turretNumber]);
			if (!after && hasBarrel) {
				Draw_A_VXL(&charger, 0, turretKey, &art->VoxelTurretBarrelCache, &area, &center, &barrel, brightness,
					0x2800, 0);
			}
			Draw_A_VXL(Library::Points ? Library::Gamma10::Charger_Turret(art, turretNumber)
					: &art->ChargerTurrets[turretNumber], bodyFrame, turretKey, &art->VoxelTurretWeaponCache, &area, // +0xC8
				&center, &turret, brightness, 0x2800, 0);
			if (after && hasBarrel) {
				Draw_A_VXL(&charger, 0, turretKey, &art->VoxelTurretBarrelCache, &area, &center, &barrel, brightness,
					0x2800, 0);
			}
		} else {
			bool const barrelVoxel = art->BarrelVoxel.VXL != nullptr && art->BarrelVoxel.HVA != nullptr;
			if (!after && barrelVoxel) {
				Draw_A_VXL(&art->BarrelVoxel, 0, turretKey, &art->VoxelTurretBarrelCache, &area, &center, &barrel,
					brightness, 0x2800, 0);
			}
			Draw_A_VXL(&art->TurretVoxel, turretFrame, turretKey, &art->VoxelTurretWeaponCache, &area, &center, &turret,
				brightness, 0x2800, 0);
			if (after && barrelVoxel) {
				Draw_A_VXL(&art->BarrelVoxel, 0, turretKey, &art->VoxelTurretBarrelCache, &area, &center, &barrel,
					brightness, 0x2800, 0);
			}
		}
	}

	// Copied to the screen within `bounds`, cut at the sinking line: once
	// set, everything below it on the map goes; a sinking unit without
	// one sets it at the picture's bottom on the map.
	RectangleStruct clip = bounds;
	if (SinkClipLine > 0) { // +0x3CA
		RectangleStruct const above{0, 0, DSurface::ViewBounds.Width,
			SinkClipLine - TacticalClass::Instance->TacticalPos.Y}; // 0x886FA8; 0x887324, +0xB4
		RectangleStruct cut;
		Drawing::Intersect(&cut, clip, above, nullptr, nullptr); // 0x421B60
		clip = cut;
	} else if (IsSinking) { // +0x3CD
		SinkClipLine = static_cast<short>(TacticalClass::Instance->TacticalPos.Y + location.Y
			+ TerrainPaletteArea.Height + TerrainPaletteArea.Y - 0x80);
	}
	// Flashing (slot 281); under the Iron Curtain the effect's light and
	// IronCurtainColor; berzerk BerserkColor; deactivated half as bright
	// (toward zero).
	int light = GetFlashingIntensity(brightness);
	int colour = tint;
	if (IsIronCurtained()) { // slot 88
		light = GetEffectTintIntensity(light); // 0x70E360
		// LIBRARY Delta4 (Phobos 0.4): the force shield's own colour.
		colour |= static_cast<int>(TintWord(Library::Points
				? Library::Delta4::Curtain_Color(this, RulesClass::Instance->IronCurtainColor)
				: RulesClass::Instance->IronCurtainColor)); // 0x8871E0; +0x18A8
	}
	if (Berzerk) { // +0x298
		colour |= static_cast<int>(TintWord(RulesClass::Instance->BerserkColor)); // +0x18AC
	}
	// LIBRARY Beta4 (NPatch Extended): an EMPed one too.
	if (IsDeactivated() || (Library::Points && Library::Beta4::Emp_Dark(this))) { // 0x70FBD0
		// LIBRARY Gamma6 DeactivateDimEMP=, DeactivateDimOperator=,
		// DeactivateDimPowered= (Ares 0.7).
		light = Library::Points ? Library::Gamma6::Deactivated_Light(this, light) : light / 2;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 Tint.Color=, Tint.Intensity= (Phobos 0.4).
		light = Library::Delta4::Type_Light(this, light);
		colour = Library::Delta4::Type_Tint(this, colour);
	}
	DrawObject(screen, location, clip, light, colour); // slot 343
	RectangleStruct const drawn = TerrainPaletteArea;
	DSurface::Temp = screen;
	TerrainPalette = false;

	if (!IsSinking) {
		// The shadow, from the locomotor's shadow matrix. Its key: the
		// locomotor's part alone for a BalloonHover, tracked or wheeled
		// type (the own type's), else that part with the low five bits of
		// the shadow point's Y less 16.
		VoxelIndexKey shadowKey{locomotorKey};
		bool const grounded = Type->BalloonHover || Type->SpeedType == 1 || Type->SpeedType == 2; // +0xD6A; +0x67C
		if (!grounded) {
			shadowKey.Value = (locomotorKey << 5) | ((Locomotor->Shadow_Point().Y - 0x10) & 0x1F); // ILocomotion slot 12
		}
		Matrix3D const shadowMatrix = Locomotor->Shadow_Matrix(&shadowKey); // ILocomotion slot 10
		// Where: `location`; for a HunterSeeker type the ground under it on
		// the screen moved by the shadow point; 14 pixels higher on a
		// carryall, 60 more over a bridge (at least a bridge's height off
		// one, 0xB1D0AC, over a bridge head whose neighbour along the
		// bridge is one too).
		Point2D at = location;
		if (art->HunterSeeker) { // +0xD27
			CoordStruct const ground{Location.X, Location.Y, MapClass::Instance.GetZPos(Location)}; // +0x9C; 0x578080
			TacticalClass::Instance->CoordsToClient(&ground, &at); // 0x6D2140
			Point2D const offset = Locomotor->Shadow_Point();
			at.X += offset.X;
			at.Y += offset.Y;
		}
		if (IsOnCarryall) { // +0x424
			at.Y -= 14;
		}
		int const height = GetHeight(); // slot 114
		CellClass const * const cell = MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y}); // 0x565730
		// LIBRARY Delta4 (Phobos 0.4): a jumpjet's raised onto the bridge too.
		if ((IsOnCarryall || (Library::Points && Library::Delta4::Jumpjet_Shadow_Bridge(this))) && !OnBridge // +0x8C
			&& height >= InitialValues::g_b1d0ac && (cell->Flags & BridgeHead) != 0) {
			FacingType const along = (cell->Flags & BridgeDir) != 0 ? FacingType::North : FacingType::West;
			if ((cell->GetNeighbourCell(along)->Flags & BridgeHead) != 0) { // 0x481810
				at.Y -= 60;
			}
		}
		// In the air no surface is handed on; on the ground the canvas, and
		// a grounded type's key is dropped above the ground or marked (bit
		// 31) on it.
		Surface * target = nullptr;
		if (!IsInAir()) { // slot 21
			target = canvas;
			if (grounded) {
				if (GetHeight() > 0) {
					shadowKey.Value = -1;
				} else {
					shadowKey.Value |= static_cast<int>(0x80000000u);
				}
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta4 (Phobos 0.4): a vehicle a locomotor warhead
			// holds up (or drops) does not share its ground pictures' keys.
			if (target == nullptr && !grounded && Library::Delta4::Lifted_Shadow(this)) {
				shadowKey.Value = -1;
			}
		}
		// The shadow point handed on: the locomotor's (its Y asked first),
		// one lower above the ground.
		int const lift = GetHeight() > 0 ? 1 : 0;
		int const pointY = Locomotor->Shadow_Point().Y + lift;
		int const pointX = Locomotor->Shadow_Point().X;
		Matrix3D camera;
		Matrix3D product;
		Matrix3D_MatrixMultiply(&product, GetVoxelDefaultMatrix(&camera), &shadowMatrix);
		if constexpr (Library::Points) {
			// LIBRARY Delta4 ShadowIndices= (Phobos 0.4): several sections.
			if (!Library::Delta4::Section_Shadows(this, art, &bounds, &at, &product, target, Point2D{pointX, pointY})) {
				DrawLocomotorShadow(&art->MainVoxel, art->ShadowIndex, shadowKey.Value, &art->VoxelShadowCache, &bounds,
					&at, &product, true, target, Point2D{pointX, pointY});
			}
			// LIBRARY Delta4 DrawTurretShadow=, TurretShadow= (Phobos 0.4):
			// the body's shadow moved and turned as the turret is.
			if (Library::Delta4::Turret_Shadowed(art) && !HasMultipleTurrets()) {
				Matrix3D turret = shadowMatrix;
				Matrix3D_TranslateX(&turret, ScaledToFloat(art->TurretOffset, InitialValues::g_b1d008));
				Library::Delta2::Turret_Draw(&turret, art, InitialValues::g_b1d008);
				double const turretTurn = FPU::Chop_Multiply(static_cast<double>(Direction32FromEast(SecondaryFacing.Current())),
					FacingStep);
				double const bodyTurn = FPU::Chop_Multiply(static_cast<double>(Direction32FromEast(PrimaryFacing.Current())),
					FacingStep);
				Matrix3D_RotateZ(&turret, FPU::Chop_To_Float(FPU::Chop_Subtract(turretTurn, bodyTurn)));
				Matrix3D turretProduct;
				Matrix3D_MatrixMultiply(&turretProduct, GetVoxelDefaultMatrix(&camera), &turret);
				DrawLocomotorShadow(&art->TurretVoxel, 0, -1, nullptr, &bounds, &at, &turretProduct, true, target,
					Point2D{pointX, pointY});
			}
		} else {
			DrawLocomotorShadow(&art->MainVoxel, art->ShadowIndex, shadowKey.Value, &art->VoxelShadowCache, &bounds, &at, // +0x7FC, +0x26C
				&product, true, target, Point2D{pointX, pointY}); // 0x4DB0D0
		}
	}
	canvas->FillRect(drawn, 0); // slot 5
}
