// TechnoClass's voxel drawing (wave 14b, upper range): DrawVoxel (slot
// 273), the drawing it does without a cached picture, and the cached
// picture's blit; the shadows' (wave 20b): DrawVoxelShadow and its
// drawing.
#include "techno/technoclass.h"

#include "airstrike/airstrikeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "drawing/shapedraw.h"
#include "game/globals.h"
#include "graphics/matrix3d.h"
#include "graphics/matrix3dmath.h"
#include "graphics/motlib.h"
#include "graphics/surface.h"
#include "graphics/voxelcachepool.h"
#include "graphics/voxelcachestruct.h"
#include "graphics/voxeldraw.h"
#include "graphics/voxlib.h"
#include "house/houseclass.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/library.h"
#include "lighting/lightconvertclass.h"
#include "runtime/indexclass.h"
#include "tactical/tacticalclass.h"
#include "types/objecttypeclass.h"
#include "types/technotypeclass.h"
#include "ui/shapebuttonclass.h"
#include "unit/unitclass.h"

namespace {

// UnitClass::TerrainPaletteArea (0xB1CFC0) grown by a picture at (`left`,
// `top`) of `width` x `height` (inlined at each caller, as in
// DrawObject): taken whole when the area is empty, nothing for an empty
// picture, otherwise the union, one pixel more than the picture reaches
// on the right and bottom (kept).
void GrowTerrainPaletteArea(int left, int top, int width, int height)
{
	RectangleStruct & area = UnitClass::TerrainPaletteArea;
	if (area.Width <= 0 || area.Height <= 0) {
		area = RectangleStruct{left, top, width, height};
		return;
	}
	if (width <= 0 || height <= 0) {
		return;
	}
	int x = area.X;
	int y = area.Y;
	int w = area.Width;
	int h = area.Height;
	if (x > left) {
		w += x - left;
		x = left;
	}
	if (y > top) {
		h += y - top;
		y = top;
	}
	if (w + x < width + left) {
		w = width - x + 1 + left;
	}
	if (h + y < height + top) {
		h = height - y + 1 + top;
	}
	area = RectangleStruct{x, y, w, h};
}

} // namespace

