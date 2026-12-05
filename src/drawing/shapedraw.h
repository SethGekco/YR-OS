#pragma once

#include "core/basicstructures.h"

class Blitter;
class ConvertClass;
class RLEBlitter;
class Surface;
struct SHPStruct;

// The rectangle blits of the drawing code and the shape drawer built on
// them (YRpp Drawing.h and Surface.h give BitBlit and CC_Draw_Shape their
// names; the others are named by behavior). Each draws one row (one run
// of pixels) at a time through a blitter object of graphics/blitters.h,
// handing it the depth buffer (ZBuffer::Instance) and the alpha buffer
// (ABuffer::Instance) rows under the destination row when they exist.
//
// zGradient picks how the depth changes from row to row (YRpp's
// ZGradient: 0 Ground, 1 Deg45, 2 Deg90, 3 Deg135, -1 None); brightness
// goes to the blitter's alvl word (1000 the plain colours). The low word
// of tint chooses the tinted slots when it is not zero.
namespace Drawing {

// (?) Copies `sourceRect` of `source` (a rectangle within `sourceBounds`)
// to `destRect` of `dest` (a rectangle within `destClip`), clipped by both
// and locked through Drawing::ClipAndLock (0x7BC040). When the destination
// rows span the whole pitch and the pitches agree, the smaller of the two
// pixel counts goes to the blitter in one run (brightness 1000, no depth
// or alpha buffer). Otherwise row by row, the smaller height: bottom up
// through the move slots when the rectangles overlap on one surface, else
// top down through the copy slots, with a dither phase (from the alpha
// buffer's row and column parity, 0 without one) flipped every row. Both
// surfaces are unlocked after. False when nothing was blitted. A
// __fastcall (dest in ECX, destClip in EDX); `unused` is not read.
bool BitBlitClip(Surface * dest, RectangleStruct const * destClip, RectangleStruct const * destRect, Surface * source,
	RectangleStruct const * sourceBounds, RectangleStruct const * sourceRect, Blitter * blitter, int zAdjust,
	int zGradient, int brightness, int tint, int unused);

// Copies `sourceRect` of `source` to `destRect` of `dest`, each within its
// whole surface (slot 30, the source's asked first), through
// BitBlitClip. A __fastcall (dest in ECX, destRect in EDX).
bool BitBlit(Surface * dest, RectangleStruct const * destRect, Surface * source, RectangleStruct const * sourceRect,
	Blitter * blitter, int zAdjust, int zGradient, int brightness, int tint);

// (?) The run-length form of BitBlitClip for a compressed shape frame:
// `source` holds the frame's lines, each a 16-bit byte count followed by
// its runs, read from its first pixel (locked at (0, 0)). The lines above
// the clipped source rectangle are skipped; each row's line goes to the
// blitter with the source's clipped width and its left offset within
// `sourceBounds`. Without a depth buffer the depth word and the depth
// adjust row are zero/null. With one, the adjust row is a row of
// `depthShape` (locked at its corner plus the offsets plus the clip's
// left and top) or, without a depth shape, a row of zeros; and only then
// do the depth and alpha rows advance. A __fastcall (dest in ECX,
// destClip in EDX); `unused` is not read.
bool BitBlitRLE(Surface * dest, RectangleStruct const * destClip, RectangleStruct const * destRect, Surface * source,
	RectangleStruct const * sourceBounds, RectangleStruct const * sourceRect, RLEBlitter * blitter, int zAdjust,
	int zGradient, int brightness, int unused, Surface * depthShape, int depthX, int depthY, int tint);

// (?) BitBlitRLE as BitBlit is BitBlitClip: each surface clipped to its
// whole surface (slot 30, the source's asked first), no depth shape and
// no tint. A __fastcall (dest in ECX, destRect in EDX); `unused` is
// handed on. No caller in the executable. Named by behavior.
bool BitBlitRLEWhole(Surface * dest, RectangleStruct const * destRect, Surface * source,
	RectangleStruct const * sourceRect, RLEBlitter * blitter, int zAdjust, int zGradient, int brightness, int unused);

// (?) Draws `sourceRect` of `source` at `where` on `dest` within `clip`
// through `blitter`, or when it is null the palette's plain blitter (with
// ZRemap when `remap` is given); `remap` becomes the palette's
// CurrentZRemap. BitBlitClip's answer. A __fastcall (dest in ECX, convert
// in EDX).
bool DrawSurface(Surface * dest, ConvertClass * convert, Surface * source, RectangleStruct const * sourceRect,
	Point2D const * where, RectangleStruct const * clip, unsigned char * remap, Blitter * blitter, int zAdjust,
	int zGradient, int brightness, int tint, int unused);

} // namespace Drawing

// Draws frame `frame` of `shape` (or of the shape a reference loads) on
// `surface` at `where`, within `bounds` and the surface, through the
// palette's blitter for `flags` (plain or run-length as the frame is
// stored; ZRemap added when `remap` is given, which becomes the palette's
// CurrentZRemap). Flag 0x200 (Centered) puts the shape's centre at
// `where`. A depth shape (`zShape`, its frame `zFrame`, moved by the two
// offsets) cuts the frame to where it lies under it and gives the depth
// adjust rows. A __fastcall (surface in ECX, convert in EDX). YRpp's name
// and parameters; `remap` is the table YRpp passes as an int.
void CC_Draw_Shape(Surface * surface, ConvertClass * convert, SHPStruct * shape, int frame, Point2D const * where,
	RectangleStruct const * bounds, unsigned flags, unsigned char * remap, int zAdjust, int zGradient, int brightness,
	int tint, SHPStruct * zShape, int zFrame, int xOffset, int yOffset);
