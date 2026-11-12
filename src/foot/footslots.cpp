#include "foot/footclass.h"

#include "audio/voxclass.h"
#include "house/houseclass.h"
#include "locomotion/locomotionclass.h"
#include "pending/seams_lower.h"
#include "radar/radareventclass.h"
#include "types/technotypeclass.h"

// gamemd 0x41C090 FootClass::Draw_A_SHP(SHPStruct *, int, Point2D *, RectangleStruct *, DWORD, DWORD, DWORD, ZGradient, DWORD, int, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD)
void FootClass::Draw_A_SHP(SHPStruct * shape, int frame, Point2D const * location, RectangleStruct const * bounds,
	int unknown5, int unknown6, int zAdjust, int zGradient, bool zWrite, int brightness, int tint,
	SHPStruct * zShape, int zFrame, int zOffsetX, int zOffsetY, unsigned removeFlags)
{
	DrawObject(shape, frame, location, bounds, unknown5, unknown6, zAdjust, zGradient, zWrite, brightness, tint,
		zShape, zFrame, zOffsetX, zOffsetY, removeFlags); // 0x705E00
}

// gamemd 0x4DAF10 FootClass::Draw_A_VXL(VoxelStruct *, int, int, IndexClass<VoxelIndexKey, VoxelCacheStruct *> *, RectangleStruct *, Point2D *, Matrix3D *, int, BlitterFlags, DWORD)
void FootClass::Draw_A_VXL(VoxelStruct const * voxel, int frame, int key, IndexClass<VoxelCacheStruct *> * cache,
	RectangleStruct const * bounds, Point2D const * location, Matrix3D const * matrix, int intensity, int tint,
	int unknown10)
{
	// Both are copied first (rep movsd for the matrix, two dwords for the
	// point).
	Matrix3D const transform = *matrix;
	Point2D at = *location;
	if (Locomotor != nullptr) { // +0x674 (the _com_issue_error branch cannot be taken)
		Point2D const offset = Locomotor->Draw_Point(); // ILocomotion slot 11
		at.X = location->X + offset.X;
		at.Y = location->Y + offset.Y;
	}
	// Quirk kept: the last two arguments go on in the other order.
	Seam::TechnoClass_DrawVoxel(this, voxel, frame, key, cache, bounds, &at, &transform, intensity, unknown10,
		tint); // slot 273, 0x706640
}

// gamemd 0x4DA4E0 FootClass::VisualCharacter(VARIANT_BOOL, HouseClass *) const
int FootClass::VisualCharacter(short specificOwner, HouseClass * whoIsAsking) const
{
	if (Locomotor != nullptr) { // +0x674
		// The VARIANT_BOOL's dword goes on as the locomotor's `raw`.
		int const character = Locomotor->Visual_Character(specificOwner != 0); // ILocomotion slot 13
		if (character != 0) {
			return character;
		}
	}
	return TechnoClass::VisualCharacter(specificOwner, whoIsAsking); // 0x703860
}

// gamemd 0x4D98C0 FootClass::Destroyed(ObjectClass *)
void FootClass::Destroyed(ObjectClass * killer)
{
	(void)killer; // not read
	if (!Owner->IsControlledByCurrentPlayer()) { // +0x21C; 0x50B6F0
		return;
	}
	if (GetTechnoType()->Spawned) { // slot 33, +0xD54
		return;
	}
	CellStruct cell;
	CellStruct const * const at = GetMapCoords(&cell); // slot 110
	if (RadarEventClass::Create(7, *at)) { // 0x65FA70; YRpp RadarEventType::UnitLost
		VoxClass::Play("EVA_UnitLost", -1, -1); // 0x822620; 0x752700
	}
}