// gamemd 0x706640 TechnoClass::DrawVoxel(VoxelStruct const &, int, int, IndexClass<VoxelCacheStruct *> &, RectangleStruct &, Point2D &, Matrix3D &, int, int, int)
void TechnoClass::DrawVoxel(VoxelStruct const & voxel, int frame, int key, IndexClass<VoxelCacheStruct *> * cache,
	RectangleStruct const * bounds, Point2D const * location, Matrix3D const * matrix, int intensity, int tint,
	unsigned removeFlags)
{
	unsigned flags = 0x2000; // Flat
	if (removeFlags == 0) {
		switch (VisualCharacter(0, nullptr)) { // slot 26
		case 1: // Indistinct
			flags = 0x2002;
			break;
		case 2: // Darken
		case 3: // Shadowy
			flags = 0x2004;
			break;
		case 4: // Ripple: Warp as well
			flags = CloakProgress.Value != 0 ? 0x200C : 0x200A; // +0x224
			break;
		case 5: // Hidden
			return;
		default:
			break;
		}
	}
	if (IsBeingWarpedOut() || IsWarpingIn()) { // slots 117, 118
		if (!(WhatAmI() == AbstractType::Unit && static_cast<UnitClass const *>(this)->TerrainPalette)) { // +0x6D3
			// The `this != null` test of the inlined building cast is
			// kept out: `this` is never null here.
			if (WhatAmI() == AbstractType::Building
				&& static_cast<BuildingClass const *>(this)->Type->DoubleThick) { // +0x520; +0x16B1
				flags |= 0x2006;
			} else {
				flags |= 0x2004;
			}
		}
	}
	if (Owner->IsControlledByCurrentPlayer() && IsDisguised() // +0x21C; 0x50B6F0; slot 49
		&& !(WhatAmI() == AbstractType::Unit && static_cast<UnitClass const *>(this)->TerrainPalette)) {
		flags = GetDisguiseFlags(flags); // slot 271
	}
	flags = (flags | 0x800) & ~removeFlags;
	RectangleStruct const clip = *bounds;
	int light = GetFlashingIntensity(intensity); // slot 281
	if (IsIronCurtained() // slot 88
		|| (WhatAmI() == AbstractType::Building && Airstrike != nullptr // +0x294
			&& Airstrike->Target == static_cast<ObjectClass const *>(this))) { // +0x50
		light = GetAirstrikeTintIntensity(GetInvulnerabilityTintIntensity(light)); // 0x70E380, 0x70E4B0
	}

	if (key != -1) {
		if (cache != nullptr && !GetTechnoType()->DisableVoxelCache) { // slot 33; +0xDBE
			// IndexClass::operator[] inlined (its search is the
			// instantiation's own copy, 0x7107E0).
			VoxelCacheStruct * const cached = (*cache)[key];
			if (cached != nullptr) {
				DrawCachedVoxel(cached, location, &clip, flags, light, tint); // 0x707480
				return;
			}
		} else {
			key = -1;
		}
	}
	if (voxel.VXL == nullptr || voxel.HVA == nullptr) {
		return;
	}
	VoxelDraw::DrawnArea const area = RenderVoxel(voxel, matrix, location, &clip, static_cast<unsigned>(frame),
		flags, light, tint); // 0x706ED0
	if (WhatAmI() == AbstractType::Unit) {
		GrowTerrainPaletteArea(location->X + area.Offset.X, location->Y + area.Offset.Y, area.Rect.Width,
			area.Rect.Height);
	}
	if (key == -1) {
		return;
	}
	// The pool and the table's growth (Add_Index inlined, twice).
	VoxelCacheStruct * entry = VoxelCachePool::Instance.Store(VoxelDraw::GetSurface(), area); // 0x887460; 0x753C70
	if (entry != nullptr && cache->Add_Index(key, entry)) {
		return;
	}
	// The pool is full (or the table could not grow): every type's caches
	// go and the pool starts over. GetType (slot 34) is asked and its
	// answer not used.
	(void)GetType();
	ObjectTypeClass::DestroyVoxelCaches(); // 0x5F99E0
	if (entry == nullptr) {
		entry = VoxelCachePool::Instance.Store(VoxelDraw::GetSurface(), area);
	}
	// Quirk kept: added even when the second store failed too (a null
	// entry, which later draws take for no picture).
	cache->Add_Index(key, entry);
}

