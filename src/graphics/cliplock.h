#pragma once

#include "runtime/structures.h"

class Surface;

namespace Drawing {

// (?) The clip and the locks of a blit (named by behavior; a __fastcall
// free function in the original: `dest` in ECX, `destClip` in EDX). The
// three outputs are cleared first. With every rectangle non-empty (the
// two rectangles and the two clips, width and height above 0) and
// something left to copy after Drawing::BlitClip (`destRect` within
// `destClip`'s size, `sourceRect` within `sourceBounds`' size, both
// moved alike), `overlap` is set when `source` is `dest` and the two
// rectangles meet with the source's top row above the destination's (or
// on the same row and to its left); then `dest` is locked (slot 23) at
// `destClip`'s corner plus `destRect`'s into `destPixels`, and `source`
// at `sourceBounds`' corner plus `sourceRect`'s into `sourcePixels`.
// False when nothing is left or a lock gives null (the destination is
// unlocked again, slot 24, when the source's lock fails); true with both
// locked. Drawing::BitBlitClip asks it first.
bool ClipAndLock(Surface * dest, RectangleStruct const * destClip, RectangleStruct * destRect, Surface * source,
	RectangleStruct const * sourceBounds, RectangleStruct * sourceRect, bool * overlap, void ** destPixels,
	void ** sourcePixels);

// (?) ClipAndLock against the two surfaces' whole rectangles (0x7BBFF0; a
// __fastcall, `dest` in ECX, `destRect` in EDX): the source's and then the
// destination's rectangle asked (slot 30) and passed as the clips, the
// answer ClipAndLock's. No call in the executable reaches it. Named by
// behavior.
bool ClipAndLock(Surface * dest, RectangleStruct * destRect, Surface * source, RectangleStruct * sourceRect,
	bool * overlap, void ** destPixels, void ** sourcePixels);

// (?) A plain copy (0x7BC1F0; a __fastcall, `dest` in ECX, `destRect` in
// EDX): Drawing::BitBlit through a BlitPlain of the destination's pixel
// size (unsigned char for one byte a pixel, slot 28, unsigned short
// otherwise), no depth adjustment, depth gradient 3, brightness 1000, no
// tint. BitBlit's answer. No call in the executable reaches it. Named by
// behavior.
bool BitBlitPlain(Surface * dest, RectangleStruct const * destRect, Surface * source,
	RectangleStruct const * sourceRect);

// (?) The same copy with colour 0 left out (0x7BC250): Drawing::BitBlit
// through a BlitTrans of the destination's pixel size, the same depth,
// brightness and tint. No call in the executable reaches it. Named by
// behavior.
bool BitBlitTrans(Surface * dest, RectangleStruct const * destRect, Surface * source,
	RectangleStruct const * sourceRect);

} // namespace Drawing
