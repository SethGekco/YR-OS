#pragma once

// Not game functions: the upper range's forwarding seams (AGENTS.md,
// runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// A callee that belongs to another range's class and is not converted yet
// is reached through a free function here: Seam::Class_Method(self, args...)
// whose whole body is Pending::Call<R>(0xADDRESS, self, args...). The call
// aborts unless a test installed a handler of that exact signature. When
// the owner converts the function, the forwarder's callers call the real
// member and the forwarder goes.

#include "core/basicstructures.h"
#include "runtime/structures.h"

class BounceClass;
class ConvertClass;
class DisplayClass;
class HouseClass;
class MapClass;
class SpotlightClass;
class Surface;
struct SHPStruct;

namespace Seam {

// 0x4BA5A0 DSurface::DSurface(int, int, bool, bool): a DirectDraw surface
// of `width` x `height`, in system memory with `system` (and in video
// memory with `video` when the display allows it). The callers allocate
// the 0x24 bytes (operator new) and run this constructor on them; the
// seam stands for both and answers the surface (null when the allocation
// failed). DirectDraw is not modelled yet. Called by
// ChronoScreenEffect::Start (0x53B460).
Surface * DSurface_New(int width, int height, bool system, bool video);

// 0x4AF2A0, a __fastcall with the destination surface in ECX and the
// palette in EDX: `sourceRect` of the one-byte-per-pixel picture `source`
// is drawn through `convert` at `where`, clipped to `clip`; the seven
// words after it are (0, 0, 0, 0, 1000, 0, 0) at the one call site. Called
// by WWMouseClass::DrawCursorOn (0x7B93F0).
void sub_4AF2A0(Surface * destination, ConvertClass * convert, Surface * source, RectangleStruct * sourceRect,
	Point2D * where, RectangleStruct * clip, int flags, int blitter, int word7, int word8, int word9, int word10,
	int word11);

// 0x4AED70 CC_Draw_Shape (YRpp's name and parameter list), a __fastcall
// with the surface in ECX and the palette in EDX: draws frame `frame` of
// `shape` through `convert` at `where`, cut to `bounds`, with the blitter
// flags `flags`, the remap `remap`, the depth `zAdjust` and depth gradient
// `zGradient`, lit by `brightness` and tinted with `tint`, against frame
// `zFrame` of the depth shape `zShape` moved by the two offsets. Called by
// TechnoClass::DrawObject (0x705E00).
void CC_Draw_Shape(Surface * surface, ConvertClass * convert, SHPStruct * shape, int frame, Point2D const * where,
	RectangleStruct const * bounds, unsigned flags, int remap, int zAdjust, int zGradient, int brightness, int tint,
	SHPStruct * zShape, int zFrame, int xOffset, int yOffset);

// 0x4A91B0 of the display layer with an output cell and a cell: called
// with the cell (0, 0) at 0xB0FDF0 while a building is being placed;
// the answer is not read. Called by TActionClass::JumpToHome (0x7315A0).
CellStruct * DisplayClass_sub_4A91B0(DisplayClass * self, CellStruct * result, CellStruct const * cell);

// 0x5FF850 SpotlightClass::Draw (YRpp's name): the spotlight is drawn this
// frame. Called by ParticleSystemClass::DrawIt (0x62E280) for a
// one-frame light.
void SpotlightClass_Draw(SpotlightClass * self);

// 0x439B00 BounceClass::Update (YRpp's name): the tumble's frame; its
// answer is YRpp's BounceClass::Status: 0 None, 1 Bounce, 2 Impact.
// Called by VoxelAnimClass::Update (0x749F30).
int BounceClass_Update(BounceClass * self);

} // namespace Seam