// gamemd 0x706ED0 TechnoClass::RenderVoxel(VoxelStruct const &, Matrix3D const *, Point2D const *, RectangleStruct const *, unsigned, unsigned, int, int) (?)
VoxelDraw::DrawnArea TechnoClass::RenderVoxel(VoxelStruct const & voxel, Matrix3D const * matrix,
	Point2D const * location, RectangleStruct const * bounds, unsigned frame, unsigned flags, int brightness, int tint)
{
	// Two copies of the matrix: one lights the body and multiplies the
	// motion, the other is what each section is placed by.
	Matrix3D placed = *matrix;
	Matrix3D const transform = *matrix;
	if (GetTechnoType()->UseBuffer) { // slot 33; +0xDAC
		VoxelDraw::UseBuffer = 1; // 0xB43180
	}
	VoxLib * const body = voxel.VXL;          // +0x00
	MotLib const * const motion = voxel.HVA;  // +0x04
	Drawing::SetupVoxelDoubleLighting(body, 0, 0, &transform, &Drawing::VoxelTransformMatrix,
		&Unsorted::VoxelLightSource, 3.0f); // 0x753D00; 0x887430, 0x887470
	VoxelDraw::Begin(); // 0x753E00
	for (unsigned section = 0; section < body->CountHeaders; ++section) { // +0x04
		if (motion != nullptr) {
			// The section's transform of this frame (+0x08 frames, +0x04
			// sections a frame, +0x0C the transforms) under the matrix.
			Matrix3D const own = motion->Matrixes[(frame % motion->FrameCount) * motion->LayerCount + section];
			// LIBRARY Delta6 (Phobos 0.5): a section this frame scales to
			// nothing (its main diagonal all zeros) is not drawn.
			if (Library::Points && Library::Delta6::Hidden_Section(own.row[0][0], own.row[1][1], own.row[2][2])) {
				continue;
			}
			Matrix3D product;
			Matrix3D_MatrixMultiply(&product, &transform, &own); // 0x5AF980
			placed = product;
		}
		Matrix3D viewed;
		Matrix3D_MatrixMultiply(&viewed, &Drawing::VoxelTransformMatrix, &placed);
		VoxelDraw::AddSection(body, static_cast<int>(section), 0, &viewed); // 0x7540F0
	}
	VoxelDraw::DrawnArea const area = VoxelDraw::Draw(); // 0x754510

	if (IsBeingWarpedOut() || IsWarpingIn()) { // slots 117, 118
		if (WhatAmI() == AbstractType::Building
			&& static_cast<BuildingClass const *>(this)->Type->DoubleThick) { // +0x520; +0x16B1
			flags |= 6;
		} else {
			flags |= 4;
		}
	}
	if (Owner->IsControlledByCurrentPlayer() && IsDisguised()) { // +0x21C; 0x50B6F0; slot 49
		flags = GetDisguiseFlags(flags); // slot 271
	}
	RectangleStruct clip = *bounds;
	if (DSurface::Temp != UnitClass::TerrainPaletteSurface) { // 0x887314, 0xB1D13C
		if (SinkClipLine > 0) {
			// Cut at the line: the view's width, down to the line less
			// the view's top on the map.
			RectangleStruct const above{0, 0, DSurface::ViewBounds.Width,
				SinkClipLine - TacticalClass::Instance->TacticalPos.Y}; // 0x886FA8; 0x887324; +0xB4
			RectangleStruct cut;
			Drawing::Intersect(&cut, clip, above, nullptr, nullptr); // 0x421B60
			clip = cut;
		} else if (IsSinking) { // +0x3CD
			// The picture's bottom on the map, in 16 bits.
			SinkClipLine = static_cast<short>(TacticalClass::Instance->TacticalPos.Y + location->Y + area.Offset.Y
				+ area.Rect.Height);
		}
	}
	flags &= ~0x10u; // ZRemap
	ConvertClass * convert;
	if (WhatAmI() == AbstractType::Unit && static_cast<UnitClass const *>(this)->TerrainPalette) { // +0x6D3
		convert = UnitClass::TerrainPaletteConvert; // 0xB1D140
	} else {
		convert = GetRemapColour(); // slot 121
	}
	int phase = 0;
	if ((flags & 8) != 0) {
		phase = GetWarpPhase(); // 0x70BE50 inlined
	}
	Point2D const where{location->X + area.Offset.X, location->Y + area.Offset.Y};
	int const gradient = GetZGradient(); // slot 188
	int const depth = GetZAdjustment(); // slot 187
	Blitter * const blitter = convert->SelectPlainBlitter(static_cast<BlitterFlags>(flags)); // 0x490B90
	Drawing::DrawSurface(DSurface::Temp, convert, VoxelDraw::GetSurface(), &area.Rect, &where, &clip, nullptr,
		blitter, depth, gradient, brightness, tint, phase); // 0x4AF2A0; 0x753C70
	if (GetTechnoType()->UseBuffer) {
		VoxelDraw::UseBuffer = 0;
	}
	return area;
}

// gamemd 0x707480 TechnoClass::DrawCachedVoxel(VoxelCacheStruct const *, Point2D const *, RectangleStruct const *, unsigned, int, int) const (?)
void TechnoClass::DrawCachedVoxel(VoxelCacheStruct const * entry, Point2D const * location,
	RectangleStruct const * bounds, unsigned flags, int brightness, int tint) const
{
	// A surface of one byte a pixel over the cached rows (inlined
	// constructor, Buffer's destructor 0x43AE50 at the end).
	BSurface picture(entry->Width, entry->Height, 1, entry->Buffer);
	flags &= ~0x10u; // ZRemap
	ConvertClass * convert;
	if (WhatAmI() == AbstractType::Unit && static_cast<UnitClass const *>(this)->TerrainPalette) { // +0x6D3
		convert = UnitClass::TerrainPaletteConvert; // 0xB1D140
	} else {
		convert = GetRemapColour(); // slot 121
	}
	RLEBlitter * const blitter = convert->SelectRLEBlitter(static_cast<BlitterFlags>(flags)); // 0x490E50
	int phase = 0;
	if ((flags & 8) != 0) {
		phase = GetWarpPhase(); // 0x70BE50 inlined
	}
	int const left = entry->X + location->X;
	int const top = entry->Y + location->Y;
	if (WhatAmI() == AbstractType::Unit) {
		GrowTerrainPaletteArea(left, top, entry->Width, entry->Height);
	}
	if (blitter == nullptr) {
		return;
	}
	RectangleStruct const whole{0, 0, picture.Width, picture.Height}; // +0x04, +0x08
	RectangleStruct const where{left, top, entry->Width, entry->Height};
	int const gradient = GetZGradient(); // slot 188
	int const depth = GetZAdjustment(); // slot 187
	Drawing::BitBlitRLE(DSurface::Temp, bounds, &where, &picture, &whole, &whole, blitter, depth, gradient,
		brightness, phase, nullptr, 0, 0, tint); // 0x437A10; 0x887314
}

// gamemd 0x707280 TechnoClass::RenderVoxelShadow(VoxelStruct const *, Matrix3D const *, Point2D const *, RectangleStruct const *, int, unsigned, bool, Surface *, int, int) (?)
VoxelDraw::DrawnArea TechnoClass::RenderVoxelShadow(VoxelStruct const * voxel, Matrix3D const * matrix,
	Point2D const * location, RectangleStruct const * bounds, int section, unsigned flags, bool keyed,
	Surface * ground, int x, int y)
{
	MotLib const * const motion = voxel->HVA; // +0x04, not checked
	// Frame 0 as 0 modulo the frame count (+0x08): the executable divides,
	// faulting for a count of 0; 0 here.
	// LIBRARY Delta4 ShadowIndex.Frame=, ShadowIndices.Frame= (Phobos 0.4).
	Matrix3D const own = motion->Matrixes[(Library::Points ? Library::Delta4::Shadow_Frame(this, voxel, section) : 0)
		* motion->LayerCount + section]; // +0x04 sections a frame, +0x0C
	Matrix3D placed;
	Matrix3D_MatrixMultiply(&placed, matrix, &own); // 0x5AF980
	if (GetTechnoType()->UseBuffer) { // slot 33; +0xDAC
		VoxelDraw::UseBuffer = 1; // 0xB43180
	}
	Matrix3D scale;
	Matrix3D_MakeIdentity(&scale); // 0x5AE860
	if (GetTechnoType()->ConsideredAircraft) { // +0xD96
		// LIBRARY Delta4 AirShadowBaseScale=, HeightShadowScaling= (Phobos 0.4).
		Matrix3D_Scale(&scale, Library::Points ? Library::Delta4::Air_Shadow_Scale(this, 0.5f) : 0.5f); // 0x5AEA10
	}
	VoxelDraw::Begin(); // 0x753E00
	Matrix3D view;
	Matrix3D_MatrixMultiply(&view, &Drawing::VoxelTransformMatrix, &scale); // 0x887430
	VoxelDraw::AddShadow(voxel->VXL, section, 0, &view, &placed, &VoxelDraw::ShadowShift, ground, x, y); // 0x753F90; 0x887420
	VoxelDraw::DrawnArea const area = VoxelDraw::Draw(); // 0x754510
	if (!keyed) {
		// The buffer's rectangle is asked for (Surface slot 30) and not
		// used: the point is written over it.
		RectangleStruct unused;
		VoxelDraw::GetSurface()->GetRect(&unused); // 0x753C70
		Point2D const where{location->X + area.Offset.X, location->Y + area.Offset.Y};
		int const gradient = GetZGradient(); // slot 188
		int const depth = GetZAdjustment(); // slot 187
		Blitter * const blitter = ShapeButtonClass::PalettePal->SelectPlainBlitter(static_cast<BlitterFlags>(flags)); // 0x87F6C4; 0x490B90
		Drawing::DrawSurface(DSurface::Temp, ShapeButtonClass::PalettePal, VoxelDraw::GetSurface(), &area.Rect, &where,
			bounds, nullptr, blitter, depth, gradient, 1000, 0, 0); // 0x4AF2A0; 0x887314
	}
	// Quirk kept: the executable sets UseBuffer again here rather than
	// clearing it (RenderVoxel clears it), so it stays set.
	if (GetTechnoType()->UseBuffer) {
		VoxelDraw::UseBuffer = 1;
	}
	return area;
}

// gamemd 0x706BD0 TechnoClass::DrawVoxelShadow(VoxelStruct*, int, VoxelIndexKey, IndexClass<ShadowVoxelIndexKey, VoxelCacheStruct*>*, RectangleStruct*, Point2D*, Matrix3D*, bool, Surface*, Point2D)
void TechnoClass::DrawVoxelShadow(VoxelStruct const * voxel, int section, int key,
	IndexClass<VoxelCacheStruct *> * cache, RectangleStruct const * bounds, Point2D const * location,
	Matrix3D const * matrix, bool draw, Surface * surface, Point2D point)
{
	if (CloakState != 0) { // +0x220
		return;
	}
	if (GetTechnoType()->NoShadow) { // slot 33; +0xD98
		return;
	}
	if (voxel->VXL->Initialized) { // +0x00: set when the file could not be read
		return;
	}
	if (key != -1) {
		// LIBRARY Delta4 HeightShadowScaling= (Phobos 0.4): not cached.
		if (cache != nullptr && !GetTechnoType()->DisableShadowCache // +0xDBF
			&& !(Library::Points && Library::Delta4::Shadow_Uncached(this))) {
			// IndexClass::operator[] inlined (this instantiation's copies:
			// the compare 0x710860, the search 0x710890; its zero 0xB78824).
			VoxelCacheStruct * const cached = (*cache)[key];
			if (cached != nullptr) {
				DrawCachedVoxel(cached, location, bounds, 0x2001, 1000, 0); // 0x707480
				return;
			}
			if (!draw) {
				return;
			}
		} else {
			key = -1;
		}
	}
	VoxelDraw::DrawnArea const area = RenderVoxelShadow(voxel, matrix, location, bounds, section, 0x2001,
		key != -1, surface, point.X, point.Y); // 0x707280
	if (key == -1) {
		return;
	}
	// The pool and the table's growth (Add_Index inlined; the second time
	// its growth is the instantiation's Increase_Table_Size, 0x710750).
	VoxelCacheStruct * entry = VoxelCachePool::Instance.Store(VoxelDraw::GetSurface(), area); // 0x887460; 0x6C89E0
	if (entry == nullptr || !cache->Add_Index(key, entry)) {
		// The pool is full (or the table could not grow): every type's
		// caches go and the pool starts over. GetType (slot 34) is asked
		// and its answer not used.
		(void)GetType();
		ObjectTypeClass::DestroyVoxelCaches(); // 0x5F99E0
		if (entry == nullptr) {
			entry = VoxelCachePool::Instance.Store(VoxelDraw::GetSurface(), area);
		}
		// Quirk kept: added even when the second store failed too (a null
		// entry, which the next ask takes for no picture).
		cache->Add_Index(key, entry);
	}
	// Drawn by asking again: now from the cache (nothing when it could
	// not be added).
	DrawVoxelShadow(voxel, section, key, cache, bounds, location, matrix, false, nullptr, Point2D{0, 0});
}
